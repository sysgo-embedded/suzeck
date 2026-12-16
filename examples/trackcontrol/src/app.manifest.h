// Generated from OCORA application manifest. Do not edit manually.
#ifndef APP_MANIFEST_H_
#define APP_MANIFEST_H_

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "ocorapi.h"
#include "ocorapi_types.h"

#include "axlecounter_entrance.h"
#include "axlecounter_exit.h"
#include "signal_entrance.h"

#define OCORAPI_MANIFEST_APPLICATION "SimpleTrackControl"
#define OCORAPI_MANIFEST_VERSION     "1.0"

#define OCORAPI_FLOW_DEFINED

typedef enum actor_identifier {
    ACTOR_AXLECOUNTERENTRANCE = 0,
    ACTOR_AXLECOUNTEREXIT = 1,
    ACTOR_SIGNALENTRANCE = 2,
    ACTOR_TRACKCONTROL = 3,
    ACTOR_IDENTIFIER_COUNT = 4
} actor_identifier_t;

typedef enum flow_identifier {
    FLOW_AXLECOUNTER_ENTRANCE = 0,
    FLOW_AXLECOUNTER_EXIT = 1,
    FLOW_SIGNAL_ENTRANCE = 2,
    FLOW_IDENTIFIER_COUNT = 3
} flow_identifier_t;

typedef struct AxleCounterEntrance_variables {
    int32_t count_entrance;
} AxleCounterEntrance_variables_t;

typedef struct AxleCounterExit_variables {
    int32_t count_exit;
} AxleCounterExit_variables_t;

typedef struct SignalEntrance_variables {
    bool state_entrance;
} SignalEntrance_variables_t;

typedef struct TrackControl_variables {
    int32_t counter;
} TrackControl_variables_t;

extern AxleCounterEntrance_variables_t g_axlecounterentrance_variables;
extern AxleCounterExit_variables_t g_axlecounterexit_variables;
extern SignalEntrance_variables_t g_signalentrance_variables;
extern TrackControl_variables_t g_trackcontrol_variables;

extern const actor_config_t g_actors[];
extern const size_t g_actors_count;

extern const flow_config_t  g_flows[];
extern const size_t g_flows_count;

#endif // APP_MANIFEST_H_
