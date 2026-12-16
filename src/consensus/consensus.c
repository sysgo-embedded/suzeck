/*****************************************************************************
 * @file
 *   consensus.c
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
 *   OCORA PI Consensus module implementation
 *
 ******************************************************************************/

#if OCORAPI_CONSENSUS_ENABLED

#define _POSIX_C_SOURCE 199309L
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <endian.h>
#include <pthread.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <time.h>
#include <stddef.h>
#include <signal.h>
#include <stdatomic.h>
#include <sys/uio.h>
#include "raft.h"
#include "ocorapi.h"
#include "ocorapi_types.h"
#include "consensus_private.h"

/* Configuration */
/* "RAFT" */
#define PROTO_MAGIC     0x52414654  
/* "RA" in Hex */
#define PROTO_MAGIC_VAL 0x5241      
/* 256KB */
#define MAX_BUF_SIZE    262144      
/* Frequency of raft_periodic TODO: integrate it with hearbeat_periodicity in manifest */
#define OCORAPI_HEARTBEAT_PERIOD_MS  50          
#define MAX_EVENTS      64

/* Network Message Types */
typedef enum {
    MSG_REQUESTVOTE = 1,
    MSG_REQUESTVOTE_RESP,
    MSG_APPENDENTRIES,
    MSG_APPENDENTRIES_RESP,
} msg_type_t;

typedef struct {
    /* Payload length */
    uint32_t len;   
    /* msg_type_t */
    uint16_t type;  
    /* 0x5241 */
    uint16_t magic; 
} msg_header_t;

/* Serialization engine (metadata based) */
typedef enum { T_END = 0, T_INT = 1, T_U64 = 2 } f_type;
typedef struct { f_type type; size_t offset; } f_desc;

static const f_desc DESC_RV_REQ[] = {
    { T_INT, offsetof(raft_requestvote_req_t, prevote) },
    { T_U64, offsetof(raft_requestvote_req_t, term) },
    { T_INT, offsetof(raft_requestvote_req_t, candidate_id) },
    { T_U64, offsetof(raft_requestvote_req_t, last_log_idx) },
    { T_U64, offsetof(raft_requestvote_req_t, last_log_term) },
    { 0, 0 }
};

static const f_desc DESC_RV_RESP[] = {
    { T_INT, offsetof(raft_requestvote_resp_t, prevote) },
    { T_U64, offsetof(raft_requestvote_resp_t, request_term) },
    { T_U64, offsetof(raft_requestvote_resp_t, term) },
    { T_INT, offsetof(raft_requestvote_resp_t, vote_granted) },
    { 0, 0 }
};

static const f_desc DESC_AE_REQ[] = {
    { T_INT, offsetof(raft_appendentries_req_t, leader_id) },
    { T_U64, offsetof(raft_appendentries_req_t, msg_id) },
    { T_U64, offsetof(raft_appendentries_req_t, term) },
    { T_U64, offsetof(raft_appendentries_req_t, prev_log_idx) },
    { T_U64, offsetof(raft_appendentries_req_t, prev_log_term) },
    { T_U64, offsetof(raft_appendentries_req_t, leader_commit) },
    { T_U64, offsetof(raft_appendentries_req_t, n_entries) },
    { 0, 0 }
};

static const f_desc DESC_AE_RESP[] = {
    { T_U64, offsetof(raft_appendentries_resp_t, msg_id)      },
    { T_U64, offsetof(raft_appendentries_resp_t, term)        },
    { T_INT, offsetof(raft_appendentries_resp_t, success)     },
    { T_U64, offsetof(raft_appendentries_resp_t, current_idx) },
    { 0, 0 }
};

/* Peer State & Global Context */
typedef enum { 
    STATE_DISCONNECTED, 
    STATE_CONNECTING, 
    STATE_CONNECTED 
} conn_state_t;

typedef struct {
    int fd;
    conn_state_t state;
    raft_node_t* node;
    struct sockaddr_in addr;
    /* stable pod FQDN — re-resolved on each reconnect */
    char hostname[256];     
    time_t last_reconnect;
    char rbuf[MAX_BUF_SIZE]; 
    size_t rlen;
    char wbuf[MAX_BUF_SIZE]; 
    size_t wlen;
} consensus_peer_t;

typedef struct {
    volatile bool       is_running;
    bool                is_synced;
    raft_server_t      *raft;
    ocora_ctx_t  *ocora_ctx;
    const consensus_ops_t *consensus_ops;
    pthread_mutex_t     lock;
    pthread_cond_t      commit_cond;
    int                 epoll_fd;
    int                 listen_fd;
    consensus_peer_t  **peers;
    size_t              peer_count;
    pthread_t           net_thread;
    pthread_t           ticker_thread;
    /* monotonic baseline captured at init */
    raft_time_t         start_us;  
} consensus_ctx_t;

consensus_ctx_t g_consensus_ctx;

/* -------------------- Serialization Logic ------------------------------- */

/**
 * Serialize a buffer for sending it over network
 */
static size_t serialize_buffer(const f_desc* d, const void* src, char* buf) 
{
    char* p = buf;
    for (int i = 0; d[i].type != T_END; i++) {
        void* field = (char*)src + d[i].offset;
        if (d[i].type == T_U64) {
            uint64_t v = htobe64(*(uint64_t*)field);
            memcpy(p, &v, 8);
            p += 8;
        } else {
            uint32_t v = htobe32(*(uint32_t*)field);
            memcpy(p, &v, 4);
            p += 4;
        }
    }
    return p - buf;
}

/**
 * Deserialize the received data
 */
static size_t deserialize_buffer(const f_desc* d, void* dst, const char* buf) 
{
    const char* p = buf;
    for (int i = 0; d[i].type != T_END; i++) {
        void* field = (char*)dst + d[i].offset;
        if (d[i].type == T_U64) {
            uint64_t v; 
            memcpy(&v, p, 8); 
            *(uint64_t*)field = be64toh(v); 
            p += 8;
        } else {
            uint32_t v; 
            memcpy(&v, p, 4); 
            *(uint32_t*)field = be32toh(v); 
            p += 4;
        }
    }
    return p - buf;
}

/**
 * Pack AE entries
 * It is required for Redis RAFT implementation
 */
static size_t pack_ae_entries(raft_appendentries_req_t* ae, char* buf) 
{
    size_t off = serialize_buffer(DESC_AE_REQ, ae, buf);
    for (int i = 0; i < ae->n_entries; i++) {
        raft_entry_t* ety = ae->entries[i];
        uint64_t term = htobe64(ety->term); 
        memcpy(buf + off, &term, 8); 
        off += 8;
        uint64_t id   = htobe64(ety->id);   
        memcpy(buf + off, &id, 8);   
        off += 8;
        uint32_t type = htobe32(ety->type); 
        memcpy(buf + off, &type, 4); 
        off += 4;
        uint32_t dlen = htobe32(ety->data_len); 
        memcpy(buf + off, &dlen, 4); 
        off += 4;
        if (ety->data_len > 0) {
            memcpy(buf + off, ety->data, ety->data_len);
            off += ety->data_len;
        }
    }
    return off;
}

/**
 * Set non blocking socket mode
 */
static ocora_return_t set_nonblock(int fd) 
{
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        OCORA_LOG_ERROR("fcntl(F_GETFL) failed with error: %d", errno);
        return OCORA_RETCODE_ERROR;
    }
    if(fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1){
        OCORA_LOG_ERROR("fcntl(F_SETFL) failed with error: %d", errno);
        return OCORA_RETCODE_ERROR;
    }
    return OCORA_RETCODE_OK;
}

/**
 * Send a message to RAFT peer
 */
static void send_to_peer(consensus_peer_t* p, uint16_t type, void* msg, size_t sz)
{
    if (p->state != STATE_CONNECTED) return;
    msg_header_t h = { .len = htonl(sz), .type = htons(type), .magic = htons(PROTO_MAGIC_VAL) };
    struct iovec iov[2] = {{ &h, sizeof(h) }, { msg, sz }};
    if (writev(p->fd, iov, 2) < 0)
        OCORA_LOG_ERROR("send_to_peer: writev failed for node %d: %s",
                        raft_node_get_id(p->node), strerror(errno));
}

/* -------------------------- Raft Callbacks --------------------------- */

int cb_send_requestvote(raft_server_t* raft, void* ud, raft_node_t* node, raft_requestvote_req_t* msg) 
{
    char buf[MAX_BUF_SIZE / 2];
    size_t sz = serialize_buffer(DESC_RV_REQ, msg, buf);
    send_to_peer(raft_node_get_udata(node), MSG_REQUESTVOTE, buf, sz);
    return 0;
}

int cb_send_appendentries(raft_server_t* raft, void* ud, raft_node_t* node, raft_appendentries_req_t* msg) 
{
    char buf[MAX_BUF_SIZE / 2];
    size_t sz = pack_ae_entries(msg, buf);
    send_to_peer(raft_node_get_udata(node), MSG_APPENDENTRIES, buf, sz);
    return 0;
}

int cb_applylog(raft_server_t *raft, void *ud, raft_entry_t *ety, raft_index_t id)
{
    /* Called from raft_periodic (ticker) or raft_recv_appendentries (network),
     * both of which already hold g_consensus_ctx.lock. Do NOT lock again —
     * re-locking a non-recursive mutex from the same thread is undefined behaviour
     * and corrupts the heap. pthread_cond_broadcast must be called with the lock
     * held, which is satisfied by the caller. */
    consensus_sync_result_t sync_result;
    sync_result.idx = ety->id;
    sync_result.term = ety->term;

    g_consensus_ctx.consensus_ops->consensus_applylog(
        (const char *)ety->data,
        ety->data_len,
        &sync_result);

    g_consensus_ctx.is_synced = true;
    pthread_cond_broadcast(&g_consensus_ctx.commit_cond);
    OCORA_LOG_DEBUG_CONSENSUS("Log synchronized with leader (idx=%ld)", id);
    return 0;
}

/**
 * Callback for timestamp when messages arrive
 */
static raft_time_t cb_timestamp(raft_server_t *raft, void *ud)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        OCORA_LOG_ERROR("Getting current failed in cb_timestamp: %s", strerror(errno));
        /* return epoch=0, Raft sees time frozen */
        return g_consensus_ctx.start_us; 
    }
    raft_time_t now = (raft_time_t)(ts.tv_sec * 1000000LL + ts.tv_nsec / 1000LL);
    return now - g_consensus_ctx.start_us;
}

/**
 * Callback for RAFT state change
 */
static void cb_state_event(raft_server_t *raft, void *ud, raft_state_e state)
{
    if (state == RAFT_STATE_LEADER && !g_consensus_ctx.is_synced) {
        g_consensus_ctx.is_synced = true;
        pthread_cond_broadcast(&g_consensus_ctx.commit_cond);
    }

    const consensus_ops_t *ops = g_consensus_ctx.consensus_ops;
    if (ops->consensus_on_state_change)
        ops->consensus_on_state_change((int)state);

    if (ops->consensus_on_leader_change) {
        int leader = raft_get_leader_id(raft);
        ops->consensus_on_leader_change(leader);
    }
}

/* -------------------------- Helper Functions --------------------------- */

/**
 * Process messages when epoll receive event occures
 */
static void consensus_process_msg(consensus_peer_t *p)
{
    while (p->rlen >= sizeof(msg_header_t)) {
        msg_header_t *h = (msg_header_t *)p->rbuf;
        if (ntohs(h->magic) != PROTO_MAGIC_VAL) { p->rlen = 0; return; }

        uint32_t body_len = ntohl(h->len);
        if (p->rlen < sizeof(msg_header_t) + body_len) return;

        char    *body = p->rbuf + sizeof(msg_header_t);
        uint16_t type = ntohs(h->type);

        pthread_mutex_lock(&g_consensus_ctx.lock);
        switch (type) {
        case MSG_REQUESTVOTE: {
            OCORA_LOG_DEBUG_CONSENSUS("MSG_REQUESTVOTE received");
            raft_requestvote_req_t  req;
            raft_requestvote_resp_t resp;
            deserialize_buffer(DESC_RV_REQ, &req, body);
            raft_recv_requestvote(g_consensus_ctx.raft, p->node, &req, &resp);
            char out[256];
            size_t sz = serialize_buffer(DESC_RV_RESP, &resp, out);
            send_to_peer(p, MSG_REQUESTVOTE_RESP, out, sz);
            break;
        }
        case MSG_REQUESTVOTE_RESP: {
            OCORA_LOG_DEBUG_CONSENSUS("MSG_REQUESTVOTE_RESP received");
            raft_requestvote_resp_t resp;
            deserialize_buffer(DESC_RV_RESP, &resp, body);
            raft_recv_requestvote_response(g_consensus_ctx.raft, p->node, &resp);
            break;
        }
        case MSG_APPENDENTRIES: {
            OCORA_LOG_DEBUG_CONSENSUS("MSG_APPENDENTRIES received");
            raft_appendentries_req_t ae = {0};
            size_t hdr_sz = deserialize_buffer(DESC_AE_REQ, &ae, body);

            /* Decode the variable-length entries array */
            if (ae.n_entries > 0) {
                ae.entries = calloc(ae.n_entries, sizeof(raft_entry_req_t *));
                const char *p_entry = body + hdr_sz;
                for (int i = 0; i < ae.n_entries; i++) {
                    uint64_t term, id;
                    uint32_t etype, dlen;
                    memcpy(&term,  p_entry, 8); p_entry += 8;
                    memcpy(&id,    p_entry, 8); p_entry += 8;
                    memcpy(&etype, p_entry, 4); p_entry += 4;
                    memcpy(&dlen,  p_entry, 4); p_entry += 4;
                    dlen = be32toh(dlen);

                    raft_entry_req_t *ety = raft_entry_new(dlen);
                    ety->term     = be64toh(term);
                    ety->id       = (raft_entry_id_t)be64toh(id);
                    ety->type     = (int)be32toh(etype);
                    ety->data_len = dlen;
                    if (dlen > 0) { memcpy(ety->data, p_entry, dlen); p_entry += dlen; }
                    ae.entries[i] = ety;
                }
            }

            raft_appendentries_resp_t resp;
            raft_recv_appendentries(g_consensus_ctx.raft, p->node, &ae, &resp);

            /* Release borrowed entry references */
            if (ae.entries) {
                raft_entry_release_list(ae.entries, ae.n_entries);
                ae.entries = NULL;
            }

            char out[64];
            size_t sz = serialize_buffer(DESC_AE_RESP, &resp, out);
            send_to_peer(p, MSG_APPENDENTRIES_RESP, out, sz);
            break;
        }
        case MSG_APPENDENTRIES_RESP: {
            OCORA_LOG_DEBUG_CONSENSUS("MSG_APPENDENTRIES_RESP received");
            raft_appendentries_resp_t resp;
            deserialize_buffer(DESC_AE_RESP, &resp, body);
            raft_recv_appendentries_response(g_consensus_ctx.raft, p->node, &resp);
            break;
        }
        default:
            OCORA_LOG_WARN("Unknown consensus message type %u — discarding", type);
            break;
        }
        pthread_mutex_unlock(&g_consensus_ctx.lock);

        size_t total = sizeof(msg_header_t) + body_len;
        memmove(p->rbuf, p->rbuf + total, p->rlen - total);
        p->rlen -= total;
    }
}

/**
 * Close socket connection when epoll fails or any error happens
 */
static void consensus_close_socket(consensus_peer_t* p) 
{
    if (p->fd > 0) {
        epoll_ctl(g_consensus_ctx.epoll_fd, EPOLL_CTL_DEL, p->fd, NULL);
        close(p->fd);
        p->fd = -1;
        p->state = STATE_DISCONNECTED;
        p->rlen = 0;
        p->wlen = 0;
        OCORA_LOG_DEBUG_CONSENSUS("Closed connection for Node %d", raft_node_get_id(p->node));
    }
}

/**
 * Add a new peer into RAFT and create a connection with it
 */
static consensus_peer_t* consensus_add_peer(const char* hostname, int port, raft_node_id_t id, ocora_return_t *error_code)
{
    consensus_peer_t* p = calloc(1, sizeof(consensus_peer_t));
    if (!p) {
        OCORA_LOG_ERROR("consensus_add_peer: calloc failed");
        return NULL;
    }

    strncpy(p->hostname, hostname, sizeof(p->hostname) - 1);
    p->addr.sin_family = AF_INET;
    p->addr.sin_port   = htons(port);
    p->fd              = -1;

    /* Register the Raft node regardless of whether the peer is reachable yet */
    p->node = raft_add_node(g_consensus_ctx.raft, p, id, 0);
    raft_node_set_voting(p->node, 1);

    /* Try initial DNS resolution; if it fails the reconnect loop will retry */
    struct addrinfo hints = {0}, *res;
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(hostname, NULL, &hints, &res) != 0) {
        OCORA_LOG_INFO("consensus_add_peer: %s not resolvable yet, will retry", hostname);
        p->state = STATE_DISCONNECTED;
        return p;
    }
    p->addr.sin_addr = ((struct sockaddr_in*)res->ai_addr)->sin_addr;
    freeaddrinfo(res);

    p->fd = socket(AF_INET, SOCK_STREAM, 0);
    if (p->fd < 0) {
        OCORA_LOG_ERROR("consensus_add_peer: socket() failed: %s", strerror(errno));
        p->state = STATE_DISCONNECTED;
        return p;
    }
    if(set_nonblock(p->fd) != OCORA_RETCODE_OK)
        *error_code = OCORA_RETCODE_ERROR;
    connect(p->fd, (struct sockaddr*)&p->addr, sizeof(p->addr));
    p->state = STATE_CONNECTING;
    struct epoll_event ev = { .events = EPOLLIN | EPOLLOUT, .data.ptr = p };
    if (epoll_ctl(g_consensus_ctx.epoll_fd, EPOLL_CTL_ADD, p->fd, &ev) != 0) {
        OCORA_LOG_ERROR("consensus_add_peer: epoll_ctl() failed: %s", strerror(errno));
        consensus_close_socket(p);
    }
    return p;
}

/**
 * Handle connection when epoll connection event occurs
 */
static void consensus_handle_connection(int listen_fd, ocora_return_t *error_code) 
{
    struct sockaddr_in addr;
    socklen_t len = sizeof(addr);
    int new_fd = accept(listen_fd, (struct sockaddr*)&addr, &len);
    if (new_fd < 0) return;
    if(set_nonblock(new_fd) != OCORA_RETCODE_OK)
        *error_code = OCORA_RETCODE_ERROR;
    consensus_peer_t* p = NULL;
    for (int i = 0; i < g_consensus_ctx.peer_count; i++) {
        if (g_consensus_ctx.peers[i]->addr.sin_addr.s_addr == addr.sin_addr.s_addr) {
            p = g_consensus_ctx.peers[i];
            break;
        }
    }
    /* Stored IP not matched — pod may have restarted with a new IP.
     * Re-resolve each peer's stable FQDN to find the current IP. */
    if (!p) {
        for (int i = 0; i < g_consensus_ctx.peer_count && !p; i++) {
            struct addrinfo hints = {0}, *res;
            hints.ai_family   = AF_INET;
            hints.ai_socktype = SOCK_STREAM;
            if (getaddrinfo(g_consensus_ctx.peers[i]->hostname, NULL, &hints, &res) == 0) {
                struct in_addr resolved = ((struct sockaddr_in*)res->ai_addr)->sin_addr;
                freeaddrinfo(res);
                if (resolved.s_addr == addr.sin_addr.s_addr) {
                    g_consensus_ctx.peers[i]->addr.sin_addr = resolved;
                    p = g_consensus_ctx.peers[i];
                    OCORA_LOG_INFO("Peer %s reconnected from new IP %s",
                                   p->hostname, inet_ntoa(addr.sin_addr));
                }
            }
        }
    }
    if (!p) {
        OCORA_LOG_ERROR("Unknown IP %s tried to connect. Closing.", inet_ntoa(addr.sin_addr));
        close(new_fd);
        return;
    }
    int self_id = raft_get_nodeid(g_consensus_ctx.raft);
    int peer_id = raft_node_get_id(p->node);
    if (p->state == STATE_CONNECTING || p->state == STATE_CONNECTED) {
        /* Deduplication: Lower ID rejects incoming, Higher ID accepts incoming */
        if (self_id < peer_id) {
            OCORA_LOG_DEBUG_CONSENSUS("Own ID (%d) < Peer ID (%d): Rejecting incoming to prefer outbound.\n", self_id, peer_id);
            close(new_fd);
            return;
        } else {
            OCORA_LOG_DEBUG_CONSENSUS("Own ID (%d) > Peer ID (%d): Accepting incoming and closing outbound.\n", self_id, peer_id);
            consensus_close_socket(p);
            p->fd = new_fd;
            p->state = STATE_CONNECTED;
        }
    } else {
        /* Peer was STATE_DISCONNECTED */
        p->fd = new_fd;
        p->state = STATE_CONNECTED;
    }
    
    struct epoll_event ev = { .events = EPOLLIN | EPOLLOUT, .data.ptr = p };
    if (epoll_ctl(g_consensus_ctx.epoll_fd, EPOLL_CTL_ADD, new_fd, &ev) < 0) {
        OCORA_LOG_ERROR("epoll_ctl adding fd failed");
        consensus_close_socket(p);
    } else {
        OCORA_LOG_DEBUG_CONSENSUS("Node %d successfully connected on FD %d", peer_id, new_fd);
    }
}

/**
 * Handle receive or send events of epoll
 */
static void consensus_handle_event(struct epoll_event evs, consensus_peer_t* p)
{
    if (evs.events & (EPOLLERR | EPOLLHUP)) {
        OCORA_LOG_DEBUG_CONSENSUS("Node %d hangup/error (events=0x%x)",
                                  raft_node_get_id(p->node), evs.events);
        consensus_close_socket(p);
        return;
    }
    if (evs.events & EPOLLOUT && p->state == STATE_CONNECTING)  {
        int error = 0;
        socklen_t len = sizeof(error);
        
        if (getsockopt(p->fd, SOL_SOCKET, SO_ERROR, &error, &len) < 0 || error != 0) {
            OCORA_LOG_DEBUG_CONSENSUS("Connection to Node %d failed: %s", raft_node_get_id(p->node), strerror(error));
            consensus_close_socket(p); 
        } 
        else {
            OCORA_LOG_DEBUG_CONSENSUS("Connection to Node %d established!", raft_node_get_id(p->node));
            p->state = STATE_CONNECTED;
            /* TODO: Send an immediate heartbeat to confirm identity */
        }
    }
    if (evs.events & EPOLLIN) {
        ssize_t r = read(p->fd, p->rbuf + p->rlen, MAX_BUF_SIZE - p->rlen);
        if (r > 0) {
            p->rlen += r;
            consensus_process_msg(p);
        } else if (r == 0) {
            OCORA_LOG_DEBUG_CONSENSUS("Node %d closed connection (EOF)", raft_node_get_id(p->node));
            consensus_close_socket(p);
        } else if (errno != EAGAIN && errno != EWOULDBLOCK) {
            OCORA_LOG_DEBUG_CONSENSUS("Node %d read error: %s", raft_node_get_id(p->node), strerror(errno));
            consensus_close_socket(p);
        }
    }
}

/**
 * Setup socket listener for RAFT peer connections
 */
static ocora_return_t consensus_setup_listener(int port) 
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(port),
        .sin_addr.s_addr = INADDR_ANY
    };
    if (bind(fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        OCORA_LOG_ERROR("consensus_setup_listener: bind failed: %s", strerror(errno));
        close(fd);
        return OCORA_RETCODE_ERROR;
    }
    if (listen(fd, 10) < 0) {
        OCORA_LOG_ERROR("consensus_setup_listener: listen failed: %s", strerror(errno));
        close(fd);
        return OCORA_RETCODE_ERROR;
    }

    if(set_nonblock(fd) != OCORA_RETCODE_OK) {
        OCORA_LOG_ERROR("set_nonblock failed");
        return OCORA_RETCODE_ERROR;
        }
    g_consensus_ctx.listen_fd = fd;
    struct epoll_event ev = { .events = EPOLLIN, .data.fd = fd };
    if(epoll_ctl(g_consensus_ctx.epoll_fd, EPOLL_CTL_ADD, fd, &ev) < 0) {
        OCORA_LOG_ERROR("consensus_setup_listener: epoll_ctl() failed: %s", strerror(errno));
        close(fd);
        return OCORA_RETCODE_ERROR;
    }
    
    OCORA_LOG_DEBUG_CONSENSUS("Consensus listening on port %d (FD: %d)", port, fd);
    return OCORA_RETCODE_OK;
}

/**
 * Submit new entry into RAFT
 */
static ocora_return_t consensus_submit_entry(const void *data,
                                            size_t len,
                                            raft_entry_resp_t *resp_out)
{
    OCORA_LOG_DEBUG_CONSENSUS("Entered consensus_submit_entry()");
    raft_entry_req_t *req = raft_entry_new(len);
    if (!req) return OCORA_RETCODE_ERROR;

    req->type = RAFT_LOGTYPE_NORMAL;
    memcpy(req->data, data, len);

    int raft_rc = raft_recv_entry(g_consensus_ctx.raft, req, resp_out);
    raft_entry_release(req);

    if (raft_rc == RAFT_ERR_SHUTDOWN) {
        atomic_store(&g_consensus_ctx.is_running, false);
        return OCORA_RETCODE_ERROR;
    }
    OCORA_LOG_DEBUG_CONSENSUS("Left consensus_submit_entry()");
    return (raft_rc == 0) ? OCORA_RETCODE_OK : OCORA_RETCODE_ERROR;
}

/**
 * Re-connect RAFT peers when disconnected 
 */
static void consensus_reconnect_peers(ocora_return_t *error_code)
{
    time_t now = time(NULL);
    for (size_t i = 0; i < g_consensus_ctx.peer_count; i++) {
        consensus_peer_t *p = g_consensus_ctx.peers[i];
        if (p->state != STATE_DISCONNECTED) continue;
        if (now - p->last_reconnect < 2) continue;
        p->last_reconnect = now;

        /* Re-resolve the stable pod FQDN — pod may have restarted with a new IP */
        struct addrinfo hints = {0}, *res;
        hints.ai_family   = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        if (getaddrinfo(p->hostname, NULL, &hints, &res) != 0) {
            OCORA_LOG_DEBUG_CONSENSUS("DNS resolution failed for %s, will retry", p->hostname);
            continue;
        }
        struct in_addr new_ip = ((struct sockaddr_in*)res->ai_addr)->sin_addr;
        freeaddrinfo(res);
        if (new_ip.s_addr != p->addr.sin_addr.s_addr) {
            OCORA_LOG_INFO("Peer %s IP changed to %s, updating", p->hostname, inet_ntoa(new_ip));
            p->addr.sin_addr = new_ip;
        }

        p->fd = socket(AF_INET, SOCK_STREAM, 0);
        if (p->fd < 0) continue;
        if(set_nonblock(p->fd) != OCORA_RETCODE_OK)
            *error_code = OCORA_RETCODE_ERROR;
        connect(p->fd, (struct sockaddr*)&p->addr, sizeof(p->addr));
        p->state = STATE_CONNECTING;
        struct epoll_event ev = { .events = EPOLLIN | EPOLLOUT, .data.ptr = p };
        if (epoll_ctl(g_consensus_ctx.epoll_fd, EPOLL_CTL_ADD, p->fd, &ev) < 0) {
            close(p->fd);
            p->fd = -1;
            p->state = STATE_DISCONNECTED;
        } else {
            OCORA_LOG_DEBUG_CONSENSUS("Reconnecting to Node %d (%s)", raft_node_get_id(p->node), p->hostname);
        }
    }
}

/* ------------------------- FUNCTION DECLARATIONS -------------------------- */

void* consensus_network_worker(void* arg)
{
    OCORA_LOG_DEBUG_CONSENSUS("Network thread is up and running!");
    struct epoll_event evs[MAX_EVENTS];
    ocora_return_t error_code;
    while(g_consensus_ctx.is_running) {
        int n = epoll_wait(g_consensus_ctx.epoll_fd, evs, MAX_EVENTS, OCORAPI_HEARTBEAT_PERIOD_MS);
        for (int i = 0; i < n; i++) {
            if (evs[i].data.fd == g_consensus_ctx.listen_fd) {
                consensus_handle_connection(g_consensus_ctx.listen_fd, &error_code);
                if(error_code != OCORA_RETCODE_OK) {
                    OCORA_LOG_ERROR("Handling consensus connnection failed!");
                }
            } else {
                consensus_peer_t* p = (consensus_peer_t*)evs[i].data.ptr;
                consensus_handle_event(evs[i], p);
            }
        }
        consensus_reconnect_peers(&error_code);
        if(error_code != OCORA_RETCODE_OK) {
            OCORA_LOG_ERROR("Reconnecting consensus peers failed!");
        }
    }
    return NULL;
}

void* consensus_ticker_worker(void* arg)
{
    OCORA_LOG_DEBUG_CONSENSUS("Ticker thread is up and running!");
    while (g_consensus_ctx.is_running) {
        struct timespec req = {0, OCORAPI_HEARTBEAT_PERIOD_MS * 1000000};
        nanosleep(&req, NULL);

        pthread_mutex_lock(&g_consensus_ctx.lock);
        int rc = raft_periodic(g_consensus_ctx.raft);
        if (rc == RAFT_ERR_SHUTDOWN) {
            atomic_store(&g_consensus_ctx.is_running, false);
        }
        pthread_mutex_unlock(&g_consensus_ctx.lock);
    }
    return NULL;
}

/* fqdns[0..total-1] are StatefulSet pod FQDNs for ALL replicas in ordinal order
 * (e.g. pod-0.svc.ns..., pod-1.svc.ns...).  self_id is the caller's ordinal.
 * Node IDs are the ordinal indices — stable across pod restarts regardless of IP. */
ocora_return_t consensus_init(char* fqdns[], size_t total, uint32_t self_id, int port)
{
    OCORA_LOG_DEBUG_CONSENSUS("consensus_init: total=%zu self_id=%u port=%d", total, self_id, port);

    g_consensus_ctx.ocora_ctx   = ocora_get_ctx();
    g_consensus_ctx.consensus_ops = consensus_get_ops();

    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        OCORA_LOG_ERROR("Getting a current time failed");
        return OCORA_RETCODE_ERROR;
    }
    g_consensus_ctx.start_us = (raft_time_t)(ts.tv_sec * 1000000LL + ts.tv_nsec / 1000LL);
    g_consensus_ctx.raft     = raft_new();
    g_consensus_ctx.epoll_fd = epoll_create1(0);
    pthread_mutex_init(&g_consensus_ctx.lock, NULL);

    pthread_condattr_t cond_attr;
    pthread_condattr_init(&cond_attr);
    pthread_condattr_setclock(&cond_attr, CLOCK_MONOTONIC);
    pthread_cond_init(&g_consensus_ctx.commit_cond, &cond_attr);
    pthread_condattr_destroy(&cond_attr);

    raft_cbs_t cbs = {
        .send_requestvote   = cb_send_requestvote,
        .send_appendentries = cb_send_appendentries,
        .applylog           = cb_applylog,
        .notify_state_event = cb_state_event,
        .timestamp          = cb_timestamp,
    };
    raft_set_callbacks(g_consensus_ctx.raft, &cbs, &g_consensus_ctx);
    ocora_return_t error_code;
    if (consensus_setup_listener(port) != OCORA_RETCODE_OK) {
        OCORA_LOG_ERROR("Setting up a consensus listener failed");
        return OCORA_RETCODE_ERROR;
    }

    /* total - 1 peers (all replicas minus self) */
    g_consensus_ctx.peers = calloc(total - 1, sizeof(consensus_peer_t*));
    if (!g_consensus_ctx.peers) {
        OCORA_LOG_ERROR("Memory allocation for consensus peers failed");
        return OCORA_RETCODE_ERROR;
    }

    /* Self node ID = ordinal from pod name — stable across restarts and IP changes.
     * Election timeout staggered by ordinal so elections don't all fire at once. */
    raft_node_t* self_node = raft_add_node(g_consensus_ctx.raft, NULL, (raft_node_id_t)self_id, 1);
    raft_node_set_voting(self_node, 1);
    int election_timeout = 1000 + (int)self_id * 150;
    if (raft_config(g_consensus_ctx.raft, 1, RAFT_CONFIG_ELECTION_TIMEOUT, election_timeout) != 0) {
        OCORA_LOG_ERROR("Setting election timeout failed");
        return OCORA_RETCODE_ERROR;
    }
    OCORA_LOG_DEBUG_CONSENSUS("Self: id=%u election_timeout=%dms fqdn=%s",
                               self_id, election_timeout, fqdns[self_id]);

    /* Add peers by ordinal index — no IP sort, no blocking DNS wait */
    for (size_t i = 0; i < total; i++) {
        if (i == self_id) continue;
        consensus_peer_t* p = consensus_add_peer(fqdns[i], port, (raft_node_id_t)i, &error_code);
        if(error_code != OCORA_RETCODE_OK) {
            OCORA_LOG_ERROR("Adding peer into consensus failed!");
            return OCORA_RETCODE_OK;
            }
        if (p) {
            g_consensus_ctx.peers[g_consensus_ctx.peer_count++] = p;
            OCORA_LOG_DEBUG_CONSENSUS("Added peer id=%zu fqdn=%s", i, fqdns[i]);
        }
    }

    atomic_store(&g_consensus_ctx.is_running, true);
    pthread_create(&g_consensus_ctx.net_thread,   NULL, consensus_network_worker, NULL);
    pthread_create(&g_consensus_ctx.ticker_thread, NULL, consensus_ticker_worker,  NULL);

    return OCORA_RETCODE_OK;
}

void consensus_shutdown() 
{
    atomic_store(&g_consensus_ctx.is_running, false);
    pthread_join(g_consensus_ctx.net_thread, NULL);
    pthread_join(g_consensus_ctx.ticker_thread, NULL);
    OCORA_LOG_DEBUG_CONSENSUS("Consensus shut down");
}

ocora_return_t consensus_append(char *data, size_t len)
{
    OCORA_LOG_DEBUG_CONSENSUS("Called consensus_append()");
    if (!raft_is_leader(g_consensus_ctx.raft))
        return OCORA_RETCODE_NOT_LEADER;

    pthread_mutex_lock(&g_consensus_ctx.lock);
    raft_entry_resp_t resp;
    ocora_return_t rc = consensus_submit_entry(data, len, &resp);
    if (rc == OCORA_RETCODE_OK)
        OCORA_LOG_DEBUG_CONSENSUS("Entry accepted idx=%ld term=%ld", resp.idx, resp.term);
    pthread_mutex_unlock(&g_consensus_ctx.lock);
    return rc;
}

ocora_return_t consensus_sync(const void *data, 
                                size_t len,
                                uint32_t timeout_ms,
                                consensus_sync_result_t *result)
{
    OCORA_LOG_DEBUG_CONSENSUS("Called consensus_sync()");
    if (!raft_is_leader(g_consensus_ctx.raft))
        return OCORA_RETCODE_NOT_LEADER;

    if (timeout_ms == 0)
        timeout_ms = OCORAPI_CONSENSUS_SYNC_TIMEOUT_MS;

    pthread_mutex_lock(&g_consensus_ctx.lock);

    raft_entry_resp_t resp;
    ocora_return_t rc = consensus_submit_entry(data, len, &resp);
    if (rc != OCORA_RETCODE_OK) {
        pthread_mutex_unlock(&g_consensus_ctx.lock);
        return rc;
    }

    /* Wait for commit */
    struct timespec deadline;
    if(clock_gettime(CLOCK_MONOTONIC, &deadline) != 0) {  
        OCORA_LOG_ERROR("Getting current time failed");
        return OCORA_RETCODE_ERROR;
    }
    deadline.tv_sec  += timeout_ms / 1000;
    deadline.tv_nsec += (timeout_ms % 1000) * 1000000LL;
    if (deadline.tv_nsec >= 1000000000LL) {
        deadline.tv_sec++;
        deadline.tv_nsec -= 1000000000LL;
    }

    rc = OCORA_RETCODE_TIMEOUT;
    while (g_consensus_ctx.is_running) {
        if (raft_msg_entry_response_committed(g_consensus_ctx.raft, &resp)) {
            if (result) { 
                result->idx = resp.idx; 
                result->term = resp.term; }
            rc = OCORA_RETCODE_OK;
            OCORA_LOG_DEBUG_CONSENSUS("Entry committed idx=%ld term=%ld", resp.idx, resp.term);
            break;
        }
        if (pthread_cond_timedwait(&g_consensus_ctx.commit_cond,
                                    &g_consensus_ctx.lock,
                                    &deadline) == ETIMEDOUT) {
            OCORA_LOG_DEBUG_CONSENSUS("Conditional wait timer is over");
            break;
        }
    }

    pthread_mutex_unlock(&g_consensus_ctx.lock);
    return rc;
}

bool consensus_is_leader() {
    OCORA_LOG_DEBUG_CONSENSUS("Called consensus_is_leader()");
    return (bool)raft_is_leader(g_consensus_ctx.raft);
}

int consensus_get_leader_id(void)
{
    OCORA_LOG_DEBUG_CONSENSUS("Called consensus_get_leader_id()");
    pthread_mutex_lock(&g_consensus_ctx.lock);
    int id = raft_get_leader_id(g_consensus_ctx.raft);
    pthread_mutex_unlock(&g_consensus_ctx.lock);
    return id;
}

ocora_return_t consensus_get_status(consensus_status_t *status)
{
    OCORA_LOG_DEBUG_CONSENSUS("Called consensus_get_status()");
    if (!status) return OCORA_RETCODE_BAD_PARAMETER;
    pthread_mutex_lock(&g_consensus_ctx.lock);
    status->state           = raft_get_state(g_consensus_ctx.raft);
    status->current_term    = raft_get_current_term(g_consensus_ctx.raft);
    status->commit_idx      = raft_get_commit_idx(g_consensus_ctx.raft);
    status->last_applied_idx = raft_get_last_applied_idx(g_consensus_ctx.raft);
    status->node_id         = raft_get_nodeid(g_consensus_ctx.raft);
    status->leader_id       = raft_get_leader_id(g_consensus_ctx.raft);
    status->node_count      = raft_get_num_nodes(g_consensus_ctx.raft);
    pthread_mutex_unlock(&g_consensus_ctx.lock);
    return OCORA_RETCODE_OK;
}

bool consensus_is_synced(void)
{
    OCORA_LOG_DEBUG_CONSENSUS("Called consensus_is_synced()");
    pthread_mutex_lock(&g_consensus_ctx.lock);
    bool synced = g_consensus_ctx.is_synced;
    pthread_mutex_unlock(&g_consensus_ctx.lock);
    return synced;
}

ocora_return_t consensus_wait_synced(uint32_t timeout_ms)
{
    OCORA_LOG_DEBUG_CONSENSUS("Called consensus_wait_synced()");
    pthread_mutex_lock(&g_consensus_ctx.lock);

    if (timeout_ms == 0) {
        while (!g_consensus_ctx.is_synced)
            pthread_cond_wait(&g_consensus_ctx.commit_cond, &g_consensus_ctx.lock);
        pthread_mutex_unlock(&g_consensus_ctx.lock);
        return OCORA_RETCODE_OK;
    }

    struct timespec deadline;
    clock_gettime(CLOCK_MONOTONIC, &deadline);
    deadline.tv_sec  += timeout_ms / 1000;
    deadline.tv_nsec += (timeout_ms % 1000) * 1000000LL;
    if (deadline.tv_nsec >= 1000000000LL) {
        deadline.tv_sec++;
        deadline.tv_nsec -= 1000000000LL;
    }

    int rc = 0;
    while (!g_consensus_ctx.is_synced && rc != ETIMEDOUT)
        rc = pthread_cond_timedwait(&g_consensus_ctx.commit_cond, &g_consensus_ctx.lock, &deadline);

    bool synced = g_consensus_ctx.is_synced;
    pthread_mutex_unlock(&g_consensus_ctx.lock);
    return synced ? OCORA_RETCODE_OK : OCORA_RETCODE_TIMEOUT;
}

#endif // OCORAPI_CONSENSUS_ENABLED