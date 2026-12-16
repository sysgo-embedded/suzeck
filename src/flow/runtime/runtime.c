/*****************************************************************************
 * @file
 *   runtime.c
 *
 * @copyright
 *   (C) Copyright SYSGO GmbH.
 *   Klein-Winternheim, Germany
 *   All rights reserved.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Licensed under the Apache License, Version 2.0.
 * See the LICENSE file distributed with this project for details.
 *
 * @brief
 *   OCORA PI Runtime module implementation
 *
 ******************************************************************************/

#if OCORAPI_FLOW_ENABLED
#if OCORAPI_RUNTIME_ENABLED

/* ------------------------- FILE INCLUSION -------------------------------- */
#define _POSIX_C_SOURCE 200112L

#include "runtime_private.h"
#include "voting_private.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* ----------------------- OBJECT DEFINITIONS ------------------------------ */

/**
 * Shared buffer
 */
typedef struct shared_buffer {
  raw_message_t items[OCORAPI_QUEUE_SIZE];
  int head;
  int tail;
  int count;
  pthread_mutex_t mutex;
  pthread_cond_t cond;
} shared_buffer_t;

/**
 * Runtime context
 */
typedef struct runtime_ctx {
  volatile bool is_running;
  shared_buffer_t tx_buffer;
  shared_buffer_t rx_buffer;
  pthread_t tx_thread;
  pthread_t rx_thread;
  tracker_t pool_tracker;
} runtime_ctx_t;

/* ------------------------- GLOBAL VARIABLES ------------------------------ */

static runtime_ctx_t g_runtime_ctx;

/* ------------------------- HELPER FUNCTIONS ------------------------------ */

/**
 * Initialize a local buffer for runtime
 */
static void runtime_buffer_init(shared_buffer_t *b) {
  b->head = 0;
  b->tail = 0;
  b->count = 0;
  pthread_mutex_init(&b->mutex, NULL);
  /* Set condition variable to use CLOCK_MONOTONIC */
  pthread_condattr_t attr;
  pthread_condattr_init(&attr);
  pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
  pthread_cond_init(&b->cond, &attr);
  pthread_condattr_destroy(&attr);
}

/**
 * Push new data into RX buffer when it arrives
 */
static void runtime_rx_buffer_push(raw_message_t *data) {
  if (data) {
    pthread_mutex_lock(&g_runtime_ctx.rx_buffer.mutex);
    if (g_runtime_ctx.rx_buffer.count < OCORAPI_QUEUE_SIZE) {
      g_runtime_ctx.rx_buffer.items[g_runtime_ctx.rx_buffer.head] = *data;
      g_runtime_ctx.rx_buffer.head =
          (g_runtime_ctx.rx_buffer.head + 1) % OCORAPI_QUEUE_SIZE;
      g_runtime_ctx.rx_buffer.count++;
      pthread_cond_signal(&g_runtime_ctx.rx_buffer.cond);
    } else {
      OCORA_LOG_ERROR("Runtime RX buffer push: buffer full");
    }
    pthread_mutex_unlock(&g_runtime_ctx.rx_buffer.mutex);
  } else {
    OCORA_LOG_ERROR("Runtime RX buffer push: data is NULL");
  }
}

/**
 * Pull a data from RX buffer if there is
 */
static ocora_return_t runtime_rx_buffer_pull(const int fd, void *out,
                                             const size_t len,
                                             uint32_t timeout_ms) {
  pthread_mutex_lock(&g_runtime_ctx.rx_buffer.mutex);
  if (timeout_ms == 0) {
    /* Immediate non-blocking check */
    if (g_runtime_ctx.rx_buffer.count == 0) {
      pthread_mutex_unlock(&g_runtime_ctx.rx_buffer.mutex);
      return OCORA_RETCODE_TIMEOUT;
    }
  } else {
    /* Timed wait setup */
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += timeout_ms / 1000;
    ts.tv_nsec += (timeout_ms % 1000) * 1000000;
    if (ts.tv_nsec >= 1000000000) {
      ts.tv_sec += 1;
      ts.tv_nsec -= 1000000000;
    }
    while (g_runtime_ctx.rx_buffer.count == 0 && g_runtime_ctx.is_running) {
      int err = pthread_cond_timedwait(&g_runtime_ctx.rx_buffer.cond,
                                       &g_runtime_ctx.rx_buffer.mutex, &ts);
      if (err == ETIMEDOUT) {
        pthread_mutex_unlock(&g_runtime_ctx.rx_buffer.mutex);
        return OCORA_RETCODE_TIMEOUT;
      }
    }
  }
  if (!g_runtime_ctx.is_running) {
    pthread_mutex_unlock(&g_runtime_ctx.rx_buffer.mutex);
    return OCORA_RETCODE_NOT_INITIALIZED;
  }
  /* Search queue for matching fd */
  int count = g_runtime_ctx.rx_buffer.count;
  int index = g_runtime_ctx.rx_buffer.tail;
  for (int i = 0; i < count; i++) {
    if (g_runtime_ctx.rx_buffer.items[index].fd == fd) {
      raw_message_t blob = g_runtime_ctx.rx_buffer.items[index];
      /* Compact ring buffer if element was extracted */
      if (index == g_runtime_ctx.rx_buffer.tail) {
        g_runtime_ctx.rx_buffer.tail =
            (g_runtime_ctx.rx_buffer.tail + 1) % OCORAPI_QUEUE_SIZE;
      } else {
        for (int j = index; j != g_runtime_ctx.rx_buffer.tail;
             j = (j - 1 + OCORAPI_QUEUE_SIZE) % OCORAPI_QUEUE_SIZE) {
          int prev = (j - 1 + OCORAPI_QUEUE_SIZE) % OCORAPI_QUEUE_SIZE;
          g_runtime_ctx.rx_buffer.items[j] =
              g_runtime_ctx.rx_buffer.items[prev];
        }
        g_runtime_ctx.rx_buffer.tail =
            (g_runtime_ctx.rx_buffer.tail + 1) % OCORAPI_QUEUE_SIZE;
      }
      g_runtime_ctx.rx_buffer.count--;
      pthread_mutex_unlock(&g_runtime_ctx.rx_buffer.mutex);
      if (blob.len > len) {
        return OCORA_RETCODE_BUFFER_TOO_SMALL;
      }
      memcpy(out, (void *)blob.payload, len);
      return OCORA_RETCODE_OK;
    }
    index = (index + 1) % OCORAPI_QUEUE_SIZE;
  }
  pthread_mutex_unlock(&g_runtime_ctx.rx_buffer.mutex);
  return OCORA_RETCODE_TIMEOUT;
}

/**
 * Push new data into TX bufer when a flow sends it
 */
static ocora_return_t runtime_tx_buffer_push(const int fd, const void *data,
                                             const size_t len) {
  pthread_mutex_lock(&g_runtime_ctx.tx_buffer.mutex);
  if (g_runtime_ctx.tx_buffer.count >= OCORAPI_QUEUE_SIZE) {
    pthread_mutex_unlock(&g_runtime_ctx.tx_buffer.mutex);
    OCORA_LOG_ERROR("TX buffer full");
    return OCORA_RETCODE_BUFFER_FULL;
  }

  raw_message_t *blob =
      &g_runtime_ctx.tx_buffer.items[g_runtime_ctx.tx_buffer.head];
  memcpy(blob->payload, data, len);
  blob->fd = fd;
  g_runtime_ctx.tx_buffer.head =
      (g_runtime_ctx.tx_buffer.head + 1) % OCORAPI_QUEUE_SIZE;
  g_runtime_ctx.tx_buffer.count++;

  pthread_cond_signal(&g_runtime_ctx.tx_buffer.cond);
  pthread_mutex_unlock(&g_runtime_ctx.tx_buffer.mutex);
  return OCORA_RETCODE_OK;
}

/* ------------------------- FUNCTION DECLARATIONS ------------------------- */

runtime_ctx_t *runtime_init(flow_ctx_t *flow) {
  if (!g_runtime_ctx.is_running) {
    if (!tracker_init(&g_runtime_ctx.pool_tracker)) {
      OCORA_LOG_ERROR("Pool tracker initialization failed");
      return NULL;
    }
    runtime_buffer_init(&g_runtime_ctx.tx_buffer);
    runtime_buffer_init(&g_runtime_ctx.rx_buffer);
    g_runtime_ctx.is_running = true;
    pthread_create(&g_runtime_ctx.tx_thread, NULL, runtime_tx_worker, NULL);
    pthread_create(&g_runtime_ctx.rx_thread, NULL, runtime_rx_worker, NULL);
  }
  return &g_runtime_ctx;
}

void runtime_shutdown() {
  /* TODO: When flow shutdown, its runtime should shut down gracefully */
  if (g_runtime_ctx.is_running) {
    g_runtime_ctx.is_running = false;
    pthread_cond_broadcast(&g_runtime_ctx.tx_buffer.cond);
    pthread_cond_broadcast(&g_runtime_ctx.rx_buffer.cond);
    pthread_join(g_runtime_ctx.tx_thread, NULL);
    pthread_join(g_runtime_ctx.rx_thread, NULL);
  }
}

void *runtime_tx_worker(void *arg) {
  (void)arg;
  OCORA_LOG_DEBUG_RUNTIME("Runtime TX worker is up!");
  while (g_runtime_ctx.is_running) {
    /* Wait for TX Buffer */
    pthread_mutex_lock(&g_runtime_ctx.tx_buffer.mutex);
    while (g_runtime_ctx.tx_buffer.count == 0 && g_runtime_ctx.is_running) {
      pthread_cond_wait(&g_runtime_ctx.tx_buffer.cond,
                        &g_runtime_ctx.tx_buffer.mutex);
    }
    if (!g_runtime_ctx.is_running) {
      pthread_mutex_unlock(&g_runtime_ctx.tx_buffer.mutex);
      break;
    }
    raw_message_t blob =
        g_runtime_ctx.tx_buffer.items[g_runtime_ctx.tx_buffer.tail];
    g_runtime_ctx.tx_buffer.tail =
        (g_runtime_ctx.tx_buffer.tail + 1) % OCORAPI_QUEUE_SIZE;
    g_runtime_ctx.tx_buffer.count--;
    pthread_mutex_unlock(&g_runtime_ctx.tx_buffer.mutex);

    adapter_write(blob.fd, &blob);
  }
  return NULL;
}

void *runtime_rx_worker(void *arg) {
  (void)arg;
  OCORA_LOG_DEBUG_RUNTIME("Runtime RX worker is up!");
  dds_entity_t waitset = (dds_entity_t)adapter_get_waitset();
  dds_attach_t triggers[OCORAPI_MAX_CHANNELS + 1];
  while (g_runtime_ctx.is_running) {
    int32_t num = adapter_wait_waitset(triggers);
    /* Process triggers */
    if (num == 0) { /* dds wait timeout */
#if OCORAPI_VOTING_ENABLED
      voting_check_timeout();
#endif
    } else {
      OCORA_LOG_DEBUG_RUNTIME("adapter_wait_waitset returned %d", num);
      for (int t = 0; t < num; ++t) {
        /* Check shutdown trigger */
        if (triggers[t] == adapter_get_shutdown_guard())
          goto runtime_rx_exit;
        /* Check the openned channels */
        OCORA_LOG_DEBUG_RUNTIME("Pool tracker count: %d",
                                g_runtime_ctx.pool_tracker.count);
        for (int i = 0; i < g_runtime_ctx.pool_tracker.count; ++i) {
          int channel_fd = g_runtime_ctx.pool_tracker.list[i];
          if (triggers[t] == (dds_attach_t)adapter_get_readcond(channel_fd)) {
            OCORA_LOG_DEBUG_RUNTIME("Flow channel ID : %d", channel_fd);
            size_t data_cnt;
            raw_message_t blob_storage[OCORAPI_QUEUE_SIZE];
            raw_message_t *blob[OCORAPI_QUEUE_SIZE];
            for (int k = 0; k < OCORAPI_QUEUE_SIZE; k++)
              blob[k] = &blob_storage[k];
            ocora_return_t rc = adapter_read(channel_fd, blob, &data_cnt);
            if (OCORA_RETCODE_OK == rc) {
              for (int j = 0; j < data_cnt; j++) {
                raw_message_t final_msg_storage;
                raw_message_t *final_msg = &final_msg_storage;
                blob[j]->fd = channel_fd;
                if (flow_voting_enabled(channel_fd)) {
#if OCORAPI_VOTING_ENABLED
                  OCORA_LOG_DEBUG_RUNTIME(
                      "Voting enabled for the Flow channel ID : %d",
                      channel_fd);
                  /* TODO: message can be received one by one OR bursting
                   * messages arrived Only final message would be processed if
                   * status == VOTING_STATE_OK why periodic cleaning? */
                  voting_state_t status = voting_process_incoming(
                      flow_get_flow_id(channel_fd), blob[j], final_msg);
                  if (status == VOTING_STATE_OK) {
                    /* Delivery of final message to application */
                    runtime_rx_buffer_push(final_msg);
                  } else if (status != VOTING_STATE_PENDING) {
                    OCORA_LOG_ERROR("Voting failed!");
                  }
#endif
                } else {
                  OCORA_LOG_DEBUG_RUNTIME(
                      "Voting disabled for the Flow channel ID : %d",
                      channel_fd);
                  runtime_rx_buffer_push(blob[j]);
                }
              }
            } else {
              OCORA_LOG_ERROR(
                  "runtime_rx_worker(): adapter_read_raw failed, retcode = %d",
                  rc);
            }
            break;
          }
        }
      }
    }
  }

runtime_rx_exit:
  dds_waitset_detach(waitset, adapter_get_shutdown_guard());
  dds_delete(waitset);
  OCORA_LOG_DEBUG_RUNTIME("RX shutdown");
  return NULL;
}

ocora_return_t runtime_open(const int fd) {
  if (!tracker_add(&g_runtime_ctx.pool_tracker, fd)) {
    OCORA_LOG_ERROR("Failed to register fd %d with runtime tracker", fd);
    return OCORA_RETCODE_ERROR;
  }
  return OCORA_RETCODE_OK;
}

runtime_ctx_t *runtime_get_ctx() { return &g_runtime_ctx; }

ocora_return_t runtime_send(const int fd, const void *data, const size_t len) {
  if (!g_runtime_ctx.is_running) {
    OCORA_LOG_ERROR("Runtime not initialized");
    return OCORA_RETCODE_NOT_INITIALIZED;
  }

  ocora_return_t rc = runtime_tx_buffer_push(fd, data, len);
  return rc;
}

ocora_return_t runtime_receive_timeout(const int fd, void *out,
                                       const size_t len, uint32_t timeout_ms) {
  if (!g_runtime_ctx.is_running) {
    OCORA_LOG_ERROR("Runtime not initialized");
    return OCORA_RETCODE_NOT_INITIALIZED;
  }
  ocora_return_t rc = runtime_rx_buffer_pull(fd, out, len, timeout_ms);
  if (OCORA_RETCODE_TIMEOUT == rc) {
    OCORA_LOG_DEBUG_RUNTIME("No data available within the timeout period");
  }
  return rc;
}

ocora_return_t runtime_receive(const int fd, void *out, const size_t len) {
  if (!g_runtime_ctx.is_running) {
    OCORA_LOG_ERROR("Runtime not initialized");
    return OCORA_RETCODE_NOT_INITIALIZED;
  }
  /* Indefinite wait on cond_wait */
  return runtime_rx_buffer_pull(fd, out, len, 0);
}

#endif // OCORAPI_RUNTIME_ENABLED
#endif // OCORAPI_FLOS_ENABLED