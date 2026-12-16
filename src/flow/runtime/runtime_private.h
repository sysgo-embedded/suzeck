#ifndef OCORA_PI_RUNTIME_H
#define OCORA_PI_RUNTIME_H

/*****************************************************************************
 * @file
 *   runtime_private.h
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
 *   OCORA PI Runtime module private interface declaration
 *
 ******************************************************************************/

#if OCORAPI_FLOW_ENABLED
#if OCORAPI_RUNTIME_ENABLED

/* ------------------------- FILE INCLUSION -------------------------------- */

#include "FlowMessageHeader.h"
#include "adapter.h"
#include "ocorapi.h"
#include "ocorapi_types.h"
#include <pthread.h>

/* ----------------------- OBJECT DEFINITIONS ------------------------------ */

typedef struct runtime_ctx runtime_ctx_t;

/* ------------------------- FUNCTION DEFINITIONS -------------------------- */

runtime_ctx_t *runtime_init(flow_ctx_t *flow);
void runtime_shutdown();
void *runtime_tx_worker(void *arg);
void *runtime_rx_worker(void *arg);

ocora_return_t runtime_open(const int fd);
ocora_return_t runtime_send(const int fd, const void *data, const size_t len);
ocora_return_t runtime_receive(const int fd, void *out, const size_t len);
ocora_return_t runtime_receive_timeout(const int fd, void *out,
                                       const size_t len, uint32_t timeout_ms);
runtime_ctx_t *runtime_get_ctx();
ocora_return_t runtime_set_channel(const int fd, void *out, const size_t len);

#endif // OCORAPI_RUNTIME_ENABLED
#endif // OCORAPI_FLOW_ENABLED
#endif // OCORA_PI_RUNTIME_H