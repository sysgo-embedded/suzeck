"""Generation helpers for the application manifest header artifact."""

from __future__ import annotations

from typing import Dict, List
from pathlib import Path
from .shared import TYPE_SIL, TYPE_DETAILS, TYPE_ORDER, actor_variable_c_type, comm_type_enum, delivery_enum
from .shared import write_file

def generate_app_manifest(
    metadata: Dict[str, str],
    actors: List[Dict[str, object]],
    flows: List[Dict[str, object]],
    out_dir: Path,
    ):
    #-> str:
    lines: List[str] = []
    lines.append("// Generated from OCORA application manifest. Do not edit manually.")
    lines.append("#ifndef APP_MANIFEST_H_")
    lines.append("#define APP_MANIFEST_H_")
    lines.append("")
    lines.append("#include <stddef.h>")
    lines.append("#include <stdbool.h>")
    lines.append("#include <stdint.h>")
    lines.append("")
    lines.append("#include \"ocorapi.h\"")
    lines.append("#include \"ocorapi_types.h\"")
    lines.append("")
    for flow in flows:
        lines.append(f"#include \"{flow['identifier']}.h\"")
    lines.append("")
    lines.append(f"#define OCORAPI_MANIFEST_APPLICATION \"{metadata['application']}\"")
    lines.append(f"#define OCORAPI_MANIFEST_VERSION     \"{metadata['version']}\"")
    lines.append("")
    if flows:
        lines.append("#define OCORAPI_FLOW_DEFINED")
        lines.append("")

    lines.append("typedef enum actor_identifier {")
    for i, actor in enumerate(actors):
        actor_name = actor['name']
        lines.append(f"    ACTOR_{actor_name.upper()} = {i},")
    lines.append(f"    ACTOR_IDENTIFIER_COUNT = {i + 1}")
    lines.append("} actor_identifier_t;")
    lines.append("")
    
    lines.append("typedef enum flow_identifier {")
    for i, flow in enumerate(flows):
        flow_name = flow['name']
        lines.append(f"    FLOW_{flow_name.upper()} = {i},")
    lines.append(f"    FLOW_IDENTIFIER_COUNT = {i + 1}")
    lines.append("} flow_identifier_t;")
    lines.append("")

    ### Variable Struct Defination
    for actor in actors:
        struct_name = f"{actor['name']}_variables"
        typedef_name = f"{actor['name']}_variables_t"
        lines.append(f"typedef struct {struct_name} {{")
        variables = actor.get("variables", [])
        if variables:
            for variable in variables:
                c_type = actor_variable_c_type(variable["manifest_type"])
                lines.append(f"    {c_type} {variable['name']};")
        else:
            lines.append("    /* No variables declared for this actor. */")
        lines.append(f"}} {typedef_name};")
        lines.append("")

    ### Variable Declaration Generation
    for actor in actors:
        typedef_name = f"{actor['name']}_variables_t"
        variables = actor.get("variables", [])
        if variables:
            lines.append(f"extern {typedef_name} g_{actor['name'].lower()}_variables;")
    lines.append("")
    lines.append("extern const actor_config_t g_actors[];")
    lines.append("extern const size_t g_actors_count;")
    lines.append("")
    lines.append("extern const flow_config_t  g_flows[];")
    lines.append("extern const size_t g_flows_count;")
    lines.append("")
    lines.append("#endif // APP_MANIFEST_H_")
    lines.append("")
    write_file(out_dir / "app.manifest.h", "\n".join(lines))
#    return "\n".join(lines)


__all__ = ["generate_app_manifest"]
