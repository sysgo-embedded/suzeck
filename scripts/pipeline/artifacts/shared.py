"""Shared constants and helpers for artifact generation."""

from __future__ import annotations

from pathlib import Path
from typing import Dict
from ..common import (
    DEFAULT_SCHEMA,
    DEFAULT_LIB_RAFT_DIR,
    DEFAULT_LIB_OCORAPI_DIR,
    DEFAULT_LIB_CYCLONEDDS_DIR,
    ROOT_DIR,
)

TYPE_ORDER = ["integer", "double", "boolean", "string"]

OCORA_EXTERNAL_LIBS = [
    "${CYCLONEDDS_LIBRARY_DIR}/libddsc.so",
    "${CYCLONEDDS_LIBRARY_DIR}/libcycloneddsidl.so",
    "${CYCLONEDDS_LIBRARY_DIR}/libcycloneddsidlc.so",
    "${OCORAPI_LIBRARY_DIR}/libocorapi.so",
    "${RAFT_LIBRARY_DIR}/libraft.so",
]

TYPE_DETAILS: Dict[str, Dict[str, str]] = {
    "integer": {
        "c_type": "int32_t",
        "actor_enum": "APP_VARIABLE_TYPE_INTEGER",
        "flow_enum": "FLOW_MESSAGE_FIELD_INTEGER",
    },
    "double": {
        "c_type": "double",
        "actor_enum": "APP_VARIABLE_TYPE_DOUBLE",
        "flow_enum": "FLOW_MESSAGE_FIELD_DOUBLE",
    },
    "boolean": {
        "c_type": "bool",
        "actor_enum": "APP_VARIABLE_TYPE_BOOLEAN",
        "flow_enum": "FLOW_MESSAGE_FIELD_BOOLEAN",
    },
    "string": {
        "c_type": "char*",
        "actor_enum": "APP_VARIABLE_TYPE_STRING",
        "flow_enum": "FLOW_MESSAGE_FIELD_STRING",
    },
}

TYPE_SIL: Dict[str, str] = {
    "sil1": "SAFETY_LEVEL_SIL_1",
    "sil2": "SAFETY_LEVEL_SIL_2",
    "sil3": "SAFETY_LEVEL_SIL_3",
    "sil4": "SAFETY_LEVEL_SIL_4"
}

def actor_variable_enum(manifest_type: str) -> str:
    try:
        return TYPE_DETAILS[manifest_type]["actor_enum"]
    except KeyError as exc:
        raise SystemExit(
            f"Unsupported actor variable type '{manifest_type}' in manifest"
        ) from exc


def actor_variable_c_type(manifest_type: str) -> str:
    try:
        return TYPE_DETAILS[manifest_type]["c_type"]
    except KeyError as exc:
        raise SystemExit(
            f"Unsupported actor variable type '{manifest_type}' in manifest"
        ) from exc


def flow_field_enum(manifest_type: str) -> str:
    try:
        return TYPE_DETAILS[manifest_type]["flow_enum"]
    except KeyError as exc:
        raise SystemExit(
            f"Unsupported flow message field type '{manifest_type}' in manifest"
        ) from exc


def flow_field_c_type(manifest_type: str) -> str:
    try:
        return TYPE_DETAILS[manifest_type]["c_type"]
    except KeyError as exc:
        raise SystemExit(
            f"Unsupported flow message field type '{manifest_type}' in manifest"
        ) from exc


def delivery_enum(value: str) -> str:
    value = (value or "").lower()
    if value == "atleastonce":
        return "FLOW_DELIVERY_AT_LEAST_ONCE"
    return "FLOW_DELIVERY_AT_MOST_ONCE"


def comm_type_enum(value: str) -> str:
    if value == "ReqRes":
        return "FLOW_TYPE_REQRESP"
    return "FLOW_TYPE_PUBSUB"

def write_file(path: Path, content: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")

__all__ = [
    "TYPE_ORDER",
#    "OCORA_MIDDLEWARE_SOURCES",
#    "OCORA_INCLUDE_DIRS",
    "OCORA_EXTERNAL_LIBS",
    "TYPE_DETAILS",
    "actor_variable_enum",
    "actor_variable_c_type",
    "flow_field_enum",
    "flow_field_c_type",
    "delivery_enum",
    "comm_type_enum",
    "write_file"
]
