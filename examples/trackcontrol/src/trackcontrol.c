#include "app.manifest.h"
#include "ocorapi.h"
#include "ocorapi_types.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const actor_config_t *const k_manifest = &g_actors[ACTOR_TRACKCONTROL];
int fd[FLOW_IDENTIFIER_COUNT];
consensus_sync_result_t g_sync_result;

static void consensus_applylog(const char *data, size_t len,
                               consensus_sync_result_t *sync_result) {
  memcpy(&g_trackcontrol_variables, data, len);
  memcpy(&g_sync_result, sync_result, sizeof(consensus_sync_result_t));
}

static void consensus_on_state_change(int state) {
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

static void consensus_on_leader_change(int leader_id) {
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
    .consensus_applylog = consensus_applylog,
    .consensus_on_state_change = consensus_on_state_change,
    .consensus_on_leader_change = consensus_on_leader_change,
};

const consensus_ops_t *consensus_get_ops(void) { return &g_consensus_ops; }

int TrackControl_init(void) {
  // TODO: initialise actor state and configure Flow endpoints using k_manifest
  if (OCORA_RETCODE_OK != ocora_init(ACTOR_TRACKCONTROL))
    return EXIT_FAILURE;
  fd[FLOW_AXLECOUNTER_ENTRANCE] =
      flow_open(FLOW_AXLECOUNTER_ENTRANCE, FLOW_ENDPOINT_SUBSCRIBER);
  if (fd[FLOW_AXLECOUNTER_ENTRANCE] < 0)
    return EXIT_FAILURE;
  fd[FLOW_AXLECOUNTER_EXIT] =
      flow_open(FLOW_AXLECOUNTER_EXIT, FLOW_ENDPOINT_SUBSCRIBER);
  if (fd[FLOW_AXLECOUNTER_EXIT] < 0)
    return EXIT_FAILURE;
  fd[FLOW_SIGNAL_ENTRANCE] =
      flow_open(FLOW_SIGNAL_ENTRANCE, FLOW_ENDPOINT_PUBLISHER);
  if (fd[FLOW_SIGNAL_ENTRANCE] < 0)
    return EXIT_FAILURE;
  return EXIT_SUCCESS;
}

void TrackControl_sync(TrackControl_variables_t *s) {
  if (consensus_is_leader()) {
    // TODO: implement the leader behaviour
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
      printf("[App] Consensus error — node shutting down\n");
      break;
    default:
      break;
    }
  } else {
    // TODO: implement the Follower behaviour
    int leader = consensus_get_leader_id();
    if (leader == CONSENSUS_NODE_ID_NONE)
      printf("[App] No leader known yet — cluster may be electing\n");
    else {
      printf("[App] I am Follower and Leader node ID is %d\n", leader);
      printf(
          "[App] - Variable = %d with committment at index %ld, term %ld, \n",
          g_trackcontrol_variables.counter, g_sync_result.idx, g_sync_result.term);
    }
  }
}

void TrackControl_step_entrance(int *counter) {
  axlecounter_entrance_Message msg;
  ocora_return_t ret = flow_receive(fd[FLOW_AXLECOUNTER_ENTRANCE], (void *)&msg,
                                    sizeof(axlecounter_entrance_Message));
  if (ret == OCORA_RETCODE_OK) {
    printf("[App] Message received, counter_entrance = %d\n",
           msg.counter_entrance);
    if(msg.counter_entrance == true)
      (*counter)++;
  }
}

void TrackControl_step_exit(int *counter) {
  axlecounter_exit_Message msg;
  ocora_return_t ret = flow_receive(fd[FLOW_AXLECOUNTER_EXIT], (void *)&msg,
                                    sizeof(axlecounter_exit_Message));
  if (ret == OCORA_RETCODE_OK) {
    printf("[App] Message received, counter_exit = %d\n", msg.counter_exit);
    if (msg.counter_exit == true)
      (*counter)--;
  }
}

int main(void) {
  setvbuf(stdout, NULL, _IOLBF, 0);
  (void)g_trackcontrol_variables;

  if (TrackControl_init() == EXIT_FAILURE)
    return EXIT_FAILURE;
  int counter = 0;
  int CYCLE_LENGTH = 20;
  signal_entrance_Message msg;

  TrackControl_sync(&g_trackcontrol_variables);
  while (true) {
    TrackControl_step_entrance(&counter);
    TrackControl_step_exit(&counter);
    if (counter > 0) {
      msg.signal_state_entrance = true;
    } else if (counter <= 0) {
      msg.signal_state_entrance = false;
    }
    ocora_return_t ret = flow_send(fd[FLOW_SIGNAL_ENTRANCE], (void *)&msg,
                                   sizeof(signal_entrance_Message));
    if (ret == OCORA_RETCODE_OK) {
      printf("[App] Signal message sent. state = %d, counter = %d\n",
             msg.signal_state_entrance, counter);
    }
    sleep(1);
  }

  return 0;
}
