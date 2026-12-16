/*****************************************************************************
 * @file
 *   ocora.c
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
 *   OCORA PI core initialization and discovery service implementation
 *
 ******************************************************************************/

/* ------------------------- FILE INCLUSION -------------------------------- */

#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <time.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h> 
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <pthread.h>
#include <errno.h>

#include "ocorapi.h"
#include "version.h"
#include "consensus_private.h"

/* ------------------------- GLOBAL VARIABLES ------------------------------ */

static ocora_ctx_t g_ocora_ctx;

/* -------------------------- HELPER FUNCTIONS ----------------------------- */

/**
 * Construct a full FQDN for DNS lookup
 */
static char* ocora_build_fqdn(const char *svc, const char *ns) {
    const char *suffix = ".svc.cluster.local.";
    size_t len = strlen(svc) + 1 + strlen(ns) + strlen(suffix) + 1;
    char *fqdn = malloc(len);
    if (fqdn) {
        snprintf(fqdn, len, "%s.%s%s", svc, ns, suffix);
    }
    return fqdn;
}

/**
 * Free memories for stored IP addresses
 */
static void ocora_free_ip_list(char **list, int count) {
    if (!list) return;
    for (int i = 0; i < count; i++) {
        free(list[i]);
    }
    free(list);
}

/**
 * Discovery its replicas using DNS and pre-configured FQDN
 * and store IP address of them
 */
static char** ocora_replica_discovery(const char* fqdn, const char* local_ip, size_t* count) {
    struct addrinfo hints, *res, *p;
    char **ip_list = NULL;

    memset(&hints, 0, sizeof hints);
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    int status = getaddrinfo(fqdn, NULL, &hints, &res);
    if (status != 0) {
        OCORA_LOG_ERROR("DNS Lookup failed for %s: %s\n", fqdn, gai_strerror(status));
        *count = 0;
        return NULL;
    }
    size_t total = 0;
    for (p = res; p != NULL; p = p->ai_next) total++;
    if (total == 0) {
        freeaddrinfo(res);
        *count = 0;
        return NULL;
    }
    ip_list = malloc(total * sizeof(char *));
    if (!ip_list) {
        freeaddrinfo(res);
        *count = 0;
        return NULL;
    }

    size_t i = 0;
    char ipstr[INET_ADDRSTRLEN];
    for (p = res; p != NULL; p = p->ai_next) {
        void *addr;
        addr = &(((struct sockaddr_in *)p->ai_addr)->sin_addr);
        inet_ntop(p->ai_family, addr, ipstr, INET_ADDRSTRLEN);
        if (local_ip && strcmp(ipstr, local_ip) != 0) {
            ip_list[i] = malloc(INET_ADDRSTRLEN);
            if (!ip_list[i]) {
                OCORA_LOG_ERROR("malloc failed for ip_list entry %zu", i);
                freeaddrinfo(res);
                ocora_free_ip_list(ip_list, i);
                *count = 0;
                return NULL;
            }
            strncpy(ip_list[i], ipstr, INET_ADDRSTRLEN);
            OCORA_LOG_DEBUG_OCORA("Discovered peer: IP address = %s", ipstr);
            i++;
        }
    }
    freeaddrinfo(res);
    *count = i;
    return ip_list;
}

/**
 * Get environment variables
 * Assume that Kubernetes Downward API injects 
 * pod's own IP and name into an environment variables 
 */ 
static ocora_return_t ocora_get_env()    {
    ocora_return_t rc = OCORA_RETCODE_OK;
    char *env_name = getenv(OCORAPI_ACTOR_NAME);
    char *env_addr = getenv(OCORAPI_ACTOR_IP);
    char *env_ns = getenv(OCORAPI_ACTOR_NAMESPACE);

    if (!env_addr) {
        OCORA_LOG_ERROR("OCORAPI_ACTOR_IP environment variable not set");
        rc = OCORA_RETCODE_NOT_ENABLED;
    }
    if (!env_name) {
        OCORA_LOG_ERROR("OCORAPI_ACTOR_NAME environment variable not set");
        rc = OCORA_RETCODE_NOT_ENABLED;
    }
    if (!env_ns) {
        OCORA_LOG_ERROR("OCORAPI_ACTOR_NAMESPACE environment variable not set");
        rc = OCORA_RETCODE_NOT_ENABLED;
    }
    if(rc == OCORA_RETCODE_OK && g_ocora_ctx.is_initialized) {
        g_ocora_ctx.actor_name = strdup(env_name);
        g_ocora_ctx.actor_addr = strdup(env_addr);
        g_ocora_ctx.actor_ns = strdup(env_ns);

        /* Derive replica_id from the pod ordinal in the StatefulSet name
         * e.g. "ocorapi-actor-publishers-2" → replica_id = 2.
         * Falls back to rand() if the name has no trailing integer. */
        char *dash = strrchr(env_name, '-');
        if (dash && isdigit((unsigned char)*(dash + 1))) {
            char *end;
            long ordinal = strtol(dash + 1, &end, 10);
            if (*end == '\0' && ordinal >= 0) {
                g_ocora_ctx.replica_id = (uint32_t)ordinal;
                OCORA_LOG_DEBUG_OCORA("Derived replica_id = %u from pod name '%s'", g_ocora_ctx.replica_id, env_name);
            } else {
                g_ocora_ctx.replica_id = (uint32_t)rand();
                OCORA_LOG_WARN("Could not parse ordinal from pod name '%s', using random replica_id = %u", env_name, g_ocora_ctx.replica_id);
            }
        } else {
            g_ocora_ctx.replica_id = (uint32_t)rand();
            OCORA_LOG_WARN("No numeric ordinal suffix in pod name '%s', using random replica_id = %u", env_name, g_ocora_ctx.replica_id);
        }
    }
    return rc;
}

/* ------------------------ FUNCTION DECLARATIONS -------------------------- */

ocora_return_t ocora_init(const uint32_t actor)
{
    ocora_return_t rc = OCORA_RETCODE_OK;

    if(!g_ocora_ctx.is_initialized) {
        /* TODO: Should check if ops is valid */
        const ocora_ops_t* ops = ocora_get_ops();
        if(ops == NULL) {
            OCORA_LOG_ERROR("Ocora ops table is null");
            return OCORA_RETCODE_ERROR;
        }

        if(!ops->ocora_is_actor_valid(actor)) {
            OCORA_LOG_ERROR("Actor not found");
            return OCORA_RETCODE_ACTOR_NOT_FOUND;
        }
        srand(time(NULL));
        g_ocora_ctx.actor_id = actor;
        /* overwritten in ocora_get_env if pod name has ordinal */
        g_ocora_ctx.replica_id = (uint32_t)rand(); 
        g_ocora_ctx.actor_config = ops->ocora_get_actor_config(actor);
        g_ocora_ctx.is_initialized = true;
        rc = ocora_get_env();
        if(rc != OCORA_RETCODE_OK) {
            OCORA_LOG_ERROR("Getting Environment variables failed");
            return rc;
        }
#if OCORAPI_CONSENSUS_ENABLED
        if (g_ocora_ctx.actor_config->replicas > 1) {
            uint32_t replicas = g_ocora_ctx.actor_config->replicas;

            /* Derive the pod name base by stripping the trailing "-<ordinal>" suffix.
             * e.g. "ocorapi-actor-publishers-1" → "ocorapi-actor-publishers" */
            char base_name[256];
            strncpy(base_name, g_ocora_ctx.actor_name, sizeof(base_name) - 1);
            base_name[sizeof(base_name) - 1] = '\0';
            char *last_dash = strrchr(base_name, '-');
            if (!last_dash || !isdigit((unsigned char)*(last_dash + 1))) {
                OCORA_LOG_ERROR("Cannot derive ordinal from pod name '%s'", g_ocora_ctx.actor_name);
                return OCORA_RETCODE_ERROR;
            }
            *last_dash = '\0';

            /* Build stable StatefulSet pod FQDNs for ALL replicas in ordinal order.
             * Pattern: <base>-<i>.<headless-svc>.<ns>.svc.cluster.local
             * These names survive pod restarts; IPs do not. */
            char **all_fqdns = malloc(replicas * sizeof(char *));
            if (!all_fqdns) return OCORA_RETCODE_ERROR;
            for (uint32_t i = 0; i < replicas; i++) {
                all_fqdns[i] = malloc(512);
                if (!all_fqdns[i]) {
                    while (i--) free(all_fqdns[i]);
                    free(all_fqdns);
                    return OCORA_RETCODE_ERROR;
                }
                snprintf(all_fqdns[i], 512, "%s-%u.%s.%s.svc.cluster.local",
                         base_name, i,
                         g_ocora_ctx.actor_config->discovery_service,
                         g_ocora_ctx.actor_ns);
                OCORA_LOG_DEBUG_OCORA("Replica %u FQDN: %s", i, all_fqdns[i]);
            }

            consensus_init(all_fqdns, replicas, g_ocora_ctx.replica_id, OCORAPI_CONSENSUS_PORT);

            for (uint32_t i = 0; i < replicas; i++) free(all_fqdns[i]);
            free(all_fqdns);
        }
#endif
#if OCORAPI_FLOW_ENABLED
        flow_init();
#endif
    } else {
        OCORA_LOG_ERROR("OCORAPI already initialized");
    }
    return OCORA_RETCODE_OK;
}

void ocora_shutdown(void)
{
    if(g_ocora_ctx.is_initialized) {
        g_ocora_ctx.is_initialized = false;
        free(g_ocora_ctx.actor_addr);
        free(g_ocora_ctx.actor_name);
        free(g_ocora_ctx.actor_ns);
#if OCORAPI_FLOW_ENABLED
        flow_shutdown();
#endif
#if OCORAPI_CONSENSUS_ENABLED
        consensus_shutdown();
#endif
    } else {
        OCORA_LOG_ERROR("OCORAPI not initialized");
    }
}

ocora_ctx_t* ocora_get_ctx(void) {
    return &g_ocora_ctx;
}

uint32_t ocora_get_actor(ocora_ctx_t* ctx) {
    return ctx->actor_id;
}

uint32_t ocora_get_replica(ocora_ctx_t* ctx) {
    return ctx->replica_id;
}

const char* ocora_get_version(void) {
#ifdef OCORA_PI_VERSION_STRING
    return OCORA_PI_VERSION_STRING;
#else
    return "0.0.0-unknown";
#endif
}