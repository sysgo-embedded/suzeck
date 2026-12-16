
// Generated from OCORA application manifest.
// DO NOT EDIT MANUALLY!

#include "app.manifest.h"

senders_variables_t g_senders_variables;
receiver_variables_t g_receiver_variables;

const actor_config_t g_actors[] = {
    {
        .name = "senders",
        .identifier = ACTOR_SENDERS,
        .integrity = SAFETY_LEVEL_SIL_4,
        .replicas = 3,
        .heartbeat_periodicity_ms = 100,
        .variables = &g_senders_variables,
        .variables_size = sizeof(senders_variables_t),
        .discovery_service = "ocorapi-discovery-senders",
    },
    {
        .name = "receiver",
        .identifier = ACTOR_RECEIVER,
        .integrity = SAFETY_LEVEL_SIL_4,
        .replicas = 1,
        .heartbeat_periodicity_ms = 100,
        .variables = &g_receiver_variables,
        .variables_size = sizeof(receiver_variables_t),
        .discovery_service = NULL,
    },
};
const size_t g_actors_count = sizeof(g_actors) / sizeof(g_actors[0]);

const flow_config_t g_flows[] = {
    {
        .name = "channel_sensor",
        .identifier = FLOW_CHANNEL_SENSOR,
        .comm_type = FLOW_TYPE_PUBSUB,
        .delivery = FLOW_DELIVERY_AT_LEAST_ONCE,
        .voting_enabled = true,
        .moon = (flow_moon_t){ .M = 2, .N = 3 },
        .maximum_delivery_time_ms = 100,
        .inform_requester_on_timeout = false,
        .publishers = (uint64_t[]){ACTOR_SENDERS},
        .publisher_count = 1,
        .subscribers = (uint64_t[]){ACTOR_RECEIVER},
        .subscriber_count = 1,
        .requester = 0,
        .responder = 0,
        .topic = &channel_sensor_Message_desc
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
