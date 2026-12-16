"""Generation helper for DDS IDL artifacts."""

from __future__ import annotations
from typing import Dict, List
from ..common import IDL_PAYLOAD_TYPE
from .shared import write_file
from pathlib import Path

def generate_idl(
    flow: Dict[str, object],
    filename: str,
    out_dir: Path
    ):
    lines: List[str] = []
    lines.append("// Generated from OCORA application manifest. Do not edit manually.")
    lines.append("")
    lines.append("#include \"FlowMessageHeader.idl\"")
    lines.append("")
    module_name = flow["identifier"]
    lines.append(f"module {module_name} {{")
    lines.append("  @final")
    lines.append("  @topic")
    lines.append("  struct Message {")
    lines.append("    @key OCORA::Flow::FlowMessageHeader header;")
    message_fields: List[Dict[str, str]] = flow.get("message_fields", [])
    if message_fields:
        for field in message_fields:
            lines.append(f"    {field['idl_type']} {field['name']};")
    else:
        lines.append("    string payload;")
    lines.append("  };")
    lines.append("  typedef sequence<Message> MessageSeq;")
    lines.append("};")
    lines.append("")
    write_file(out_dir / filename, "\n".join(lines))


def generate_idl_header(
    filename: str,
    out_dir: Path
    ):
    lines: List[str] = []
    lines.append("// Generated from OCORA application manifest. Do not edit manually.")
    lines.append("module OCORA {")
    lines.append("  module Flow {")
    lines.append("    @final")
    lines.append("    struct FlowMessageHeader {")
    lines.append("      @key unsigned long flow_id;")
    lines.append("      unsigned long actor_id;")
    lines.append("      unsigned long replica_id;")
    lines.append("      unsigned long long seq;")
    lines.append("      unsigned long epoch;")
    lines.append("      long long platform_ts_ns;")
    lines.append("      unsigned long total_size;")
    lines.append("    };")
    lines.append("  };")
    lines.append("};")
    lines.append("")
    write_file(out_dir / filename, "\n".join(lines))

__all__ = ["generate_idl", "generate_idl_header"]
