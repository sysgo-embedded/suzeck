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

#define OCORAPI_MANIFEST_APPLICATION "flow_no_voting"
#define OCORAPI_MANIFEST_VERSION     "1.0"

#define OCORAPI_FLOW_DEFINED

typedef enum actor_identifier {
    ACTOR_PUBLISHERS = 0,
    ACTOR_SUBSCRIBER = 1,
    ACTOR_IDENTIFIER_COUNT = 2
} actor_identifier_t;

typedef enum flow_identifier {
    FLOW_CHANNEL_3TO1 = 0,
    FLOW_IDENTIFIER_COUNT = 1
} flow_identifier_t;

typedef struct publishers_variables {
    int32_t count_entrance;
} publishers_variables_t;

typedef struct subscriber_variables {
    int32_t count_exit;
} subscriber_variables_t;

extern publishers_variables_t g_publishers_variables;
extern subscriber_variables_t g_subscriber_variables;

extern const actor_config_t g_actors[];
extern const size_t g_actors_count;

extern const flow_config_t  g_flows[];
extern const size_t g_flows_count;

#endif // APP_MANIFEST_H_
