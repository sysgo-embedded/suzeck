"""Generation helpers for the application manifest source artifact."""

from __future__ import annotations

from typing import Dict, List
from pathlib import Path

from .shared import (
    actor_variable_enum,
    comm_type_enum,
    delivery_enum,
    flow_field_enum,
    TYPE_SIL,
    write_file
)

def generate_app_source(
    metadata: Dict[str, str],
    actors: List[Dict[str, object]],
    flows: List[Dict[str, object]],
    out_dir: Path,
    timestamp: str
    ): 
    #-> str:
    lines: List[str] = []
    _ = metadata
    lines.append("")
    lines.append("// Generated from OCORA application manifest.")
    lines.append("// DO NOT EDIT MANUALLY!")
    lines.append("")
    lines.append("#include \"app.manifest.h\"")
    lines.append("")

    ### Variable Declaration Generation
    for actor in actors:
        typedef_name = f"{actor['name']}_variables_t"
        variables = actor.get("variables", [])
        if variables:
            lines.append(f"{typedef_name} g_{actor['name'].lower()}_variables;")
    lines.append("")

    ### Functional Actor Entries Generation
    lines.append("const actor_config_t g_actors[] = {")
    for actor in actors:
#        discovery_service =f"ocorapi-discovery-{metadata['application']}-{actor['name']}-{timestamp}"
        discovery_service = f"ocorapi-discovery-{actor['name'].lower()}"
        variables = actor.get("variables", [])
        array_name = f"g_{actor['name'].lower()}_variables"
        var_pointer = array_name if variables else "NULL"
        var_count = len(variables)
        lines.append("    {")
        lines.append(f"        .name = \"{actor['name']}\",")
        lines.append(f"        .identifier = ACTOR_{actor['name'].upper()},")
        lines.append(f"        .integrity = {TYPE_SIL[actor['integrity']]},")
        lines.append(f"        .replicas = {actor['replicas']},")
        lines.append(f"        .heartbeat_periodicity_ms = {actor['heartbeat']},")
        lines.append(f"        .variables = &{var_pointer},")
        lines.append(f"        .variables_size = sizeof({actor['name']}_variables_t),")
        if actor['replicas'] > 1:
            lines.append(f"        .discovery_service = \"{discovery_service}\",")
        else:
            lines.append(f"        .discovery_service = NULL,")
        lines.append("    },")
    lines.append("};")
    lines.append("const size_t g_actors_count = sizeof(g_actors) / sizeof(g_actors[0]);")
    lines.append("")

    ### Flow Entries Generation
    lines.append("const flow_config_t g_flows[] = {")
    for flow in flows:
        ident = flow["identifier"]
        publishers = flow.get("publishers", [])
        subscribers = flow.get("subscribers", [])
        if publishers:
            publishers_array = "(uint64_t[]){"
            for i, publisher in enumerate(publishers):
                publishers_array = publishers_array + f"ACTOR_{publisher.upper()}"
                if i < len(publishers) - 1:
                    publishers_array = publishers_array + ","
            publishers_array = publishers_array + "}"
        if subscribers:
            subscribers_array = "(uint64_t[]){"
            for i, subscriber in enumerate(subscribers):
                subscribers_array = subscribers_array + f"ACTOR_{subscriber.upper()}"
                if i < len(subscribers) - 1:
                    subscribers_array = subscribers_array + ","
            subscribers_array = subscribers_array + "}"
        publishers_name = f"g_{ident}_publishers"
        subscribers_name = f"g_{ident}_subscribers"
        message_fields = flow.get("message_fields", [])
        fields_name = f"g_{ident}_message_fields" if message_fields else "NULL"
        field_count = len(message_fields)
        lines.append("    {")
        lines.append(f"        .name = \"{flow['name']}\",")
        lines.append(f"        .identifier = FLOW_{flow['name'].upper()},")
        comm_type_literal = comm_type_enum(flow["type"])
        delivery_literal = delivery_enum(flow["message_delivery"])
        lines.append(f"        .comm_type = {comm_type_literal},")
        lines.append(f"        .delivery = {delivery_literal},")
        lines.append(f"        .voting_enabled = {'true' if flow['voting'] else 'false'},")
        lines.append(f"        .moon = (flow_moon_t){{ .M = {flow['moon']['m']}, .N = {flow['moon']['n']} }},")
        lines.append(f"        .maximum_delivery_time_ms = {flow['maximum_delivery_ms']},")
        lines.append(f"        .inform_requester_on_timeout = {'true' if flow['inform_requester'] else 'false'},")
        requester = flow.get("requester")
        responder = flow.get("responder")
        requester_literal = f"ACTOR_{requester.upper()}" if requester else "0"
        responder_literal = f"ACTOR_{responder.upper()}" if responder else "0"
        if publishers:
            lines.append(f"        .publishers = {publishers_array},")
            lines.append(f"        .publisher_count = {len(publishers)},")
        else:
            lines.append("        .publishers = NULL,")
            lines.append("        .publisher_count = 0,")
        if subscribers:
            lines.append(f"        .subscribers = {subscribers_array},")
            lines.append(f"        .subscriber_count = {len(subscribers)},")
        else:
            lines.append("        .subscribers = NULL,")
            lines.append("        .subscriber_count = 0,")
        lines.append(f"        .requester = {requester_literal},")
        lines.append(f"        .responder = {responder_literal},")
        lines.append(f"        .topic = &{flow['name'].lower()}_Message_desc")
        lines.append("    },")
    lines.append("};")
    lines.append("const size_t g_flows_count = sizeof(g_flows) / sizeof(g_flows[0]);")
    lines.append("")
    
    lines.append("/* ------------------------ OCORA OPS DEFINITIONS ---------------------- */")
    lines.append("")
    lines.append("bool ocora_is_actor_valid(uint32_t id) {")
    lines.append("  if(0<=id & id<g_actors_count)")
    lines.append("    return true;")
    lines.append("  else")
    lines.append("    return false;")
    lines.append("  }")
    lines.append("")

    lines.append("const actor_config_t* ocora_get_actor_config(uint32_t id) {")
    lines.append("  return &g_actors[id];")
    lines.append("}")
    lines.append("")

    lines.append("static const ocora_ops_t ocora_ops = {")
    lines.append("  .ocora_is_actor_valid = ocora_is_actor_valid,")
    lines.append("  .ocora_get_actor_config = ocora_get_actor_config")
    lines.append("};")
    lines.append("")

    lines.append("const ocora_ops_t* ocora_get_ops(void) {")
    lines.append("  return &ocora_ops;")
    lines.append("}")
    lines.append("")

    lines.append("#if OCORAPI_FLOW_ENABLED")
    lines.append("/* ------------------------- FLOW OPS DEFINITIONS ---------------------- */")
    lines.append("")
    lines.append("bool flow_is_valid(uint32_t id) {")
    lines.append("  if(0<=id & id<g_flows_count)")
    lines.append("      return true;")
    lines.append("  else")
    lines.append("      return false;")
    lines.append("}")
    lines.append("")

    lines.append("const flow_config_t* flow_get_config(uint32_t id) {")
    lines.append("  return &g_flows[id];")
    lines.append("}")
    lines.append("")
    
    lines.append("static const flow_ops_t flow_ops = {")
    lines.append("  .flow_is_valid = flow_is_valid,")
    lines.append("  .flow_get_config = flow_get_config")
    lines.append("};")
    lines.append("")

    lines.append("const flow_ops_t* flow_get_ops(void) {")
    lines.append("  return &flow_ops;")
    lines.append("}")
    lines.append("#endif // OCORAPI_FLOW_ENABLED")
    lines.append("")

    write_file(out_dir / "app.manifest.c", "\n".join(lines))
#    return "\n".join(lines)


__all__ = ["generate_app_source"]
