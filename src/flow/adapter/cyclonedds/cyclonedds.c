/*****************************************************************************
 * @file
 *   cyclonedds.c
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
 *   OCORA PI Adapter module's CycloneDDS implementation
 *
 ******************************************************************************/

#if OCORAPI_FLOW_ENABLED
#if OCORAPI_ADAPTER_ENABLED
#if OCORAPI_CYCLONEDDS_ENABLED

/* ------------------------- FILE INCLUSION -------------------------------- */

#define _POSIX_C_SOURCE 199309L

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "adapter.h"
#include "tracker.h"
#include "cyclonedds_private.h"

#define DDS_TIMEOUT_MS 1500


typedef struct cyclone_qos {
    dds_history_kind_t     history;
    dds_ownership_kind_t   ownership;
    dds_liveliness_kind_t  liveliness;
    dds_reliability_kind_t reliability;
  } cyclone_qos_t;

/**
 * Context containing variables shared over all topics
 */
typedef struct cyclone_ctx {
    dds_entity_t  domain;
    dds_entity_t  participant;
    dds_entity_t  shutdown_guard;
    dds_entity_t  waitset;
    cyclone_qos_t qos;
} cyclone_ctx_t;

/**
 * Channel data structure per topic
 */
typedef struct dds_channel {
    bool is_active;
    /* Flow endpoint from App manifest */
    uint32_t endpoint_type;                     
    /* size of the DDS topic type in bytes */
    size_t msg_size;                            
    dds_entity_t topic;
    union {
        dds_entity_t writer;
        dds_entity_t reader;
    } entity;
    dds_entity_t read_cond;
} dds_channel_t;

typedef struct adapter_ctx {
    bool is_initialized;
    tracker_t pool_tracker;
    cyclone_ctx_t cyclone_ctx; 
    /* Pointer to the underlying DDS context */
    dds_channel_t* dds[OCORAPI_MAX_CHANNELS];   
} adapter_ctx_t;

/* ------------------------- GLOBAL VARIABLES ------------------------------ */

static adapter_ctx_t g_adapter_ctx;

/* ------------------------- LISTENER CALLBACKS ---------------------------- */

/**
 * Callback when DDS subscription matches
 */
static void on_subscription_matched(dds_entity_t rd, const dds_subscription_matched_status_t status, void *arg)
{
    (void)rd; (void)arg;
    fprintf(stderr, "[subscription_matched] current=%d (change=%+d, total_ever=%d)\n",
            status.current_count, status.current_count_change, status.total_count);
    fflush(stderr);
    OCORA_LOG_DEBUG_ADAPTER("DDS matched writers: current=%d (change=%+d, total_ever=%d)",
                            status.current_count, status.current_count_change, status.total_count);
}

/* ------------------------- FUNCTION DEFINITIONS ------------------------------ */

ocora_return_t adapter_init(void) 
{
    if(!g_adapter_ctx.is_initialized)   {
        g_adapter_ctx.cyclone_ctx.domain = DDS_DOMAIN_DEFAULT;
        g_adapter_ctx.cyclone_ctx.participant = dds_create_participant(g_adapter_ctx.cyclone_ctx.domain, NULL, NULL);
        /* Create Shutdown Guard and WaitSet */
        g_adapter_ctx.cyclone_ctx.shutdown_guard = dds_create_guardcondition(g_adapter_ctx.cyclone_ctx.participant);
        g_adapter_ctx.cyclone_ctx.waitset = dds_create_waitset(adapter_get_participant());
        g_adapter_ctx.is_initialized = true;
        dds_waitset_attach(g_adapter_ctx.cyclone_ctx.waitset, g_adapter_ctx.cyclone_ctx.shutdown_guard, g_adapter_ctx.cyclone_ctx.shutdown_guard);
        if(!tracker_init(&g_adapter_ctx.pool_tracker)) {
            OCORA_LOG_ERROR("Tracker initialization failed.");
            return OCORA_RETCODE_ERROR;
        }
    } else if(g_adapter_ctx.pool_tracker.count>0) {
        OCORA_LOG_ERROR("Adapter already initialized. Probably in use.");
        return OCORA_RETCODE_IN_OPERATION;
    }
    return OCORA_RETCODE_OK;
}

ocora_return_t adapter_shutdown(void) 
{
    if(g_adapter_ctx.is_initialized) {
        dds_set_guardcondition(g_adapter_ctx.cyclone_ctx.shutdown_guard, true); 
        g_adapter_ctx.is_initialized = false;
        g_adapter_ctx.pool_tracker.count = 0;
        for(int i=0; i<OCORAPI_MAX_CHANNELS; i++) {
            free(g_adapter_ctx.dds[i]);
            g_adapter_ctx.dds[i] = NULL; 
        }
        return OCORA_RETCODE_OK;
    } else {
        OCORA_LOG_ERROR("Adapter not initialized");
        return OCORA_RETCODE_NOT_INITIALIZED;
    }
}

ocora_return_t adapter_open(const void* descriptor, const char* name, const uint32_t endpoint_type, size_t handle) 
{
    if(!descriptor && !name) {
        OCORA_LOG_ERROR("Null arguments");
        return OCORA_RETCODE_BAD_PARAMETER;
    }
    if(!g_adapter_ctx.is_initialized) {
        OCORA_LOG_ERROR("Adapter not initialized");
        return OCORA_RETCODE_NOT_INITIALIZED;
    }
    if(!tracker_add(&g_adapter_ctx.pool_tracker, handle)) {
        OCORA_LOG_ERROR("Adding handler into tracker failed!");
        return OCORA_RETCODE_ERROR;
    }
    dds_channel_t* dds = malloc(sizeof(dds_channel_t));
    if(dds == NULL) {
        OCORA_LOG_ERROR("Memory allocation failed!");
        return OCORA_RETCODE_ERROR;
    }
    dds->topic = dds_create_topic(g_adapter_ctx.cyclone_ctx.participant, (const dds_topic_descriptor_t*)descriptor, name, NULL, NULL);
    if (dds->topic < 0)  {
        free(dds);
        OCORA_LOG_ERROR("Creating DDS topic failed: %s", dds_strretcode(-dds->topic));
        return OCORA_RETCODE_ERROR;
    }
    dds->msg_size = ((const dds_topic_descriptor_t*)descriptor)->m_size;

    switch((flow_endpoint_t)endpoint_type) {
        case FLOW_ENDPOINT_REQUESTER:
        /* TODO: Implementation of Requester open */
        break;
        case FLOW_ENDPOINT_RESPONDER:
        /* TODO: Implementation of Responder open */
        break;
        case FLOW_ENDPOINT_SUBSCRIBER: {
            dds_qos_t *rqos = dds_create_qos();
            dds_qset_history(rqos, DDS_HISTORY_KEEP_LAST, OCORAPI_QUEUE_SIZE);
            dds_listener_t *lst = dds_create_listener(NULL);
            dds_lset_subscription_matched(lst, on_subscription_matched);
            /* TODO: Add dds_lset_requested_deadline_missed to reflect inform_requestor_about_exceeded_delivery_time */
            dds->entity.reader = dds_create_reader(g_adapter_ctx.cyclone_ctx.participant, dds->topic, rqos, lst);
            dds_delete_listener(lst);
            dds_delete_qos(rqos);
            dds->read_cond = dds_create_readcondition(dds->entity.reader, DDS_NOT_READ_SAMPLE_STATE);
            dds_waitset_attach(g_adapter_ctx.cyclone_ctx.waitset, dds->read_cond, (dds_attach_t)dds->read_cond);
            OCORA_LOG_DEBUG_ADAPTER("Created a reader with read condition for FLOW_ENDPOINT_SUBSCRIBER");
        } break;
        case FLOW_ENDPOINT_PUBLISHER:
            /* TODO: Add dds_qset_latency_budget to reflect maximum_message_delivery_time_ms */
            dds->entity.writer = dds_create_writer(g_adapter_ctx.cyclone_ctx.participant, dds->topic, NULL, NULL);
            OCORA_LOG_DEBUG_ADAPTER("Created a writer for FLOW_ENDPOINT_PUBLISHER");
        break;
        default:
            OCORA_LOG_ERROR("Unknown end point type");
        break;
    }
    dds->endpoint_type = endpoint_type;
    dds->is_active = true;
    g_adapter_ctx.dds[handle] = dds;
    return OCORA_RETCODE_OK;
}

ocora_return_t adapter_close(size_t handle) {
    if (g_adapter_ctx.is_initialized) {
        if(!tracker_is_valid_value(&g_adapter_ctx.pool_tracker, handle)) {
            OCORA_LOG_ERROR("Handle is not in the tracker");
            return OCORA_RETCODE_BAD_PARAMETER;
        }
        if(!tracker_delete_at(&g_adapter_ctx.pool_tracker, handle)) {
            OCORA_LOG_ERROR("Removing handle from the pool tracker failed");
            return OCORA_RETCODE_ERROR;
        }
        if(!g_adapter_ctx.dds[handle]->is_active) {
            OCORA_LOG_ERROR("DDS channel is not active");
            return OCORA_RETCODE_NOT_INITIALIZED;
        }
        dds_delete(g_adapter_ctx.dds[handle]->topic);
        dds_delete(g_adapter_ctx.dds[handle]->read_cond);
        switch(g_adapter_ctx.dds[handle]->endpoint_type) {
            case FLOW_ENDPOINT_REQUESTER:
            /* TODO: Implementation of Requester close */
            break;
            case FLOW_ENDPOINT_RESPONDER:
            /* TODO: Implementation of Responder close */
            break;
            case FLOW_ENDPOINT_SUBSCRIBER:
                dds_delete(g_adapter_ctx.dds[handle]->entity.reader);
            break;
            case FLOW_ENDPOINT_PUBLISHER:
                dds_delete(g_adapter_ctx.dds[handle]->entity.writer);
            break;
            default:
                OCORA_LOG_ERROR("Unknown end point type");
            break;
        }
        g_adapter_ctx.dds[handle]->is_active = false;
        free(g_adapter_ctx.dds[handle]);
        g_adapter_ctx.dds[handle] = NULL; 
        return OCORA_RETCODE_OK;  
    } else {
        OCORA_LOG_ERROR("DDS channel is not active");
        return OCORA_RETCODE_NOT_INITIALIZED;
    }
}

ocora_return_t adapter_write(size_t handle, const raw_message_t* buf) {
    if(!tracker_is_valid_value(&g_adapter_ctx.pool_tracker, handle)) {
        OCORA_LOG_ERROR("Handle is not in the tracker");
        return OCORA_RETCODE_BAD_PARAMETER;
    }   
    if (g_adapter_ctx.dds[handle]->is_active) {
        dds_return_t rc = dds_write(g_adapter_ctx.dds[handle]->entity.writer, buf->payload);
        if (rc != DDS_RETCODE_OK)   {
            OCORA_LOG_ERROR("DDS write failed: Error code %s", dds_strretcode(-rc));
            return OCORA_RETCODE_ERROR;
            }
        OCORA_LOG_DEBUG_ADAPTER("DDS write succeeded");
        return OCORA_RETCODE_OK;
    } else {
        OCORA_LOG_ERROR("Channel is not active");
        return OCORA_RETCODE_NOT_INITIALIZED;
    }
}

ocora_return_t adapter_read(size_t handle, raw_message_t* buf[OCORAPI_QUEUE_SIZE], size_t* count) 
{
    if(!tracker_is_valid_value(&g_adapter_ctx.pool_tracker, handle)) {
        OCORA_LOG_ERROR("Handle is not in the tracker");
        return OCORA_RETCODE_BAD_PARAMETER;
    } 
    void* samples[OCORAPI_QUEUE_SIZE];
    memset(samples, 0, sizeof(samples));
    dds_sample_info_t infos[OCORAPI_QUEUE_SIZE];
    int data_cnt = 0;
    ocora_return_t ret = OCORA_RETCODE_OK;

    dds_return_t rc = dds_take(g_adapter_ctx.dds[handle]->entity.reader, samples, infos, OCORAPI_QUEUE_SIZE, OCORAPI_QUEUE_SIZE);
    if (rc < 0) {
        OCORA_LOG_ERROR("dds_take: %s\n", dds_strretcode(-rc));
        *count=0;
        ret = OCORA_RETCODE(rc);
    } else {
        /* bursting messages */
        for (int i = 0; i < rc && data_cnt < OCORAPI_QUEUE_SIZE; i++) {
            if (infos[i].valid_data) {
                memcpy(buf[data_cnt]->payload, samples[i], g_adapter_ctx.dds[handle]->msg_size);
                buf[data_cnt]->len = g_adapter_ctx.dds[handle]->msg_size;
                clock_gettime(CLOCK_REALTIME, &buf[data_cnt]->arrival_time);
                data_cnt++;
            }
        }
        dds_return_loan(g_adapter_ctx.dds[handle]->entity.reader, samples, rc);
        *count = (size_t)data_cnt;
    }
    return ret;
}

ocora_return_t adapter_attach_waitset(size_t handle, const waitset_t type) {
    if(!tracker_is_valid_value(&g_adapter_ctx.pool_tracker, handle)) {
        OCORA_LOG_ERROR("Handle is not in the tracker");
        return OCORA_RETCODE_BAD_PARAMETER;
    } 
    switch(type) {
        case GUARDCOND:
            dds_waitset_attach(g_adapter_ctx.cyclone_ctx.waitset, g_adapter_ctx.cyclone_ctx.shutdown_guard, g_adapter_ctx.cyclone_ctx.shutdown_guard);
        break;
        case READCOND:
            dds_waitset_attach(g_adapter_ctx.cyclone_ctx.waitset, g_adapter_ctx.dds[handle]->read_cond, g_adapter_ctx.dds[handle]->read_cond);
        break;
    }
    return OCORA_RETCODE_OK;
}

int32_t adapter_get_shutdown_guard(void) 
{ 
    return g_adapter_ctx.cyclone_ctx.shutdown_guard;
}

int32_t adapter_get_participant(void) 
{ 
    return g_adapter_ctx.cyclone_ctx.participant;
}

int32_t adapter_get_waitset(void) 
{ 
    return g_adapter_ctx.cyclone_ctx.waitset;
}

int32_t adapter_wait_waitset(dds_attach_t* triggers)
{
    return dds_waitset_wait(g_adapter_ctx.cyclone_ctx.waitset, triggers, OCORAPI_MAX_CHANNELS + 1, DDS_MSECS(DDS_TIMEOUT_MS));
}

int32_t adapter_get_readcond(size_t handle)
{
    if(!tracker_is_valid_value(&g_adapter_ctx.pool_tracker, handle)) {
        OCORA_LOG_ERROR("Handle is not in the tracker");
        return OCORA_RETCODE_ERROR;
    } 
    return g_adapter_ctx.dds[handle]->read_cond;
}

#endif // OCORAPI_CYCLONEDDS_ENABLED
#endif // OCORAPI_ADAPTER_ENABLED
#endif // OCORAPI_FLOW_ENABLED