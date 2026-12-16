// Generated from OCORA application manifest. Do not edit manually.
#include "app.manifest.h"
#include "ocora.h"
#include <unistd.h>
#include <stdlib.h>
#include <string.h>


static const actor_config_t* const k_manifest = &g_actors[ACTOR_PUBLISHERS];
int fd[FLOW_IDENTIFIER_COUNT];

int publishers_init(void)
{
    // TODO: initialise actor state and configure Flow endpoints using k_manifest
    if (OCORA_RETCODE_OK  != ocora_init(ACTOR_PUBLISHERS))
          return EXIT_FAILURE;
    fd[FLOW_CHANNEL_3TO1] = flow_open(FLOW_CHANNEL_3TO1, FLOW_ENDPOINT_PUBLISHER);
    if (fd[FLOW_CHANNEL_3TO1] < 0)
          return EXIT_FAILURE;
    return EXIT_SUCCESS;
}

void publishers_step(channel_3to1_Message msg)
{
    // TODO: implement the actor behaviour
    int ret = flow_send(fd[FLOW_CHANNEL_3TO1], (void*)&msg, sizeof(channel_3to1_Message));
    if(OCORA_RETCODE_OK == ret) {
        printf("Publisher :: Sent successfully! \n");
    } else {
        printf("Publisher :: ERROR for sending %d \n", ret);
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    (void)g_publishers_variables;
    int fd;

    if (publishers_init() == EXIT_FAILURE)
        return EXIT_FAILURE;
    channel_3to1_Message msg;
    msg.counter = 0;
    msg.axle_id = strdup("Publisher-A");
    for (;;) {
        publishers_step(msg);
        sleep(5);
        msg.counter++;
    }
    return 0;
}
