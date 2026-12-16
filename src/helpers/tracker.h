#ifndef OCORA_PI_HELPER_TRACKER_H
#define OCORA_PI_HELPER_TRACKER_H

/*****************************************************************************
 * @file
 *   tracker.h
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
 *   OCORA PI Helper module's tracker declaration
 *
 ******************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include "ocorapi_types.h"


typedef struct tracker {
    size_t count;
    size_t list[OCORAPI_MAX_CHANNELS];
} tracker_t;

/**
 * Initialize a buffer for tracker
 */
bool tracker_init(tracker_t *b);

/**
 * Adds a value to the end of the buffer.
 * Returns true if successful, false if the buffer is full.
 */
bool tracker_add(tracker_t *b, size_t value);

/**
 * Deletes a value from a specific index and shifts remaining elements.
 * Returns true if successful, false if the index is invalid.
 */
bool tracker_delete_at(tracker_t *b, size_t index);

/**
 * Deletes the very last value added to the buffer (Pop behavior).
 * Returns true if successful, false if empty.
 */
bool tracker_delete_last(tracker_t *b);

/**
 * Checks whether the given value is in the list.
 * Returns true if successful, false if empty.
 */
bool tracker_is_valid_value(tracker_t *b, size_t value);

#endif // OCORA_PI_HELPER_TRACKER_H