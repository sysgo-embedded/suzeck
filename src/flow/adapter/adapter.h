#ifndef OCORA_PI_ADAPTER_H
#define OCORA_PI_ADAPTER_H

/*****************************************************************************
 * @file
 *   adapter.h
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
 *   OCORA PI Adapter module's private interface and variables declaration
 *
 ******************************************************************************/

#if OCORAPI_FLOW_ENABLED
#if OCORAPI_ADAPTER_ENABLED

#include <stdbool.h>
#include "dds/dds.h"
#include "ocorapi_types.h"
#include "tracker.h"

/* ----------------------- OBJECT DEFINITIONS ----------------------------- */

typedef enum waitset{
    GUARDCOND,
    READCOND
} waitset_t;

typedef struct adapter_ctx adapter_ctx_t;

/* ---------------------- FUNCTION DEFINITIONS ---------------------------- */

/**
 * Initialize the underlying DDS stack.
 * Create the DDS domain, participant, guardcondition and waitlist
 * that is used for flow runtime and are stored.
 */
ocora_return_t adapter_init(void);

/**
 * @brief   Enable the Shutdown Guard
 */
ocora_return_t adapter_shutdown(void);
ocora_return_t adapter_open(const void* descriptor, const char* name, const uint32_t endpoint_type, size_t handle);
ocora_return_t adapter_close(size_t handle);
ocora_return_t adapter_write(size_t handle, const raw_message_t* buf);
ocora_return_t adapter_read(size_t handle, raw_message_t* buf[OCORAPI_QUEUE_SIZE], size_t* count);
int32_t adapter_attach_waitset(size_t handle, const waitset_t type);
int32_t adapter_wait_waitset(dds_attach_t* triggers);
int32_t adapter_get_shutdown_guard(void);
int32_t adapter_get_participant(void);
int32_t adapter_get_waitset(void);
int32_t adapter_get_readcond(size_t handle);

#endif // OCORAPI_ADAPTER_ENABLED
#endif // OCORAPI_FLOW_ENABLED
#endif // OCORA_PI_ADAPTER_H