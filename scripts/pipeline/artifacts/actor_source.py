"""Generation helper for per-actor template sources."""

from __future__ import annotations

from typing import Dict
from pathlib import Path
from .shared import write_file

def generate_actor_source(
    actor: Dict[str, object],
    flows: List[Dict[str, object]],
    index: int,
    filename: str,
    out_dir: Path
    ):

    lines = []
    flow_ops = []
    flow_msg = []

    lines.append("#include \"app.manifest.h\"")
    lines.append("#include \"ocorapi.h\"")
    lines.append("#include \"ocorapi_types.h\"")
    lines.append("#include <stdlib.h>")
    lines.append("#include <unistd.h>")
    lines.append("#include <string.h>")
    lines.append("")

    state_typedef = f"{actor['identifier']}_variables_t"
    state_var = f"g_{actor['name'].lower()}_variables"
    lines.append(f"static const actor_config_t* const k_manifest = &g_actors[ACTOR_{actor['identifier'].upper()}];")
    lines.append("int fd[FLOW_IDENTIFIER_COUNT];")
    lines.append("consensus_sync_result_t g_sync_result;")
    lines.append("")

    lines.append("static void consensus_applylog(const char *data, size_t len, consensus_sync_result_t* sync_result) {")
    lines.append(f"    memcpy(&{state_var}, data, len);")
    lines.append("    memcpy(&g_sync_result, sync_result, sizeof(consensus_sync_result_t));")
    lines.append("}")
    lines.append("")

    lines.append("static void consensus_on_state_change(int state)")
    lines.append("{")
    lines.append("    switch (state) {")
    lines.append("      case CONSENSUS_STATE_FOLLOWER:")
    lines.append("        printf(\"[Consensus] State → FOLLOWER\\n\");")
    lines.append("        break;")
    lines.append("    case CONSENSUS_STATE_PRECANDIDATE:")
    lines.append("        printf(\"[Consensus] State → PRECANDIDATE (starting pre-vote)\\n\");")
    lines.append("        break;")
    lines.append("    case CONSENSUS_STATE_CANDIDATE:")
    lines.append("        printf(\"[Consensus] State → CANDIDATE (election started)\\n\");")
    lines.append("        break;")
    lines.append("    case CONSENSUS_STATE_LEADER:")
    lines.append("        printf(\"[Consensus] State → LEADER (this node is now leader)\\n\");")
    lines.append("        break;")
    lines.append("    default:")
    lines.append("        printf(\"[Consensus] State → UNKNOWN (%d)\\n\", state);")
    lines.append("        break;")
    lines.append("    }")
    lines.append("}")
    lines.append("")

    lines.append("static void consensus_on_leader_change(int leader_id)")
    lines.append("{")
    lines.append("    if (leader_id == CONSENSUS_NODE_ID_NONE) {")
    lines.append("        printf(\"[Consensus] Leader lost — no leader currently known\\n\");")
    lines.append("        return;")
    lines.append("    }")
    lines.append("")
    lines.append("    int my_id = consensus_get_status(NULL);")
    lines.append("    if (consensus_is_leader()) {")
    lines.append("        printf(\"[Consensus] I am the new leader (node %d)\\n\", leader_id);")
    lines.append("    } else {")
    lines.append("        printf(\"[Consensus] New leader elected: node %d\\n\", leader_id);")
    lines.append("    }")
    lines.append("}")
    lines.append("")

    lines.append("consensus_ops_t g_consensus_ops = {")
    lines.append("    .consensus_applylog       = consensus_applylog,")
    lines.append("    .consensus_on_state_change  = consensus_on_state_change,")
    lines.append("    .consensus_on_leader_change = consensus_on_leader_change,")
    lines.append("};")
    lines.append("")
    lines.append("const consensus_ops_t* consensus_get_ops(void) {")
    lines.append("  return &g_consensus_ops;")
    lines.append("}")
    lines.append("")

    init_fn = f"{actor['identifier']}_init"
    step_fn = f"{actor['identifier']}_step"

    lines.append(f"int {init_fn}(void)")
    lines.append("{")
    lines.append("    // TODO: initialise actor state and configure Flow endpoints using k_manifest")
    lines.append(f"    if (OCORA_RETCODE_OK  != ocora_init(ACTOR_{actor['identifier'].upper()}))")
    lines.append("          return EXIT_FAILURE;")
    for flow in flows:
        for end_point in flow['publishers']:
            if end_point == actor['identifier']:
                lines.append(f"    fd[FLOW_{flow['name'].upper()}] = flow_open(FLOW_{flow['name'].upper()}, FLOW_ENDPOINT_PUBLISHER);")
                lines.append(f"    if (fd[FLOW_{flow['name'].upper()}] < 0)")
                lines.append("          return EXIT_FAILURE;")
                flow_ops.append(f"int ret = flow_send(fd[FLOW_{flow['name'].upper()}], (void*)&msg, sizeof({flow['name'].lower()}_Message));")
                flow_msg.append(f"{flow['name'].lower()}_Message msg;")
        for end_point in flow['subscribers']:
            if end_point == actor['identifier']:
                lines.append(f"    fd[FLOW_{flow['name'].upper()}] = flow_open(FLOW_{flow['name'].upper()}, FLOW_ENDPOINT_SUBSCRIBER);")
                lines.append(f"    if (fd[FLOW_{flow['name'].upper()}] < 0)")
                lines.append("          return EXIT_FAILURE;")
                flow_ops.append(f"int ret = flow_receive(fd[FLOW_{flow['name'].upper()}], (void*)&msg, sizeof({flow['name'].lower()}_Message));")
                flow_msg.append(f"{flow['name'].lower()}_Message msg;")
    lines.append("    return EXIT_SUCCESS;")
    lines.append("}")
    lines.append("")

    lines.append(f"void {step_fn}(const {state_typedef} *s)")
    lines.append("{")
    lines.append("    if (consensus_is_leader()) {")
    lines.append("        // TODO: implement the leader behaviour")
    lines.append("        consensus_sync_result_t res;")
    lines.append("        ocora_return_t rc = consensus_sync(s, sizeof(*s), 3000, &res);")
    lines.append("        switch (rc) {")
    lines.append("        case OCORA_RETCODE_OK:")
    lines.append("            printf(\"[App] Committed at index %ld, term %ld\\n\", res.idx, res.term);")
    lines.append("            break;")
    lines.append("        case OCORA_RETCODE_NOT_LEADER:")
    lines.append("            printf(\"[App] Lost leadership during sync\\n\");")
    lines.append("            break;")
    lines.append("        case OCORA_RETCODE_TIMEOUT:")
    lines.append("            printf(\"[App] No quorum within deadline — cluster may be partitioned\\n\");")
    lines.append("            break;")
    lines.append("        case OCORA_RETCODE_ERROR:")
    lines.append("            printf(\"[App] Consensus error — node shutting down\\n\");")
    lines.append("            break;")
    lines.append("        default:")
    lines.append("            break;")
    lines.append("        }")
    lines.append("    } else {")
    lines.append("        int leader = consensus_get_leader_id();")
    lines.append("        if (leader == CONSENSUS_NODE_ID_NONE)")
    lines.append("            printf(\"[App] No leader known yet — cluster may be electing\\n\");")
    lines.append("        else {")
    lines.append("            // TODO: implement the Follower behaviour")
    lines.append("            printf(\"[App] I am Follower and Leader node ID is %d\\n\", leader);")
    lines.append(f"            printf(\"[App] - Variable = %d with committment at index %ld, term %ld, \\n\", {state_var}, g_sync_result.idx, g_sync_result.term);")
    lines.append("        }")
    lines.append("    }")
    for msg in flow_msg:
        lines.append(f"    {msg}")
    for ops in flow_ops:
        lines.append(f"    {ops}")
    lines.append("}")
    lines.append("")

    lines.append("int main(void)")
    lines.append("{")
    lines.append("    setvbuf(stdout, NULL, _IOLBF, 0);")
    lines.append(f"    (void){state_var};")
    lines.append(f"    int fd;")
    lines.append("")
    lines.append(f"    if ({init_fn}() == EXIT_FAILURE)")
    lines.append("          return EXIT_FAILURE;")
    lines.append("    for (;;) {")
    lines.append(f"        {step_fn}(&{state_var});")
    lines.append("      sleep(5);")
    lines.append("    }")
    lines.append("    return 0;")
    lines.append("}")
    lines.append("")

    write_file(out_dir / filename, "\n".join(lines))
#    return "\n".join(lines)


__all__ = ["generate_actor_source"]
