// Generated from OCORA application manifest. Do not edit manually.
#ifndef APP_MANIFEST_H_
#define APP_MANIFEST_H_

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "common.h"
#include "ocora.h"
#include "flow.h"
#include "consensus.h"

#include "channel_3to1.h"

#define OCORAPI_MANIFEST_APPLICATION "consensus-leader-election"
#define OCORAPI_MANIFEST_VERSION     "1.0"

#define OCORAPI_FLOW_DEFINED

typedef enum actor_identifier {
    ACTOR_PUBLISHER = 0,
    ACTOR_SUBSCRIBERS = 1,
    ACTOR_IDENTIFIER_COUNT = 2
} actor_identifier_t;

typedef enum flow_identifier {
    FLOW_CHANNEL_3TO1 = 0,
    FLOW_IDENTIFIER_COUNT = 1
} flow_identifier_t;

typedef struct publisher_variables {
    int32_t count_entrance;
} publisher_variables_t;

typedef struct subscribers_variables {
    int32_t count_exit;
} subscribers_variables_t;

extern publisher_variables_t g_publisher_variables;
extern subscribers_variables_t g_subscribers_variables;

extern const actor_config_t g_actors[];
extern const size_t g_actors_count;

extern const flow_config_t  g_flows[];
extern const size_t g_flows_count;

#endif // APP_MANIFEST_H_
