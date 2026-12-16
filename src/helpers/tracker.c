/*****************************************************************************
 * @file
 *   tracker.c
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
 *   OCORA PI Helper module's tracker implementation
 *
 ******************************************************************************/

#include <stdio.h>
#include <stdbool.h>
#include "tracker.h"

bool tracker_init(tracker_t *b) 
{
    if (b != NULL) {
        b->count = 0;
        return true;
    } else {
        return false;
    }
}

bool tracker_add(tracker_t *b, size_t value) {
    if (b->count >= OCORAPI_MAX_CHANNELS) {
        OCORA_LOG_ERROR("Buffer overflow. Cannot add %d", value);
        return false;
    }
    if(value >= OCORAPI_MAX_CHANNELS || value < 0) {
        OCORA_LOG_ERROR("Value is out of boundary. Cannot add %d.\n", value);
        return false;
    }
    
    b->list[b->count] = value;
    b->count++;
    return true;
}

bool tracker_delete_at(tracker_t *b, size_t index) 
{
    if (b->count == 0) {
        OCORA_LOG_ERROR("Buffer underflow. Nothing to delete.\n");
        return false;
    }
    
    if (index < 0 || index >= b->count) {
        OCORA_LOG_ERROR("Invalid index %d. Current count is %d.\n", index, b->count);
        return false;
    }
    
    /* Shift elements to the left to fill the gap */
    for (int i = index; i < b->count - 1; i++) {
        b->list[i] = b->list[i + 1];
    }
    
    b->count--;
    return true;
}

bool tracker_delete_last(tracker_t *b) 
{
    if (b->count == 0) {
        printf("Error: Buffer underflow. Cannot delete last element.\n");
        return false;
    }
    b->count--; 
    return true;
}

bool tracker_is_valid_value(tracker_t *b, size_t value) {
    /* Shift elements to the left to fill the gap */
    for (int i = 0; i < b->count; i++) {
        if(b->list[i] == value)
            return true;
    }
    return false;
}