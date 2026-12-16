// Generated from OCORA application manifest. Do not edit manually.
#include "app.manifest.h"
#include "ocora.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const actor_config_t* const k_manifest = &g_actors[ACTOR_PUBLISHER];
int fd[FLOW_IDENTIFIER_COUNT];

/* ------------------------- CONSENSUS OPS DEFINITIONS ---------------------- */

static void consensus_applylog(uint32_t actor_id, const char *data, size_t len) {
    memcpy(&g_subscribers_variables, data, len);
}

static void consensus_on_state_change(int state)
{
    switch (state) {
    case CONSENSUS_STATE_FOLLOWER:
        printf("[Consensus] State → FOLLOWER\n");
        break;
    case CONSENSUS_STATE_PRECANDIDATE:
        printf("[Consensus] State → PRECANDIDATE (starting pre-vote)\n");
        break;
    case CONSENSUS_STATE_CANDIDATE:
        printf("[Consensus] State → CANDIDATE (election started)\n");
        break;
    case CONSENSUS_STATE_LEADER:
        printf("[Consensus] State → LEADER (this node is now leader)\n");
        break;
    default:
        printf("[Consensus] State → UNKNOWN (%d)\n", state);
        break;
    }
}

static void consensus_on_leader_change(int leader_id)
{
    if (leader_id == CONSENSUS_NODE_ID_NONE) {
        printf("[Consensus] Leader lost — no leader currently known\n");
        return;
    }

    int my_id = consensus_get_status(NULL); /* just for illustration */
    if (consensus_is_leader()) {
        printf("[Consensus] I am the new leader (node %d)\n", leader_id);
    } else {
        printf("[Consensus] New leader elected: node %d\n", leader_id);
    }
}

consensus_ops_t g_consensus_ops = {
    .consensus_applylog       = consensus_applylog,
    .consensus_on_state_change  = consensus_on_state_change,
    .consensus_on_leader_change = consensus_on_leader_change,
};

const consensus_ops_t* consensus_get_ops(void) {
  return &g_consensus_ops;
}

int publisher_init(void)
{
    // TODO: initialise actor state and configure Flow endpoints using k_manifest
    if (OCORA_RETCODE_OK  != ocora_init(ACTOR_PUBLISHER))
          return EXIT_FAILURE;
//    fd[FLOW_CHANNEL_3TO1] = flow_open(FLOW_CHANNEL_3TO1, FLOW_ENDPOINT_PUBLISHER);
//    if (fd[FLOW_CHANNEL_3TO1] < 0)
//          return EXIT_FAILURE;
}

void publisher_step(void)
{
    // TODO: implement the actor behaviour
//    channel_3to1_Message msg;
//    int ret = flow_send(fd[FLOW_CHANNEL_3TO1], (void*)&msg, sizeof(channel_3to1_Message));
}

int main(void)
{
    (void)g_publisher_variables;
    int fd;

    if (publisher_init() == EXIT_FAILURE)
          return EXIT_FAILURE;
    for (;;) {
        publisher_step();
      sleep(5);
    }
    return 0;
}
