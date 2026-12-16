/*****************************************************************************
 * @file
 *   voting.c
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
 *   OCORA PI Voting module implementation
 *
 ******************************************************************************/

#if OCORAPI_VOTING_ENABLED

#include <string.h>
#include <stdlib.h>
#include "ocorapi_types.h"
#include "gettime.h"
#include "FlowMessageHeader.h"
#include "voting_private.h"
#include "tracker.h"

/* Voting MooN */
typedef struct voting_moon {
    size_t m;
    size_t n;
} voting_moon_t;

/* Voting session for each channel to hold state between function calls */
typedef struct {
    size_t      handle;
    bool        is_voted;
    bool        is_window_active;
    uint32_t    expected_actor;
    /* assigned by the first message arrival */
    uint64_t    expected_seq;       
    /* timestamp of first message arrival */
    long        start_time;         
    voting_moon_t moon;
    size_t      count;
    raw_message_t buf[OCORAPI_MAX_ACTOR_REPLICAS];
    raw_message_t final;
    uint64_t    replicas_id[OCORAPI_MAX_ACTOR_REPLICAS];
} voting_session_t;

/* Voting context */
typedef struct voting_ctx {
    bool                is_initialized;
    tracker_t           pool_tracker;
    voting_session_t*   sessions[OCORAPI_MAX_CHANNELS];
} voting_ctx_t;

/* ------------------------- GLOBAL VARIABLES ------------------------------ */

voting_ctx_t g_voting_ctx;

/* ------------------------- HELPER FUNCTIONS ------------------------------ */

/**
 * Reset context for the next round by clearing state, but do not free memory 
 */
static void voting_reset_ctx(voting_session_t *ctx) {
    ctx->is_window_active = false;
    ctx->start_time = 0;
    ctx->count = 0;
    memset(ctx->buf, 0, sizeof(ctx->buf));
}

/**
 * Finalize voting session when time window expires or when N messages arrived 
 */
static voting_state_t voting_finalize_session(voting_session_t *ctx) {
    OCORA_LOG_DEBUG_VOTING("Finalizing voting session. Received: %d/%d\n", ctx->count, ctx->moon.n);
    voting_state_t ret = VOTING_STATE_OK;
    /* Check attendance ( < M ) */
    if (ctx->count < ctx->moon.m) {
        for (int i = 0; i < ctx->count; i++) {
            OCORA_LOG_DEBUG_VOTING("Replica ID %d for handle = %d sent data!", ctx->replicas_id[i], ctx->handle);
        }
        OCORA_LOG_ERROR("Insufficient messages (%d < M=%d).\n", ctx->count, ctx->moon.m);
        ret = VOTING_STATE_FAIL;
    } else {
        /* Check consensus */
        int max_consensus = 0;
        size_t hdr_len = sizeof(OCORA_Flow_FlowMessageHeader);
        for (int i = 0; i < ctx->count; i++) {
            int current_matches = 0;
            OCORA_Flow_FlowMessageHeader *hdr = (OCORA_Flow_FlowMessageHeader *)ctx->buf[i].payload;
            for (int j = 0; j < ctx->count; j++) {
                if (memcmp(ctx->buf[i].payload + hdr_len, 
                           ctx->buf[j].payload + hdr_len, 
                           (hdr->total_size - hdr_len)) == 0) {
                    current_matches++;
                }
            }
            if (current_matches > max_consensus) {
                max_consensus = current_matches;
                memcpy(&ctx->final, &ctx->buf[i], sizeof(raw_message_t));
            }
        }
        if (max_consensus >= ctx->moon.m) {
            OCORA_LOG_DEBUG_VOTING("Consensus reached. Votes: %d", max_consensus);
            
            /* Log for further diagnosing */
            /* TODO: integrate it with diagnostic component */
            if (max_consensus < ctx->count) {
                OCORA_Flow_FlowMessageHeader *hdr = (OCORA_Flow_FlowMessageHeader *)&ctx->final;
                for(int i=0; i<ctx->count; i++) {
                    if(memcmp(ctx->buf[i].payload + hdr_len, 
                              ctx->final.payload + hdr_len, 
                              (hdr->total_size - hdr_len)) != 0) {
                        OCORA_LOG_DEBUG_VOTING("Replica %d of Actor %d sent a different data!", ctx->replicas_id[i], ctx->expected_actor);
                    }
                }
            }
            ret = VOTING_STATE_OK;
        } else {
            OCORA_LOG_ERROR("Split vote (Max Agreement: %d < M=%d)", max_consensus, ctx->moon.m);
            ret = VOTING_STATE_FAIL;
        }
    }
    voting_reset_ctx(ctx);
    return ret;
}

/* ------------------------- FUNCTION DECLARATIONS ------------------------- */

ocora_return_t voting_init() {
    if(!g_voting_ctx.is_initialized) {
        g_voting_ctx.is_initialized = true;
        if(!tracker_init(&g_voting_ctx.pool_tracker)) {
            OCORA_LOG_ERROR("Tracker initialization failed.");
            return OCORA_RETCODE_ERROR;
        }
    }
    return OCORA_RETCODE_OK;
}

ocora_return_t voting_shutdown() {
    if(g_voting_ctx.is_initialized) {
        g_voting_ctx.is_initialized = false;
        g_voting_ctx.pool_tracker.count = 0;
        for(int i=0; i<OCORAPI_MAX_CHANNELS; i++) {
            free(g_voting_ctx.sessions[i]);
            g_voting_ctx.sessions[i] = NULL; 
        }
    }
    return OCORA_RETCODE_OK;
}

ocora_return_t voting_open(size_t handle, size_t m, size_t n) 
{
    if(!g_voting_ctx.is_initialized) {
        OCORA_LOG_ERROR("Voting not initialized");
        return OCORA_RETCODE_NOT_INITIALIZED;
    }
    if(!tracker_add(&g_voting_ctx.pool_tracker, handle)) {
        OCORA_LOG_ERROR("Adding handler into tracker failed!");
        return OCORA_RETCODE_ERROR;
    }

    voting_session_t *sess = (voting_session_t*)malloc(sizeof(voting_session_t));
    if (!sess) {
        OCORA_LOG_ERROR("Memory allocation failed");
        return OCORA_RETCODE_ERROR;
    }
    memset(sess, 0, sizeof(voting_session_t));
    sess->handle = handle;
    sess->is_window_active = false;
    sess->moon.m = m;
    sess->moon.n = n;
    g_voting_ctx.sessions[handle] = sess;
    
    OCORA_LOG_DEBUG_VOTING("New voting session with %d created", handle);
    return OCORA_RETCODE_OK;
}

ocora_return_t voting_close(size_t handle) 
{
    if (g_voting_ctx.is_initialized) {
        if(!tracker_is_valid_value(&g_voting_ctx.pool_tracker, handle)) {
            OCORA_LOG_ERROR("Handle is not in the pool tracker");
            return OCORA_RETCODE_BAD_PARAMETER;
        }
        if(!tracker_delete_at(&g_voting_ctx.pool_tracker, handle)) {
            OCORA_LOG_ERROR("Removing handle %d from the pool tracker failed", handle);
            return OCORA_RETCODE_ERROR;
        }
        if(g_voting_ctx.sessions[handle] == NULL) {
            OCORA_LOG_ERROR("Voting session already closed!");
            return OCORA_RETCODE_OK;
        }
        free(g_voting_ctx.sessions[handle]);
        g_voting_ctx.sessions[handle] = NULL; 
        return OCORA_RETCODE_OK;
    }
    OCORA_LOG_DEBUG_VOTING("Voting session with %d closed", handle);
    return OCORA_RETCODE_OK;
}

/* Called periodically in listener loop */
void voting_check_timeout() 
{
    voting_state_t ret;
    long current_time = get_time_ms();
    /* Check voting time windows for all all open sessions */
    for(size_t i=0; i<g_voting_ctx.pool_tracker.count; i++) {
        if(g_voting_ctx.sessions[g_voting_ctx.pool_tracker.list[i]]->is_window_active) {
            long start_time = g_voting_ctx.sessions[g_voting_ctx.pool_tracker.list[i]]->start_time;
            if ((current_time - start_time) > OCORAPI_VOTING_TIME_WINDOW_MS) {
                ret = voting_finalize_session(g_voting_ctx.sessions[g_voting_ctx.pool_tracker.list[i]]);
                if(ret != VOTING_STATE_OK)
                    OCORA_LOG_ERROR("Finalizing voting session with %d failed!", g_voting_ctx.pool_tracker.list[i]);
            }
        }
    }
}

/* Called in listener when a message arrives */
voting_state_t voting_process_incoming(size_t handle, raw_message_t* data, raw_message_t* out) 
{
    if (data == NULL) {
        OCORA_LOG_ERROR("Data pointer is NULL");
        return VOTING_STATE_ERROR;
    }
    if (g_voting_ctx.is_initialized) {
        if(!tracker_is_valid_value(&g_voting_ctx.pool_tracker, handle)) {
            OCORA_LOG_ERROR("Handle is not in the pool tracker");
            return VOTING_STATE_ERROR;
        }
        voting_session_t *ctx = g_voting_ctx.sessions[handle];
        if (ctx == NULL) {
            OCORA_LOG_ERROR("Voting session with %d not found!", handle);
            return VOTING_STATE_ERROR;
        }
        OCORA_Flow_FlowMessageHeader *header = (OCORA_Flow_FlowMessageHeader *)data->payload;
        /* Start new time window if not active */
        if (!ctx->is_window_active) {
            ctx->is_window_active = true;
            ctx->expected_actor = header->actor_id;
            ctx->expected_seq = header->seq;
            ctx->start_time = get_time_ms();
            ctx->count = 0;
            OCORA_LOG_DEBUG_VOTING("New voting window started by Node %d (Seq: %d)", header->actor_id, header->seq);
        } else {
            /* Validate the sending actor */
            if (header->actor_id != ctx->expected_actor) {
                OCORA_LOG_DEBUG_VOTING("Ignored Node %d. Actor %d != Expected %d", header->actor_id, header->actor_id, ctx->expected_actor);
                return VOTING_STATE_PENDING;
            }
        }

        ctx->buf[ctx->count] = *data;
        ctx->replicas_id[ctx->count] = header->replica_id;
        ctx->count++;

        /* Check if N messages arrived successfully */
        if (ctx->count == ctx->moon.n) {
            OCORA_LOG_DEBUG_VOTING("All N messages arrived.");
            voting_state_t ret = voting_finalize_session(ctx);
            memcpy(out, &ctx->final, sizeof(raw_message_t));
            return ret;
        }
    }
    return VOTING_STATE_PENDING;
}

#endif // OCORAPI_VOTING_ENABLED
