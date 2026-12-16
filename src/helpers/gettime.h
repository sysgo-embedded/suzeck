#ifndef OCORA_PI_GETTIME_H
#define OCORA_PI_GETTIME_H

/*****************************************************************************
 * @file
 *   gettime.h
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
 *   OCORA PI Helper module's gettime declaration
 *
 ******************************************************************************/

#include <stdint.h>
#include <time.h>

long get_time_ms();
uint64_t get_time_ns(void);

#endif // OCORA_PI_GETTIME_H