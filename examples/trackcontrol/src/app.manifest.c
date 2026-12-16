
// Generated from OCORA application manifest.
// DO NOT EDIT MANUALLY!

#include "app.manifest.h"

AxleCounterEntrance_variables_t g_axlecounterentrance_variables;
AxleCounterExit_variables_t g_axlecounterexit_variables;
SignalEntrance_variables_t g_signalentrance_variables;
TrackControl_variables_t g_trackcontrol_variables;

const actor_config_t g_actors[] = {
    {
        .name = "AxleCounterEntrance",
        .identifier = ACTOR_AXLECOUNTERENTRANCE,
        .integrity = SAFETY_LEVEL_SIL_4,
        .replicas = 3,
        .heartbeat_periodicity_ms = 100,
        .variables = &g_axlecounterentrance_variables,
        .variables_size = sizeof(AxleCounterEntrance_variables_t),
        .discovery_service = "ocorapi-discovery-axlecounterentrance",
    },
    {
        .name = "AxleCounterExit",
        .identifier = ACTOR_AXLECOUNTEREXIT,
        .integrity = SAFETY_LEVEL_SIL_4,
        .replicas = 3,
        .heartbeat_periodicity_ms = 100,
        .variables = &g_axlecounterexit_variables,
        .variables_size = sizeof(AxleCounterExit_variables_t),
        .discovery_service = "ocorapi-discovery-axlecounterexit",
    },
    {
        .name = "SignalEntrance",
        .identifier = ACTOR_SIGNALENTRANCE,
        .integrity = SAFETY_LEVEL_SIL_4,
        .replicas = 3,
        .heartbeat_periodicity_ms = 100,
        .variables = &g_signalentrance_variables,
        .variables_size = sizeof(SignalEntrance_variables_t),
        .discovery_service = "ocorapi-discovery-signalentrance",
    },
    {
        .name = "TrackControl",
        .identifier = ACTOR_TRACKCONTROL,
        .integrity = SAFETY_LEVEL_SIL_4,
        .replicas = 3,
        .heartbeat_periodicity_ms = 100,
        .variables = &g_trackcontrol_variables,
        .variables_size = sizeof(TrackControl_variables_t),
        .discovery_service = "ocorapi-discovery-trackcontrol",
    },
};
const size_t g_actors_count = sizeof(g_actors) / sizeof(g_actors[0]);

const flow_config_t g_flows[] = {
    {
        .name = "AxleCounter_Entrance",
        .identifier = FLOW_AXLECOUNTER_ENTRANCE,
        .comm_type = FLOW_TYPE_PUBSUB,
        .delivery = FLOW_DELIVERY_AT_LEAST_ONCE,
        .voting_enabled = true,
        .moon = (flow_moon_t){ .M = 2, .N = 3 },
        .maximum_delivery_time_ms = 100,
        .inform_requester_on_timeout = false,
        .publishers = (uint64_t[]){ACTOR_AXLECOUNTERENTRANCE},
        .publisher_count = 1,
        .subscribers = (uint64_t[]){ACTOR_TRACKCONTROL},
        .subscriber_count = 1,
        .requester = 0,
        .responder = 0,
        .topic = &axlecounter_entrance_Message_desc
    },
    {
        .name = "AxleCounter_Exit",
        .identifier = FLOW_AXLECOUNTER_EXIT,
        .comm_type = FLOW_TYPE_PUBSUB,
        .delivery = FLOW_DELIVERY_AT_MOST_ONCE,
        .voting_enabled = true,
        .moon = (flow_moon_t){ .M = 2, .N = 3 },
        .maximum_delivery_time_ms = 100,
        .inform_requester_on_timeout = false,
        .publishers = (uint64_t[]){ACTOR_AXLECOUNTEREXIT},
        .publisher_count = 1,
        .subscribers = (uint64_t[]){ACTOR_TRACKCONTROL},
        .subscriber_count = 1,
        .requester = 0,
        .responder = 0,
        .topic = &axlecounter_exit_Message_desc
    },
    {
        .name = "Signal_Entrance",
        .identifier = FLOW_SIGNAL_ENTRANCE,
        .comm_type = FLOW_TYPE_PUBSUB,
        .delivery = FLOW_DELIVERY_AT_MOST_ONCE,
        .voting_enabled = true,
        .moon = (flow_moon_t){ .M = 2, .N = 3 },
        .maximum_delivery_time_ms = 100,
        .inform_requester_on_timeout = false,
        .publishers = (uint64_t[]){ACTOR_TRACKCONTROL},
        .publisher_count = 1,
        .subscribers = (uint64_t[]){ACTOR_SIGNALENTRANCE},
        .subscriber_count = 1,
        .requester = 0,
        .responder = 0,
        .topic = &signal_entrance_Message_desc
    },
};
const size_t g_flows_count = sizeof(g_flows) / sizeof(g_flows[0]);

/* ------------------------ OCORA OPS DEFINITIONS ---------------------- */

bool ocora_is_actor_valid(uint32_t id) {
  if(0<=id & id<g_actors_count)
    return true;
  else
    return false;
  }

const actor_config_t* ocora_get_actor_config(uint32_t id) {
  return &g_actors[id];
}

static const ocora_ops_t ocora_ops = {
  .ocora_is_actor_valid = ocora_is_actor_valid,
  .ocora_get_actor_config = ocora_get_actor_config
};

const ocora_ops_t* ocora_get_ops(void) {
  return &ocora_ops;
}

#if OCORAPI_FLOW_ENABLED
/* ------------------------- FLOW OPS DEFINITIONS ---------------------- */

bool flow_is_valid(uint32_t id) {
  if(0<=id & id<g_flows_count)
      return true;
  else
      return false;
}

const flow_config_t* flow_get_config(uint32_t id) {
  return &g_flows[id];
}

static const flow_ops_t flow_ops = {
  .flow_is_valid = flow_is_valid,
  .flow_get_config = flow_get_config
};

const flow_ops_t* flow_get_ops(void) {
  return &flow_ops;
}
#endif // OCORAPI_FLOW_ENABLED
