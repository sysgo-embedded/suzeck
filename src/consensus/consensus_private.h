#ifndef OCORA_PI_CONSENSUS_PRIVATE_H
#define OCORA_PI_CONSENSUS_PRIVATE_H

/*****************************************************************************
 * @file
 *   consensus_private.h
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
 *   OCORA PI Consensus module's private interface declaration
 *
 ******************************************************************************/

#if OCORAPI_CONSENSUS_ENABLED

ocora_return_t consensus_init(char* fqdns[], size_t total, uint32_t self_id, int port);
void consensus_shutdown();

#endif // OCORAPI_CONSENSUS_ENABLED
#endif // OCORA_PI_CONSENSUS_PRIVATE_H