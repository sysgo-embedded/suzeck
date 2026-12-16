#ifndef OCORA_PI_CYCLONEDDS_H
#define OCORA_PI_CYCLONEDDS_H

/*****************************************************************************
 * @file
 *   cyclonedds_private.h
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
 *   OCORA PI Adapter module's CycloneDDS declaration
 *
 ******************************************************************************/

#if OCORAPI_ADAPTER_ENABLED

#include <stdint.h>
#include "ocorapi_types.h"

ocora_return_t ocora_returncode(int x) {
    if((x>=OCORA_RETCODE_OK_WITH_WARNING) && (x<=OCORA_RETCODE_OK))
        return (ocora_return_t)x;
    else if (x>OCORA_RETCODE_OK)
        return (ocora_return_t)OCORA_RETCODE_OK;
    else
        return (ocora_return_t)OCORA_RETCODE_CONVERSION_ERROR;
}

#define OCORA_RETCODE(x)  ocora_returncode(x)

#endif // OCORAPI_ADAPTER_ENABLED
#endif // OCORA_PI_CYCLONEDDS_H