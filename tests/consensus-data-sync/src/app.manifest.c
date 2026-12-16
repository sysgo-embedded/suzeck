
// Generated from OCORA application manifest.
// DO NOT EDIT MANUALLY!

#include "app.manifest.h"

publisher_variables_t g_publisher_variables;
subscribers_variables_t g_subscribers_variables;

const actor_config_t g_actors[] = {
    {
        .name = "publisher",
        .identifier = ACTOR_PUBLISHER,
        .integrity = SAFETY_LEVEL_SIL_4,
        .replicas = 1,
        .heartbeat_periodicity_ms = 100,
        .variables = &g_publisher_variables,
        .variables_size = sizeof(publisher_variables_t),
        .discovery_service = NULL,
    },
    {
        .name = "subscribers",
        .identifier = ACTOR_SUBSCRIBERS,
        .integrity = SAFETY_LEVEL_SIL_4,
        .replicas = 5,
        .heartbeat_periodicity_ms = 100,
        .variables = &g_subscribers_variables,
        .variables_size = sizeof(subscribers_variables_t),
        .discovery_service = "ocorapi-discovery-subscribers",
    },
};
const size_t g_actors_count = sizeof(g_actors) / sizeof(g_actors[0]);

const flow_config_t g_flows[] = {
    {
        .name = "channel_3to1",
        .identifier = FLOW_CHANNEL_3TO1,
        .comm_type = FLOW_TYPE_PUBSUB,
        .delivery = FLOW_DELIVERY_AT_LEAST_ONCE,
        .voting_enabled = true,
        .moon = (flow_moon_t){ .M = 2, .N = 3 },
        .maximum_delivery_time_ms = 100,
        .inform_requester_on_timeout = false,
        .publishers = (uint64_t[]){ACTOR_PUBLISHER},
        .publisher_count = 1,
        .subscribers = (uint64_t[]){ACTOR_SUBSCRIBERS},
        .subscriber_count = 1,
        .requester = 0,
        .responder = 0,
        .topic = &channel_3to1_Message_desc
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
