#ifndef OCORA_PI_HELPER_POOL_H
#define OCORA_PI_HELPER_POOL_H

/*****************************************************************************
 * @file
 *   pool.h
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
 *   OCORA PI Helper module's pool declaration 
 *
 ******************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include "ocorapi_types.h"

/**
 * Pool allocator that tracks indices of pool that is free for usage
 */
typedef struct pool {
    int top; 
    int free_stack[OCORAPI_MAX_CHANNELS];            
    bool is_busy[OCORAPI_MAX_CHANNELS];
} pool_t;


bool pool_init(pool_t* pool);
int pool_allocate(pool_t* pool);
bool pool_free(pool_t* pool, int index);

#endif // OCORA_PI_HELPER_POOL_H