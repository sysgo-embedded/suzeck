/*****************************************************************************
 * @file
 *   gettime.c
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
 *   OCORA PI Helper module's get time implementation
 *
 ******************************************************************************/

#include "gettime.h"

long get_time_ms(void) {
    struct timespec spec;
    clock_gettime(CLOCK_MONOTONIC, &spec);
    return (spec.tv_sec * 1000) + (spec.tv_nsec / 1.0e6);
}

uint64_t get_time_ns(void) {
    struct timespec spec;
    clock_gettime(CLOCK_MONOTONIC, &spec);
    return ((uint64_t)spec.tv_sec * 1000000000ULL) + spec.tv_nsec;
}