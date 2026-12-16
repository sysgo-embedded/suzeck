/*****************************************************************************
 * @file
 *   log.c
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
 *   OCORA PI logging implementation
 *
 ******************************************************************************/

/* ------------------------- FILE INCLUSION -------------------------------- */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <time.h>
#include <assert.h>
#include <ocorapi_types.h>

/* ------------------------- FUNCTION DEFINITIONS -------------------------- */

/**
 * Extract filename from full path 
 */
static const char* short_file_path(const char* fullpath) {
    const char* last_slash = strrchr(fullpath, '/');
    return last_slash ? last_slash + 1 : fullpath;
}

void log_message(LogLevel level, const char* file, int line, const char* fmt, ...) {
    const char* level_str[] = {"INFO", "WARN", "ERROR", "DEBUG OCORA", "DEBUG FLOW", "DEBUG RUNTIME", "DEBUG ADAPTER", "DEBUG VOTING", "DEBUG CONSENSUS", "DEBUG STATE"};
    time_t now = time(NULL);
    struct tm* t = localtime(&now);
    char time_buf[20];
    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", t);

    const char* short_path = short_file_path(file);

    fprintf(stderr, "[%s] [%s:%d] [%s] ", time_buf, short_path, line, level_str[level]);

    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);

    fprintf(stderr, "\n");
}

