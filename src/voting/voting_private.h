#ifndef OCORA_PI_VOTING_H
#define OCORA_PI_VOTING_H

/*****************************************************************************
 * @file
 *   voting_private.h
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
 *   OCORA PI Voting module private intefaces
 *
 ******************************************************************************/

#if OCORAPI_VOTING_ENABLED

#include <stdint.h>
#include "ocorapi_types.h"

/* Status returned to the listener application */
typedef enum voting_state {
    /* Keep waiting (Window open, not enough messages yet) */
    VOTING_STATE_PENDING,  
    /* Voting finished successfully */
    VOTING_STATE_OK,       
    /* Voting finished with failure */
    VOTING_STATE_FAIL,     
    /* General error */
    VOTING_STATE_ERROR     
} voting_state_t;


/* Context to hold state between function calls */
typedef struct voting_ctx voting_ctx_t;

ocora_return_t voting_init();
ocora_return_t voting_shutdown();
ocora_return_t voting_open(size_t handle, size_t m, size_t n);
ocora_return_t voting_close(size_t handle);
void voting_check_timeout();
voting_state_t voting_process_incoming(size_t handle, raw_message_t* data, raw_message_t* out);

#endif // OCORAPI_VOTING_ENABLED
#endif // OCORA_PI_VOTING_H