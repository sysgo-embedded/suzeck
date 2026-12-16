/*****************************************************************************
 * @file
 *   pool.c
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
 *   OCORA PI Helper module's pool implementation
 *
 ******************************************************************************/

#include "pool.h"

bool pool_init(pool_t* pool) {
    if (pool != NULL) {
        pool->top = 0;
        for (int i = 0; i < OCORAPI_MAX_CHANNELS; i++) {
            pool->free_stack[i] = i;
            pool->is_busy[i] = false;
        }
        return true;
    }
    return false;
}

int pool_allocate(pool_t* pool) {
    if (pool->top >= OCORAPI_MAX_CHANNELS) 
        return OCORA_RETCODE_BUFFER_FULL; 

    int allocated_index = pool->free_stack[pool->top];
    pool->top++;
    pool->is_busy[allocated_index] = true;
    return allocated_index;
}

bool pool_free(pool_t* pool, int index) {
    if (index < 0 || index >= OCORAPI_MAX_CHANNELS) {
        OCORA_LOG_ERROR("Index %d out of bounds!", index);
        return false;
    }

    if (!pool->is_busy[index]) {
        OCORA_LOG_ERROR("Index %d in the pool is already free.", index);
        return false;
    }

    pool->is_busy[index] = false;
    pool->top--;
    pool->free_stack[pool->top] = index;
    return true;
}