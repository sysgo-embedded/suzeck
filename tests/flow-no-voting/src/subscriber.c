// Generated from OCORA application manifest. Do not edit manually.
#include "app.manifest.h"
#include "ocora.h"
#include <stdlib.h>

static const actor_config_t* const k_manifest = &g_actors[ACTOR_SUBSCRIBER];
int fd[FLOW_IDENTIFIER_COUNT];

int subscriber_init(void)
{
    // TODO: initialise actor state and configure Flow endpoints using k_manifest
    if (OCORA_RETCODE_OK  != ocora_init(ACTOR_SUBSCRIBER))
          return EXIT_FAILURE;
    fd[FLOW_CHANNEL_3TO1] = flow_open(FLOW_CHANNEL_3TO1, FLOW_ENDPOINT_SUBSCRIBER);
    if (fd[FLOW_CHANNEL_3TO1] < 0)
          return EXIT_FAILURE;
    return EXIT_SUCCESS;
}

void subscriber_step(void)
{
    // TODO: implement the actor behaviour
    channel_3to1_Message msg;
    int ret = flow_receive(fd[FLOW_CHANNEL_3TO1], (void*)&msg, sizeof(channel_3to1_Message));
    if(OCORA_RETCODE_OK == ret) {
        printf("Subscriber :: Received actor_id = %d, replica_id = %d, axle_id = %s, counter_entrance = %d \n", msg.header.actor_id, msg.header.replica_id, msg.axle_id, msg.counter);
    } else {
        printf("Subscriber :: ERROR for receiving: %d \n", ret);
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    (void)g_subscriber_variables;
    int fd;

    if (subscriber_init() == EXIT_FAILURE)
          return EXIT_FAILURE;
    for (;;) {
        subscriber_step();
    }
    return 0;
}
