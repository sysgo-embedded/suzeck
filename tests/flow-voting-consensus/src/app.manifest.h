// Generated from OCORA application manifest. Do not edit manually.
#ifndef APP_MANIFEST_H_
#define APP_MANIFEST_H_

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "ocorapi.h"
#include "ocorapi_types.h"

#include "channel_sensor.h"

#define OCORAPI_MANIFEST_APPLICATION "flow-voting-consensus"
#define OCORAPI_MANIFEST_VERSION     "1.0"

#define OCORAPI_FLOW_DEFINED

typedef enum actor_identifier {
    ACTOR_SENDERS = 0,
    ACTOR_RECEIVER = 1,
    ACTOR_IDENTIFIER_COUNT = 2
} actor_identifier_t;

typedef enum flow_identifier {
    FLOW_CHANNEL_SENSOR = 0,
    FLOW_IDENTIFIER_COUNT = 1
} flow_identifier_t;

typedef struct senders_variables {
    int32_t count_entrance;
} senders_variables_t;

typedef struct receiver_variables {
    int32_t count_exit;
} receiver_variables_t;

extern senders_variables_t g_senders_variables;
extern receiver_variables_t g_receiver_variables;

extern const actor_config_t g_actors[];
extern const size_t g_actors_count;

extern const flow_config_t  g_flows[];
extern const size_t g_flows_count;

#endif // APP_MANIFEST_H_
