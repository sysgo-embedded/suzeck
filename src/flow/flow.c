/*****************************************************************************
 * @file
 *   flow.c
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
 *   OCORA PI Flow module implementation
 *
 ******************************************************************************/

#if OCORAPI_FLOW_ENABLED

/* ------------------------- FILE INCLUSION -------------------------------- */
#define _POSIX_C_SOURCE 199309L

#include "FlowMessageHeader.h"
#include "adapter.h"
#include "ocorapi.h"
#include "pool.h"
#include "runtime_private.h"
#include "tracker.h"
#include "voting_private.h"
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

/* ----------------------- OBJECT DEFINITIONS ----------------------------- */

/**
 * Flow Channel per topic
 */
typedef struct {
  uint32_t flow_id;
  uint32_t endpoint;
  const flow_config_t *flow_config;
} flow_channel_t;

/**
 * Flow Context (singleton)
 */
typedef struct flow_ctx {
  bool is_initialized;
  pool_t pool;
  tracker_t pool_tracker;
  ocora_ctx_t *ocora_ctx;
#if OCORAPI_RUNTIME_ENABLED
  runtime_ctx_t *runtime_ctx;
#endif
  flow_channel_t *channels[OCORAPI_MAX_CHANNELS];
} flow_ctx_t;

/* ------------------------- GLOBAL VARIABLES ------------------------------ */

#define FLOW_MAX_SEQ 1200000

static flow_ctx_t g_flow_ctx;
static uint64_t g_sequence = 0;
static const int endpoint_type_map[] = {
    [FLOW_ENDPOINT_REQUESTER] = FLOW_TYPE_REQRESP,
    [FLOW_ENDPOINT_RESPONDER] = FLOW_TYPE_REQRESP,
    [FLOW_ENDPOINT_SUBSCRIBER] = FLOW_TYPE_PUBSUB,
    [FLOW_ENDPOINT_PUBLISHER] = FLOW_TYPE_PUBSUB};
static const int max_endpoints =
    sizeof(endpoint_type_map) / sizeof(endpoint_type_map[0]);

/* ------------------------- HELPER FUNCTIONS ------------------------------ */

/**
 * Check whether the given actor is in a list of a configured actors
 */
static bool is_actor_authorized(const uint64_t *list, int count, int actor) {
  for (int i = 0; i < count; i++) {
    if (list[i] == actor) {
      return true;
    }
  }
  return false;
}

/**
 * Check whether the given actor is permited to open a flow connection
 */
static bool is_actor_permitted(const flow_config_t *cfg,
                               const flow_endpoint_t endpoint) {
  switch (endpoint) {
  case FLOW_ENDPOINT_REQUESTER:
    if (cfg->requester != ocora_get_actor(g_flow_ctx.ocora_ctx)) {
      return false;
    }
    break;
  case FLOW_ENDPOINT_RESPONDER:
    if (cfg->responder != ocora_get_actor(g_flow_ctx.ocora_ctx)) {
      return false;
    }
    break;
  case FLOW_ENDPOINT_SUBSCRIBER:
    if (!is_actor_authorized(cfg->subscribers, cfg->subscriber_count,
                             ocora_get_actor(g_flow_ctx.ocora_ctx))) {
      return false;
    }
    break;
  case FLOW_ENDPOINT_PUBLISHER:
    if (!is_actor_authorized(cfg->publishers, cfg->publisher_count,
                             ocora_get_actor(g_flow_ctx.ocora_ctx))) {
      return false;
    }
    break;
  }
  return true;
}

/**
 * Validate the flow parameters before receive or send action
 */
static inline ocora_return_t
flow_validate_params(const int fd, const void *data, const size_t len) {
  /* TODO: Check fd against created fd list */
  if (fd < 0 || fd >= OCORAPI_MAX_CHANNELS) {
    OCORA_LOG_ERROR("Unknown flow descriptor: %d", fd);
    return OCORA_RETCODE_BAD_PARAMETER;
  }
  if (data == NULL) {
    OCORA_LOG_ERROR("Data pointer is NULL for fd: %d", fd);
    return OCORA_RETCODE_BAD_PARAMETER;
  }
  if (len < sizeof(OCORA_Flow_FlowMessageHeader)) {
    OCORA_LOG_ERROR("Buffer too small (%zu bytes) for fd: %d", len, fd);
    return OCORA_RETCODE_BAD_PARAMETER;
  }
  if (len > OCORAPI_MAX_PAYLOAD_SIZE) {
    OCORA_LOG_ERROR("Buffer too large (%zu bytes) for fd: %d", len, fd);
    return OCORA_RETCODE_DATA_TOO_LARGE;
  }
  if (!tracker_is_valid_value(&g_flow_ctx.pool_tracker, fd)) {
    OCORA_LOG_ERROR("File descriptor is not in the pool tracker");
    return OCORA_RETCODE_BAD_PARAMETER;
  }
  if (g_flow_ctx.channels[fd] == NULL) {
    OCORA_LOG_ERROR("Flow channel is not openned.");
    return OCORA_RETCODE_ERROR;
  }
  if (!g_flow_ctx.is_initialized) {
    OCORA_LOG_ERROR("Flow not initialized");
    return OCORA_RETCODE_NOT_INITIALIZED;
  }
  return OCORA_RETCODE_OK;
}

/* ------------------------- FUNCTION DECLARATIONS -------------------------- */

/**
 * Check whether the flow connections are defined for application
 * Code generator script generates the macro based on application manifest
 */
bool flow_is_defined(void) {
#ifdef OCORAPI_FLOW_ENABLED
  return true;
#else
  return false;
#endif
}

/**
 * Initialize the flow context, and create the RX/TX threads
 */
ocora_return_t flow_init(void) {
  if (!g_flow_ctx.is_initialized) {
#if OCORAPI_ADAPTER_ENABLED
    if (adapter_init() != OCORA_RETCODE_OK) {
      OCORA_LOG_ERROR("Adaptor initialization failed!");
      return OCORA_RETCODE_ERROR;
    }
#endif
    if (!pool_init(&g_flow_ctx.pool)) {
      OCORA_LOG_ERROR("Pool initialization failed!");
      return OCORA_RETCODE_ERROR;
    }
    if (!tracker_init(&g_flow_ctx.pool_tracker)) {
      OCORA_LOG_ERROR("Pool tracker initialization failed!");
      return OCORA_RETCODE_ERROR;
    }
#if OCORAPI_RUNTIME_ENABLED
    g_flow_ctx.runtime_ctx = runtime_init(&g_flow_ctx);
#endif
#if OCORAPI_VOTING_ENABLED
    if (OCORA_RETCODE_OK != voting_init()) {
      OCORA_LOG_ERROR("Voting initialization failed!");
      return OCORA_RETCODE_ERROR;
    }
#endif
    g_flow_ctx.ocora_ctx = ocora_get_ctx();
    g_flow_ctx.is_initialized = true;
    OCORA_LOG_DEBUG_FLOW("Flow initialized");
  } else {
    OCORA_LOG_ERROR("Flow already initialized");
  }
  return OCORA_RETCODE_OK;
}

void flow_shutdown(void) {
#if OCORAPI_ADAPTER_ENABLED
  adapter_shutdown();
#endif
#if OCORAPI_RUNTIME_ENABLED
  runtime_shutdown();
#endif
  OCORA_LOG_DEBUG_FLOW("flow_shutdown successful");
}

/**
 * Creates a new channel and inserts it at the channel table.
 */
const int flow_open(const int flow, const flow_endpoint_t endpoint) {
  const flow_ops_t *ops = flow_get_ops();
  if (!g_flow_ctx.is_initialized) {
    OCORA_LOG_ERROR("Flow not initialized");
    return OCORA_RETCODE_NOT_INITIALIZED;
  }
  if (!ops->flow_is_valid(flow)) {
    OCORA_LOG_ERROR("Flow not found");
    return OCORA_RETCODE_FLOW_NOT_FOUND;
  }
  if (endpoint < 0 || endpoint >= max_endpoints) {
    OCORA_LOG_ERROR("Unknown endpoint");
    return OCORA_RETCODE_UNKNOWN_ENDPOINT;
  }
  const flow_config_t *cfg = ops->flow_get_config(flow);
  if (endpoint_type_map[endpoint] != cfg->comm_type) {
    OCORA_LOG_ERROR("Flow misconfiguration");
    return OCORA_RETCODE_NOT_ENABLED;
  }
  if (!is_actor_permitted(cfg, endpoint)) {
    OCORA_LOG_ERROR("Actor not permitted");
    return OCORA_RETCODE_NO_PERMISSION;
  }
  flow_channel_t *ch = (flow_channel_t *)malloc(sizeof(flow_channel_t));
  if (ch == NULL) {
    OCORA_LOG_ERROR("Memory allocation failed");
    return OCORA_RETCODE_ERROR;
  }
  ch->flow_id = flow;
  ch->flow_config = cfg;
  ch->endpoint = endpoint;
  int fd = pool_allocate(&g_flow_ctx.pool);
  if (fd < 0) {
    OCORA_LOG_ERROR("Pool allocation failed");
    return OCORA_RETCODE_ERROR;
  }
  if (!tracker_add(&g_flow_ctx.pool_tracker, fd)) {
    OCORA_LOG_ERROR("Adding fd into pool tracker failed.");
    return OCORA_RETCODE_ERROR;
  }

#if OCORAPI_VOTING_ENABLED
  if (endpoint == FLOW_ENDPOINT_REQUESTER ||
      endpoint == FLOW_ENDPOINT_SUBSCRIBER) {
    voting_open(flow, cfg->moon.M, cfg->moon.N);
  }
#endif
#if OCORAPI_ADAPTER_ENABLED
  if (adapter_open(cfg->topic, cfg->name, endpoint, fd) != OCORA_RETCODE_OK) {
    OCORA_LOG_ERROR("Openning adaptor failed.");
    return OCORA_RETCODE_ERROR;
  }
#endif
#if OCORAPI_RUNTIME_ENABLED
  if (runtime_open(fd) != OCORA_RETCODE_OK) {
    OCORA_LOG_ERROR("Registering fd with runtime failed.");
    return OCORA_RETCODE_ERROR;
  }
#endif
  g_flow_ctx.channels[fd] = ch;
  OCORA_LOG_DEBUG_FLOW("flow_open successful, fd = %d", fd);
  return fd;
}

ocora_return_t flow_send(const int fd, const void *data, const size_t len) {
  ocora_return_t rc = flow_validate_params(fd, data, len);
  if (rc != OCORA_RETCODE_OK) {
    return rc;
  }
  uint8_t *buf = (uint8_t *)malloc(len);
  if (buf == NULL) {
    OCORA_LOG_ERROR("Failed to allocate local buffer");
    return OCORA_RETCODE_ERROR;
  }
  memcpy(buf, data, len);
  OCORA_Flow_FlowMessageHeader *hdr = (OCORA_Flow_FlowMessageHeader *)buf;
  uint64_t current_seq = atomic_fetch_add(&g_sequence, 1);
  struct timespec ts;
  clock_gettime(CLOCK_REALTIME, &ts);
  /* Header injection */
  hdr->flow_id = g_flow_ctx.channels[fd]->flow_id;
  hdr->actor_id = ocora_get_actor(g_flow_ctx.ocora_ctx);
  hdr->replica_id = ocora_get_replica(g_flow_ctx.ocora_ctx);
  hdr->seq = (current_seq) % FLOW_MAX_SEQ;
  hdr->epoch = (int64_t)(current_seq / FLOW_MAX_SEQ);
  hdr->platform_ts_ns = (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
  hdr->total_size = len;
#if OCORAPI_RUNTIME_ENABLED
  if (OCORA_RETCODE_OK != runtime_send(fd, buf, len)) {
    OCORA_LOG_ERROR("runtime_send failed");
    free(buf);
    return OCORA_RETCODE_ERROR;
  }
#endif
  free(buf);
  OCORA_LOG_DEBUG_FLOW("flow_send successful");
  return OCORA_RETCODE_OK;
}

ocora_return_t flow_receive(const int fd, void *out, const size_t len) {
  ocora_return_t rc = flow_validate_params(fd, out, len);
  if (rc != OCORA_RETCODE_OK) {
    return rc;
  }
#if OCORAPI_RUNTIME_ENABLED
  if (OCORA_RETCODE_OK != runtime_receive(fd, out, len)) {
    OCORA_LOG_ERROR("runtime_receive failed");
    return OCORA_RETCODE_ERROR;
  }
#endif
  OCORA_Flow_FlowMessageHeader *hdr = (OCORA_Flow_FlowMessageHeader *)out;
  OCORA_LOG_DEBUG_FLOW("Message header :: %d %d %d %d %d %d %d", hdr->flow_id,
                       hdr->actor_id, hdr->replica_id, hdr->seq, hdr->epoch,
                       hdr->platform_ts_ns, hdr->total_size);
  return OCORA_RETCODE_OK;
}

ocora_return_t flow_receive_timeout(const int fd, void *out, const size_t len,
                                    uint32_t timeout_ms) {
  ocora_return_t rc = flow_validate_params(fd, out, len);
  if (rc != OCORA_RETCODE_OK) {
    return rc;
  }
#if OCORAPI_RUNTIME_ENABLED
  rc = runtime_receive_timeout(fd, out, len, timeout_ms);
  if (rc != OCORA_RETCODE_OK) {
    if (rc != OCORA_RETCODE_TIMEOUT) {
      OCORA_LOG_ERROR("runtime_receive_timeout failed");
    }
    return rc;
  }
#endif
  OCORA_Flow_FlowMessageHeader *hdr = (OCORA_Flow_FlowMessageHeader *)out;
  OCORA_LOG_DEBUG_FLOW("Message header :: %d %d", hdr->flow_id, hdr->seq);
  return OCORA_RETCODE_OK;
}

ocora_return_t flow_close(const int fd) {
  if (!tracker_is_valid_value(&g_flow_ctx.pool_tracker, fd)) {
    OCORA_LOG_ERROR("File descriptor with %d is not in the pool tracker", fd);
    return OCORA_RETCODE_BAD_PARAMETER;
  }
  if (!pool_free(&g_flow_ctx.pool, fd)) {
    OCORA_LOG_ERROR("Freeing pool with %d failed", fd);
    return OCORA_RETCODE_ERROR;
  }
  if (!tracker_delete_at(&g_flow_ctx.pool_tracker, fd)) {
    OCORA_LOG_ERROR("Removing handle %d from the pool tracker failed", fd);
    return OCORA_RETCODE_ERROR;
  }
#if OCORAPI_ADAPTER_ENABLED
  if (adapter_close(fd) != OCORA_RETCODE_OK) {
    OCORA_LOG_ERROR("Closing adaptor with fd = %d failed.", fd);
    return OCORA_RETCODE_ERROR;
  }
#endif
#if OCORAPI_VOTING_ENABLED
  voting_close(g_flow_ctx.channels[fd]->flow_id);
#endif
  OCORA_LOG_DEBUG_FLOW("flow_close successful");
  return OCORA_RETCODE_OK;
}

bool flow_voting_enabled(const int fd) {
  if (fd >= 0 && fd < OCORAPI_MAX_CHANNELS) {
    return g_flow_ctx.channels[fd]->flow_config->voting_enabled;
  } else {
    OCORA_LOG_ERROR("Unknown flow descriptor");
    return false;
  }
}

int flow_get_flow_id(const int fd) {
  if (fd >= 0 && fd < OCORAPI_MAX_CHANNELS && g_flow_ctx.channels[fd] != NULL) {
    return (int)g_flow_ctx.channels[fd]->flow_id;
  }
  OCORA_LOG_ERROR("Unknown flow descriptor: %d", fd);
  return -1;
}

#endif // OCORAPI_FLOW_ENABLED