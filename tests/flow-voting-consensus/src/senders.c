#include "app.manifest.h"
#include "ocorapi.h"
#include "ocorapi_types.h"
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

static const actor_config_t* const k_manifest = &g_actors[ACTOR_SENDERS];
int fd[FLOW_IDENTIFIER_COUNT];
consensus_sync_result_t g_sync_result;

static void consensus_applylog(const char *data, size_t len, consensus_sync_result_t* sync_result) {
    memcpy(&g_senders_variables, data, len);
    memcpy(&g_sync_result, sync_result, sizeof(consensus_sync_result_t));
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

    int my_id = consensus_get_status(NULL);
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

int senders_init(void)
{
    // TODO: initialise actor state and configure Flow endpoints using k_manifest
    if (OCORA_RETCODE_OK  != ocora_init(ACTOR_SENDERS))
          return EXIT_FAILURE;
    fd[FLOW_CHANNEL_SENSOR] = flow_open(FLOW_CHANNEL_SENSOR, FLOW_ENDPOINT_PUBLISHER);
    if (fd[FLOW_CHANNEL_SENSOR] < 0)
          return EXIT_FAILURE;
    return EXIT_SUCCESS;
}

void senders_step(const senders_variables_t *s, channel_sensor_Message* msg)
{
    if (!consensus_is_synced()) {
        printf("[App] Not synced with cluster yet, skipping send\n");
        return;
    }
    if (consensus_is_leader()) {
        consensus_sync_result_t res;
        ocora_return_t rc = consensus_sync(s, sizeof(*s), 3000, &res);
        switch (rc) {
        case OCORA_RETCODE_OK:
            printf("[App] Committed at index %ld, term %ld\n", res.idx, res.term);
            break;
        case OCORA_RETCODE_NOT_LEADER:
            printf("[App] Lost leadership during sync\n");
            return;
        case OCORA_RETCODE_TIMEOUT:
            printf("[App] No quorum within deadline — cluster may be partitioned\n");
            return;
        case OCORA_RETCODE_ERROR:
            printf("[App] Consensus error — node shutting down\n");
            return;
        default:
            break;
        }
    } else {
        int leader = consensus_get_leader_id();
        if (leader == CONSENSUS_NODE_ID_NONE) {
            printf("[App] No leader known yet — cluster may be electing\n");
            return;
        }
        printf("[App] I am Follower and Leader node ID is %d\n", leader);
        printf("[App] - Variable = %d with committment at index %ld, term %ld, \n", g_senders_variables.count_entrance, g_sync_result.idx, g_sync_result.term);
    }
    int ret = flow_send(fd[FLOW_CHANNEL_SENSOR], (void*)msg, sizeof(channel_sensor_Message));
    msg->counter++;
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);

    if (senders_init() == EXIT_FAILURE)
          return EXIT_FAILURE;
    channel_sensor_Message msg = {0};
    msg.axle_id = strdup("Senders");
    for (;;) {
        senders_step(&g_senders_variables, &msg);
        sleep(5);
    }
    return 0;
}
