// Generated from OCORA application manifest. Do not edit manually.
#include "app.manifest.h"
#include "ocora.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const actor_config_t* const k_manifest = &g_actors[ACTOR_SUBSCRIBERS];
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

/* ------------------------------------------------------------------ */
/*  Application logic                                                   */
/* ------------------------------------------------------------------ */

void subscriber_state(const subscribers_variables_t *s)
{
    if (!consensus_is_leader()) {
        int leader = consensus_get_leader_id();
        if (leader == CONSENSUS_NODE_ID_NONE)
            printf("[App] No leader known yet — cluster may be electing\n");
        else
            printf("[App] Not leader, forward request to node %d\n", leader);
        return;
    }

    consensus_sync_result_t res;
    ocora_return_t rc = consensus_sync(s, sizeof(*s), 3000, &res);

    switch (rc) {
    case OCORA_RETCODE_OK:
        printf("[App] Committed at index %ld, term %ld\n", res.idx, res.term);
        break;
    case OCORA_RETCODE_NOT_LEADER:
        printf("[App] Lost leadership during sync\n");
        break;
    case OCORA_RETCODE_TIMEOUT:
        printf("[App] No quorum within deadline — cluster may be partitioned\n");
        break;
    case OCORA_RETCODE_ERROR:
        printf("[App] Raft error — node shutting down\n");
        break;
    default:
        break;
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);

    if (ocora_init(ACTOR_SUBSCRIBERS) != OCORA_RETCODE_OK)
        return EXIT_FAILURE;

    int count = 0;
    for (;;) {
        g_subscribers_variables.count_exit++;
        subscriber_state(&g_subscribers_variables);
        sleep(5);
    }
    ocora_shutdown();

    return 0;
}
