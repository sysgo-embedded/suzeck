#ifndef _OCORA_PI_API_TYPES_H_
#define _OCORA_PI_API_TYPES_H_

/*****************************************************************************
 * @file
 *   ocorapi_types.h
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
 *   All public types, enums, structs, constants, and macros for the OCORA PI API.
 *
 ******************************************************************************/

/* ---------------------------- FILE INCLUSION ----------------------------- */

#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdbool.h>
#include <time.h>
#include <stddef.h>

/* ------------------- FEATURE FLAGS ---------------------------------------- */

#ifndef OCORAPI_FLOW_ENABLED
    #define OCORAPI_FLOW_ENABLED 1
#endif

#ifndef OCORAPI_RUNTIME_ENABLED
    #define OCORAPI_RUNTIME_ENABLED 1
#endif

#ifndef OCORAPI_VOTING_ENABLED
    #define OCORAPI_VOTING_ENABLED 1
#endif

#ifndef OCORAPI_CONSENSUS_ENABLED
    #define OCORAPI_CONSENSUS_ENABLED 1
#endif

/* ------------------- RETURN TYPE ------------------------------------------ */

typedef int32_t ocora_return_t;

/* ------------------- RETURN CODES ----------------------------------------- */

#define OCORA_RETCODE_OK                        (0)   /**< Success */
#define OCORA_RETCODE_ERROR                     (-1)  /**< Non specific error */
#define OCORA_RETCODE_UNSUPPORTED               (-2)  /**< Feature unsupported */
#define OCORA_RETCODE_BAD_PARAMETER             (-3)  /**< Bad parameter value */
#define OCORA_RETCODE_PRECONDITION_NOT_MET      (-4)  /**< Precondition for operation not met */
#define OCORA_RETCODE_OUT_OF_RESOURCES          (-5)  /**< Operation failed due to lack of resources */
#define OCORA_RETCODE_NOT_ENABLED               (-6)  /**< Configurable feature is not enabled */
#define OCORA_RETCODE_IMMUTABLE_POLICY          (-7)  /**< Attempt to modify an immutable policy */
#define OCORA_RETCODE_INCONSISTENT_POLICY       (-8)  /**< Policy used with inconsistent values */
#define OCORA_RETCODE_ALREADY_DELETED           (-9)  /**< Attempt to delete something more than once */
#define OCORA_RETCODE_TIMEOUT                   (-10) /**< A timeout has occurred */
#define OCORA_RETCODE_NO_DATA                   (-11) /**< Expected data is not provided */
#define OCORA_RETCODE_ILLEGAL_OPERATION         (-12) /**< Function called when it should not be */
#define OCORA_RETCODE_NOT_ALLOWED_BY_SECURITY   (-13) /**< Credentials are not enough to use the function */
#define OCORA_RETCODE_IN_OPERATION              (-14) /**< Processing is still in progress */
#define OCORA_RETCODE_VOTING_FAILED             (-15) /**< A voting failed */
#define OCORA_RETCODE_OK_WITH_WARNING           (-16) /**< Success with warning */
#define OCORA_RETCODE_ACTOR_NOT_FOUND           (-17) /**< Actor not found */
#define OCORA_RETCODE_FLOW_NOT_FOUND            (-18) /**< Flow not found */
#define OCORA_RETCODE_NO_PERMISSION             (-19) /**< No permission to perform the operation */
#define OCORA_RETCODE_CONVERSION_ERROR          (-20) /**< Error converting DDS error code to OCORA error code */
#define OCORA_RETCODE_NOT_INITIALIZED           (-21) /**< Not initialized */
#define OCORA_RETCODE_UNKNOWN_ENDPOINT          (-22) /**< Unknown endpoint */
#define OCORA_RETCODE_BUFFER_FULL               (-23) /**< Buffer is full */
#define OCORA_RETCODE_BUFFER_TOO_SMALL          (-24) /**< Buffer size is not sufficient */
#define OCORA_RETCODE_DATA_TOO_LARGE            (-25) /**< Data exceeds the allowed size */
#define OCORA_RETCODE_NOT_LEADER                (-26) /**< Not leader in consensus */
#define OCORA_RETCODE_OUT_OF_BOUND              (-27) /**< Operation fails because of out of boundary */

/* ------------------- LOGGING ---------------------------------------------- */

typedef enum {
    OCORA_LOG_INFO,
    OCORA_LOG_WARN,
    OCORA_LOG_ERROR,
    OCORA_LOG_DEBUG_OCORA,
    OCORA_LOG_DEBUG_FLOW,
    OCORA_LOG_DEBUG_RUNTIME,
    OCORA_LOG_DEBUG_ADAPTER,
    OCORA_LOG_DEBUG_VOTING,
    OCORA_LOG_DEBUG_CONSENSUS,
    OCORA_LOG_DEBUG_STATE
} LogLevel;

/* Forward declaration required by the macros below */
void log_message(LogLevel level, const char* file, int line, const char* fmt, ...);

#define OCORA_LOG_INFO(...)  log_message(OCORA_LOG_INFO,  __FILE__, __LINE__, __VA_ARGS__)
#define OCORA_LOG_WARN(...)  log_message(OCORA_LOG_WARN,  __FILE__, __LINE__, __VA_ARGS__)
#define OCORA_LOG_ERROR(...) log_message(OCORA_LOG_ERROR, __FILE__, __LINE__, __VA_ARGS__)

#if OCORAPI_DEBUG_OCORA
    #define OCORA_LOG_DEBUG_OCORA(...) log_message(OCORA_LOG_DEBUG_OCORA, __FILE__, __LINE__, __VA_ARGS__)
#else
    #define OCORA_LOG_DEBUG_OCORA(...) ((void)0)
#endif

#if OCORAPI_DEBUG_FLOW
    #define OCORA_LOG_DEBUG_FLOW(...) log_message(OCORA_LOG_DEBUG_FLOW, __FILE__, __LINE__, __VA_ARGS__)
#else
    #define OCORA_LOG_DEBUG_FLOW(...) ((void)0)
#endif

#if OCORAPI_DEBUG_RUNTIME
    #define OCORA_LOG_DEBUG_RUNTIME(...) log_message(OCORA_LOG_DEBUG_RUNTIME, __FILE__, __LINE__, __VA_ARGS__)
#else
    #define OCORA_LOG_DEBUG_RUNTIME(...) ((void)0)
#endif

#if OCORAPI_DEBUG_ADAPTER
    #define OCORA_LOG_DEBUG_ADAPTER(...) log_message(OCORA_LOG_DEBUG_ADAPTER, __FILE__, __LINE__, __VA_ARGS__)
#else
    #define OCORA_LOG_DEBUG_ADAPTER(...) ((void)0)
#endif

#if OCORAPI_DEBUG_VOTING
    #define OCORA_LOG_DEBUG_VOTING(...) log_message(OCORA_LOG_DEBUG_VOTING, __FILE__, __LINE__, __VA_ARGS__)
#else
    #define OCORA_LOG_DEBUG_VOTING(...) ((void)0)
#endif

#if OCORAPI_DEBUG_CONSENSUS
    #define OCORA_LOG_DEBUG_CONSENSUS(...) log_message(OCORA_LOG_DEBUG_CONSENSUS, __FILE__, __LINE__, __VA_ARGS__)
#else
    #define OCORA_LOG_DEBUG_CONSENSUS(...) ((void)0)
#endif

#if OCORAPI_DEBUG_STATE
    #define OCORA_LOG_DEBUG_STATE(...) log_message(OCORA_LOG_DEBUG_STATE, __FILE__, __LINE__, __VA_ARGS__)
#else
    #define OCORA_LOG_DEBUG_STATE(...) ((void)0)
#endif

#define OCORA_CONFIG_VOTING(state) ((state) == FLOW_VOTING_ENABLED ? "ENABLED" : "DISABLED")

/* ------------------- SAFETY INTEGRITY LEVEL ------------------------------- */

typedef enum {
    SAFETY_LEVEL_SIL_1,
    SAFETY_LEVEL_SIL_2,
    SAFETY_LEVEL_SIL_3,
    SAFETY_LEVEL_SIL_4,
    SAFETY_LEVEL_COUNT
} safety_levels_t;

/* ------------------- ACTOR CONSTANTS -------------------------------------- */

#define OCORAPI_ACTOR_NAME      "OCORAPI_ACTOR_NAME"
#define OCORAPI_ACTOR_IP        "OCORAPI_ACTOR_IP"
#define OCORAPI_ACTOR_NAMESPACE "OCORAPI_K8S_NAMESPACE"

/* ------------------- FLOW CONSTANTS --------------------------------------- */

#define OCORAPI_MAX_CHANNELS        16
#define OCORAPI_MAX_PAYLOAD_SIZE    256
#define OCORAPI_QUEUE_SIZE          32
#define OCORAPI_MAX_VOTING_SESSIONS 64
#define OCORAPI_MAX_ACTORS          10
#define OCORAPI_MAX_ACTOR_REPLICAS  10

/* ------------------- VOTING CONSTANTS ------------------------------------- */

#define OCORAPI_VOTING_TIME_WINDOW_MS  100

/* ------------------- CONSENSUS CONSTANTS ---------------------------------- */

#define OCORAPI_CONSENSUS_PORT             5070
#define OCORAPI_CONSENSUS_SYNC_TIMEOUT_MS  5000
#define OCORAPI_DISCOVERY_RETRY_INTERVAL_S 2
#define OCORAPI_DISCOVERY_MAX_RETRIES      30

/* ------------------- CONSENSUS STATE -------------------------------------- */

typedef enum {
    CONSENSUS_STATE_FOLLOWER = 1,
    CONSENSUS_STATE_PRECANDIDATE,
    CONSENSUS_STATE_CANDIDATE,
    CONSENSUS_STATE_LEADER,
} consensus_state_t;

/* ------------------- FLOW TYPES ------------------------------------------- */

/**
 * Endpoint role when opening a Flow.
 */
typedef enum flow_endpoint {
    FLOW_ENDPOINT_REQUESTER,
    FLOW_ENDPOINT_RESPONDER,
    FLOW_ENDPOINT_PUBLISHER,
    FLOW_ENDPOINT_SUBSCRIBER,
    FLOW_ENDPOINT_COUNT
} flow_endpoint_t;

/**
 * Message delivery quality-of-service options.
 */
typedef enum flow_delivery_type {
    FLOW_DELIVERY_AT_MOST_ONCE  = 0, /**< Best-effort: received at most once */
    FLOW_DELIVERY_AT_LEAST_ONCE,     /**< Reliable: received at least once */
    FLOW_DELIVERY_TYPE_COUNT
} flow_delivery_type_t;

/**
 * Flow maximum message delivery time window (M out of N).
 */
typedef struct flow_moon {
    unsigned int M;
    unsigned int N;
} flow_moon_t;

/**
 * Flow communication pattern.
 */
typedef enum flow_comm_type {
    FLOW_TYPE_REQRESP, /**< Request-Response */
    FLOW_TYPE_PUBSUB   /**< Publisher-Subscriber */
} flow_comm_type_t;

/**
 * Flow manifest entry — describes a single flow channel.
 */
typedef struct flow_config {
    const char*              name;
    const uint64_t           identifier;
    const flow_comm_type_t   comm_type;
    const flow_delivery_type_t delivery;
    const bool               voting_enabled;
    const flow_moon_t        moon;
    const uint64_t           maximum_delivery_time_ms;
    const bool               inform_requester_on_timeout;
    const uint64_t           requester;
    const uint64_t           responder;
    const uint64_t*          publishers;
    const size_t             publisher_count;
    const uint64_t*          subscribers;
    const size_t             subscriber_count;
    const void*              topic;
} flow_config_t;

/**
 * Data-agnostic wire-format message (header + user payload).
 */
typedef struct raw_message {
    uint32_t        fd;
    size_t          len;
    struct timespec arrival_time;
    uint8_t         payload[OCORAPI_MAX_PAYLOAD_SIZE];
} raw_message_t;

/* ------------------- OPAQUE INTERNAL TYPES -------------------------------- */

typedef struct adapter_ctx       adapter_ctx_t;
typedef struct runtime_ctx       runtime_ctx_t;
typedef struct topic_voting_state topic_voting_state_t;

/* ------------------- ACTOR TYPES ------------------------------------------ */

/**
 * Actor manifest entry.
 */
typedef struct actor_config {
    const char*   name;
    const char*   discovery_service;
    const uint64_t identifier;
    const uint64_t integrity;
    const uint64_t replicas;
    const uint64_t heartbeat_periodicity_ms;
    const void*   variables;
    const size_t  variables_size;
} actor_config_t;

/**
 * OCORA runtime context.
 */
typedef struct ocora_ctx {
    bool               is_initialized;
    uint32_t           actor_id;
    uint32_t           replica_id;
    char*              actor_name;
    char*              actor_addr;
    char*              actor_ns;
    const actor_config_t* actor_config;
} ocora_ctx_t;

/**
 * Ops table for application configuration generated from the application manifest.
 */
typedef struct {
    bool                (*ocora_is_actor_valid)(uint32_t id);
    const actor_config_t* (*ocora_get_actor_config)(uint32_t id);
} ocora_ops_t;

/* ------------------- FLOW OPS --------------------------------------------- */

#if OCORAPI_FLOW_ENABLED

typedef struct flow_ctx flow_ctx_t;

/**
 * Ops table (virtual table) for Flow.
 */
typedef struct {
    bool                 (*flow_is_valid)(uint32_t id);
    const flow_config_t* (*flow_get_config)(uint32_t id);
} flow_ops_t;

#endif /* OCORAPI_FLOW_ENABLED */

/* ------------------- CONSENSUS TYPES -------------------------------------- */

#if OCORAPI_CONSENSUS_ENABLED

/** Result returned by consensus_sync() on success. */
typedef struct {
    long int idx;  /**< Log index at which the entry was committed */
    long int term; /**< Raft term in which it was committed */
} consensus_sync_result_t;

/** Point-in-time snapshot of the local Raft node state. */
typedef struct {
    int      state;
    long int current_term;
    long int commit_idx;
    long int last_applied_idx;
    int      node_id;
    int      leader_id;
    int      node_count;
} consensus_status_t;

/**
 * Callback table supplied by the application to the consensus subsystem.
 */
typedef struct {
    /**
     * Called each time a log entry is committed and applied to the local FSM.
     *
     * @param data         Pointer to the committed payload.
     * @param len          Byte length of the payload.
     * @param sync_result  Filled with committed index/term.
     */
    void (*consensus_applylog)(const char *data,
                               size_t      len,
                               consensus_sync_result_t *sync_result);

    /**
     * Optional. Called whenever this node's Raft state changes.
     * May be NULL.
     */
    void (*consensus_on_state_change)(int new_state);

    /**
     * Optional. Called when a new leader is elected.
     * @param leader_id  Node ID of the new leader, or CONSENSUS_NODE_ID_NONE.
     * May be NULL.
     */
    void (*consensus_on_leader_change)(int leader_id);
} consensus_ops_t;

#define CONSENSUS_NODE_ID_NONE (-1)

#endif /* OCORAPI_CONSENSUS_ENABLED */

#endif /* _OCORA_PI_API_TYPES_H_ */
