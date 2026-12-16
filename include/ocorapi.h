#ifndef _OCORA_PI_API_OCORAPI_H_
#define _OCORA_PI_API_OCORAPI_H_

/*****************************************************************************
 * @file
 *   ocorapi.h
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
 *   Public interfaces for the OCORA PI API.
 *   Include this single header to access all OCORA functionality:
 *   runtime initialisation, flow communication, and distributed consensus.
 *
 * Typical usage:
 * @code
 *   #include "ocorapi.h"
 *
 *   ocora_init(MY_ACTOR_ID);
 *   int fd = flow_open(MY_FLOW_ID, FLOW_ENDPOINT_PUBLISHER);
 *   flow_send(fd, &msg, sizeof(msg));
 *   flow_close(fd);
 *   flow_shutdown();
 *   ocora_shutdown();
 * @endcode
 *
 ******************************************************************************/

/* ---------------------------- FILE INCLUSION ----------------------------- */

#include "ocorapi_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * OCORA RUNTIME
 * ========================================================================= */

/**
 * @brief Return the OCORA PI version number.
 *
 * @return Pointer to the library version string.
 */
const char *ocora_get_version(void);

/**
 * @brief Return the ops table registered by the application manifest.
 *
 * The ops table is a struct of function pointers (ocora_ops_t) that the
 * code-generated application manifest populates at link time. It provides
 * callbacks for actor identity validation and actor configuration lookup.
 *
 * This function must be available before ocora_init() is called; the
 * generated manifest file provides the implementation.
 *
 * @return Pointer to the application's ops table. Never NULL when a valid
 *         manifest is linked.
 */
const ocora_ops_t *ocora_get_ops(void);

/**
 * @brief Return a pointer to the OCORA runtime context singleton.
 *
 * The context is a process-global singleton populated by ocora_init().
 * The returned pointer is valid for the lifetime of the process.
 *
 * @return Pointer to the internal ocora_ctx_t. Never NULL.
 */
ocora_ctx_t *ocora_get_ctx(void);

/**
 * @brief Initialise the OCORA PI runtime.
 *
 * Performs the full startup sequence for the middleware:
 *  1. Validates actor against the application manifest ops table.
 *  2. Reads identity from Kubernetes Downward-API environment variables:
 *       OCORAPI_ACTOR_NAME      – pod name (used to derive the replica ordinal)
 *       OCORAPI_ACTOR_IP        – pod IP address
 *       OCORAPI_K8S_NAMESPACE   – Kubernetes namespace
 *  3. Derives replica_id from the numeric ordinal suffix of the pod name.
 *     Falls back to a random value if the suffix is absent or not parseable.
 *  4. If OCORAPI_CONSENSUS_ENABLED and the actor has more than one replica,
 *     starts the Raft consensus engine and connects to peer replicas using
 *     Kubernetes StatefulSet FQDNs.
 *  5. If OCORAPI_FLOW_ENABLED, initialises the flow subsystem (pool,
 *     runtime receive/transmit threads, voting, DDS adapter).
 *
 * @param[in] actor  Actor identifier as defined in the application manifest.
 *
 * @return OCORA_RETCODE_OK             Initialisation succeeded.
 * @return OCORA_RETCODE_ACTOR_NOT_FOUND actor is not in the manifest.
 * @return OCORA_RETCODE_NOT_ENABLED    A required environment variable is
 * unset.
 * @return OCORA_RETCODE_ERROR          An internal subsystem failed to start.
 */
ocora_return_t ocora_init(const uint32_t actor);

/**
 * @brief Tear down the OCORA PI runtime.
 *
 * Releases resources acquired by ocora_init():
 *
 */
void ocora_shutdown(void);

/**
 * @brief Return the actor ID stored in the given OCORA context.
 *
 * @param[in] ctx  Pointer to the OCORA context, typically from ocora_get_ctx().
 * @return The actor identifier.
 */
uint32_t ocora_get_actor(ocora_ctx_t *ctx);

/**
 * @brief Return the replica ID stored in the given OCORA context.
 *
 * @param[in] ctx  Pointer to the OCORA context, typically from ocora_get_ctx().
 * @return The replica identifier of the actor.
 */
uint32_t ocora_get_replica(ocora_ctx_t *ctx);

/* =========================================================================
 * FLOW
 * ========================================================================= */

#if OCORAPI_FLOW_ENABLED

/**
 * @brief Return true if flow support is compiled into this build.
 *
 * This is a compile-time constant: it returns true when the library was
 * built with OCORAPI_FLOW_ENABLED=1 and false otherwise.
 *
 * Use this to guard flow operations in code that may be compiled with or
 * without flow support.
 *
 * @return true  Flow is compiled in.
 * @return false Flow is disabled at build time.
 */
bool flow_is_defined(void);

/**
 * @brief Return the flow ops table registered by the application manifest.
 *
 * The flow ops table (flow_ops_t) is a struct of function pointers that
 * the code-generated manifest provides at link time. It supplies callbacks
 * for flow-ID validation and flow configuration lookup.
 *
 * flow_get_ops() is used internally by flow_open() to resolve flow
 * configurations; application code rarely needs to call it directly.
 *
 * @return Pointer to the application's flow ops table. Never NULL when a
 *         valid manifest is linked.
 */
const flow_ops_t *flow_get_ops(void);

/**
 * @brief Return a pointer to the flow runtime context singleton.
 *
 * The flow context is a process-global singleton that holds the channel
 * table, pool allocator, and optional runtime and adapter contexts.
 * It is populated by flow_init() and remains valid until flow_shutdown().
 *
 * @return Pointer to the internal flow_ctx_t. Never NULL.
 */
const flow_ctx_t *flow_get_ctx(void);

/**
 * @brief Initialise the flow subsystem.
 *
 * When called via ocora_init(), this is invoked automatically. Call it
 * directly only when managing the flow subsystem lifecycle independently.
 *
 * @return OCORA_RETCODE_OK    Flow subsystem ready.
 * @return OCORA_RETCODE_ERROR An internal component failed to initialise.
 */
ocora_return_t flow_init(void);

/**
 * @brief Open a flow endpoint and return a file descriptor.
 *
 * Looks up the flow configuration from the manifest,
 * verifies that the calling actor is authorised for the requested endpoint
 * role, then allocates a descriptor slot from the channel pool and
 * registers it with the underlying adapter and runtime.
 *
 * @param[in] flow      Flow identifier as defined in the application manifest.
 * @param[in] endpoint  Desired role for this endpoint:
 *                    FLOW_ENDPOINT_PUBLISHER   – publish messages (pub/sub)
 *                    FLOW_ENDPOINT_SUBSCRIBER  – receive messages (pub/sub)
 *                    FLOW_ENDPOINT_REQUESTER   – send requests (req/resp)
 *                    FLOW_ENDPOINT_RESPONDER   – handle requests (req/resp)
 *
 * @return Non-negative file descriptor on success; pass this fd to
 *         flow_send(), flow_receive(), and flow_close().
 * @return OCORA_RETCODE_NOT_INITIALIZED  flow_init() has not been called.
 * @return OCORA_RETCODE_FLOW_NOT_FOUND   flow is not in the manifest.
 * @return OCORA_RETCODE_UNKNOWN_ENDPOINT endpoint value is out of range.
 * @return OCORA_RETCODE_NOT_ENABLED      Endpoint type does not match the
 *                                        flow's configured comm_type.
 * @return OCORA_RETCODE_NO_PERMISSION    This actor is not listed as an
 *                                        authorised participant for endpoint.
 * @return OCORA_RETCODE_ERROR            Internal allocation or adapter
 * failure.
 */
const int flow_open(const int flow, const flow_endpoint_t endpoint);

/**
 * @brief Send a message on an open flow endpoint.
 *
 * Copies data into an internal buffer, injects the OCORA wire-format
 * header (FlowMessageHeader) at the start of the buffer, and hands the
 * buffer to the runtime for transmission. The header is populated
 * automatically with:
 *   - flow_id       : flow identifier from the channel descriptor
 *   - actor_id      : local actor ID from the OCORA context
 *   - replica_id    : local replica ID from the OCORA context
 *   - seq           : monotonically increasing per-process sequence number
 *   - epoch         : epoch counter derived from sequence overflow
 *   - platform_ts_ns: CLOCK_REALTIME timestamp in nanoseconds
 *   - total_size    : total size of the buffer (len)
 *
 * @param[in] fd    File descriptor returned by flow_open().
 * @param[in] data  Pointer to the payload buffer. The application places its
 *              data after the FlowMessageHeader at the start of this buffer.
 *              Must not be NULL.
 * @param[in] len   Total size of data in bytes. Must satisfy:
 *              sizeof(FlowMessageHeader) <= len <= OCORAPI_MAX_PAYLOAD_SIZE.
 *
 * @return OCORA_RETCODE_OK             Message sent successfully.
 * @return OCORA_RETCODE_BAD_PARAMETER  fd is out of range or not open,
 *                                      data is NULL, or len is too small.
 * @return OCORA_RETCODE_DATA_TOO_LARGE len exceeds OCORAPI_MAX_PAYLOAD_SIZE.
 * @return OCORA_RETCODE_NOT_INITIALIZED flow_init() has not been called.
 * @return OCORA_RETCODE_ERROR          Runtime send or memory allocation
 * failed.
 */
ocora_return_t flow_send(const int fd, const void *data, const size_t len);

/**
 * @brief Receive a message from an open flow endpoint.
 *
 * @param[in]  fd   File descriptor returned by flow_open().
 * @param[out] out  Caller-allocated receive buffer. Must be large enough to hold
 *             FlowMessageHeader plus the expected application payload.
 *             Use OCORAPI_MAX_PAYLOAD_SIZE to accommodate the largest message.
 *             Must not be NULL.
 * @param[in]  len  Size of out in bytes.
 *
 * @return OCORA_RETCODE_OK             Message received and copied into out.
 * @return OCORA_RETCODE_BAD_PARAMETER  fd is out of range or not open,
 *                                      out is NULL, or len is too small.
 * @return OCORA_RETCODE_NOT_INITIALIZED flow_init() has not been called.
 * @return OCORA_RETCODE_ERROR          Runtime receive failed.
 */
ocora_return_t flow_receive(const int fd, void *out, const size_t len);

/**
 * @brief Receive a message with a timeout (blocking until timeout or message is
 * received). If timeout_ms is 0, this function will behave as a non-blocking
 * call.
 *
 * @param[in]  fd          File descriptor returned by flow_open().
 * @param[out] out         Caller-allocated receive buffer.
 * @param[in]  len         Size of out in bytes.
 * @param[in]  timeout_ms  Timeout in milliseconds. Pass 0 for non-blocking.
 *
 * @return OCORA_RETCODE_OK       Message received and copied into out.
 * @return OCORA_RETCODE_TIMEOUT  No message arrived within timeout_ms (or
 * queue empty when timeout_ms=0).
 */
ocora_return_t flow_receive_timeout(const int fd, void *out, const size_t len,
                                    uint32_t timeout_ms);

/**
 * @brief Close a flow endpoint and release its descriptor.
 *
 * After a successful return fd must not be used in any further flow
 * operation.
 *
 * @param[in] fd  File descriptor returned by flow_open().
 *
 * @return OCORA_RETCODE_OK            Endpoint closed and descriptor freed.
 * @return OCORA_RETCODE_BAD_PARAMETER fd is not a valid open descriptor.
 * @return OCORA_RETCODE_ERROR         Flow close failed.
 */
ocora_return_t flow_close(const int fd);

/**
 * @brief Shut down the flow subsystem and release all resources.
 *
 * Stops the background runtime receive/transmit threads and shuts down
 * the DDS adapter. Any open file descriptors become invalid after this
 * call.
 *
 */
void flow_shutdown(void);

/**
 * @brief Return true if voting is enabled on the flow bound to fd.
 *
 * @param[in] fd  File descriptor returned by flow_open().
 *
 * @return true   Voting is enabled for this flow.
 * @return false  Voting is disabled, or fd is out of range.
 */
bool flow_voting_enabled(const int fd);

/**
 * @brief Return the manifest flow ID associated with fd.
 *
 * Retrieves the flow identifier (as defined in the application manifest)
 * that was used when flow_open() created the channel for fd.
 *
 * @param[in] fd  File descriptor returned by flow_open().
 *
 * @return Non-negative flow manifest identifier on success.
 * @return -1 if fd has not been found.
 */
int flow_get_flow_id(const int fd);

#endif /* OCORAPI_FLOW_ENABLED */

/* =========================================================================
 * CONSENSUS
 * ========================================================================= */

#if OCORAPI_CONSENSUS_ENABLED

/**
 * @brief Return the consensus ops table registered by the application.
 *
 * The ops table (consensus_ops_t) contains the callbacks that the
 * application supplies to be notified of Raft events:
 *   - consensus_applylog        : called when a log entry is committed and
 *                                 applied to the local finite-state machine.
 *   - consensus_on_state_change : called on Raft state transitions
 *                                 (follower → candidate → leader, etc.).
 * Optional.
 *   - consensus_on_leader_change: called when a new leader is elected.
 * Optional.
 *
 * The application must provide an implementation application source before
 * calling ocora_init().
 *
 * @return Pointer to the application's consensus ops table. Never NULL when
 *         a valid implementation is linked.
 */
const consensus_ops_t *consensus_get_ops(void);

/**
 * @brief Append a log entry and return immediately.
 *
 * Appends data to the local Raft log and sends AppendEntries RPCs to
 * all follower replicas, but does NOT wait for a commit quorum. The
 * application is notified asynchronously when the entry is committed via
 * the consensus_applylog callback in the ops table.
 *
 * This function must be called on the current Raft leader. If this node
 * is a follower, OCORA_RETCODE_NOT_LEADER is returned immediately without
 * modifying the log.
 *
 * @param[in] data  Pointer to the payload to replicate. The contents are copied
 *              internally; the caller may free data after this returns.
 * @param[in] len   Length of data in bytes.
 *
 * @return OCORA_RETCODE_OK         Entry queued for replication.
 * @return OCORA_RETCODE_NOT_LEADER This node is not the current Raft leader.
 * @return OCORA_RETCODE_ERROR      Internal Raft allocation or I/O failure.
 */
ocora_return_t consensus_append(char *data, size_t len);

/**
 * @brief Append a log entry and block until it is committed by the cluster.
 *
 * Calls consensus_sync() and then waits on a condition variable that is
 * signalled inside the consensus_applylog callback once the entry has been
 * applied by a majority of replicas. The wait is bounded by timeout_ms.
 *
 * This function must be called on the current Raft leader.
 *
 * @param[in]  data        Payload to replicate. Copied internally.
 * @param[in]  len         Payload length in bytes.
 * @param[in]  timeout_ms  Maximum time to wait in milliseconds.
 *                         Pass 0 to use the library default (~5 s).
 * @param[out] result      On success, filled with the Raft log index and
 *                         term at which the entry was committed.
 *                         Pass NULL if this information is not needed.
 *
 * @return OCORA_RETCODE_OK         Entry committed by a quorum of replicas.
 * @return OCORA_RETCODE_NOT_LEADER This node is not the current Raft leader.
 * @return OCORA_RETCODE_TIMEOUT    Quorum not reached within timeout_ms.
 * @return OCORA_RETCODE_ERROR      Raft signalled shutdown or allocation
 * failed.
 */
ocora_return_t consensus_sync(const void *data, size_t len, uint32_t timeout_ms,
                              consensus_sync_result_t *result);

/**
 * @brief Return the node ID of the current Raft leader.
 *
 * Non-blocking. Reads the cached leader ID from the local Raft state.
 * The value may be stale immediately after an election or network partition.
 *
 * @return Non-negative node ID of the current leader if known.
 * @return CONSENSUS_NODE_ID_NONE (-1) if no leader has been elected or the
 *         previous leader's term has expired without a successor.
 */
int consensus_get_leader_id(void);

/**
 * @brief Fill status with a point-in-time snapshot of the Raft state.
 *
 * Populates all fields of status from the local Raft node's in-memory
 * state. The snapshot is taken under the Raft lock so all fields are
 * mutually consistent.
 *
 * Fields in consensus_status_t:
 *   state            – current node role (CONSENSUS_STATE_* values)
 *   current_term     – Raft term number
 *   commit_idx       – highest log index known to be committed
 *   last_applied_idx – highest log index applied to the local FSM
 *   node_id          – this node's Raft node ID
 *   leader_id        – Raft node ID of the current leader
 *   node_count       – total number of nodes in the cluster
 *
 * @param[out] status  Caller-allocated structure to be filled.
 *
 * @return OCORA_RETCODE_OK            status has been populated.
 * @return OCORA_RETCODE_BAD_PARAMETER status is NULL.
 */
ocora_return_t consensus_get_status(consensus_status_t *status);

/**
 * @brief Return true if this node is currently the Raft leader.
 *
 * Non-blocking convenience wrapper. Use this before calling
 * consensus_append() or consensus_sync() to avoid an unnecessary
 * OCORA_RETCODE_NOT_LEADER error.
 *
 * @return true   This node currently holds the leader role.
 * @return false  This node is a follower, candidate, or pre-candidate.
 */
bool consensus_is_leader(void);

/**
 * @brief Return true if this node is synced with the cluster.
 *
 * Non-blocking. A node is considered synced when:
 *  - Follower: at least one committed log entry has been applied locally.
 *  - Leader:   the node has won its first election (no entry required).
 *
 * Use consensus_wait_synced() to block until this condition is met before
 * processing application-level requests.
 *
 * @return true   Node is synced; local FSM reflects committed cluster state.
 * @return false  Node has not yet applied a committed entry or won election.
 */
bool consensus_is_synced(void);

/**
 * @brief Block until this node is synced with the cluster.
 *
 * Waits on a condition variable that is signalled once the node becomes
 * synced (see consensus_is_synced()). Intended as a startup barrier to
 * ensure the local FSM is up-to-date before the application begins
 * serving requests.
 *
 * @param timeout_ms  Maximum time to wait in milliseconds.
 *                    Pass 0 to wait indefinitely.
 *
 * @return OCORA_RETCODE_OK      The node is now synced with the cluster.
 * @return OCORA_RETCODE_TIMEOUT The node did not sync within timeout_ms.
 */
ocora_return_t consensus_wait_synced(uint32_t timeout_ms);

#endif /* OCORAPI_CONSENSUS_ENABLED */

#ifdef __cplusplus
}
#endif

#endif /* _OCORA_PI_API_OCORAPI_H_ */
