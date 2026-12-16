"""Shared utilities and constants for OCORA pipeline steps."""

from __future__ import annotations

import re
from pathlib import Path

THIS_DIR = Path(__file__).resolve().parent
SCRIPTS_DIR = THIS_DIR.parent
ROOT_DIR = SCRIPTS_DIR.parent

DEFAULT_SCHEMA              = ROOT_DIR/"templates"/"manifest.schema.json"
DEFAULT_LIB_OCORAPI_DIR     = ROOT_DIR/"install"/"${APP_TARGET_ARCH}"
DEFAULT_LIB_RAFT_DIR        = ROOT_DIR/"deps"/"raft"/"${APP_TARGET_ARCH}"
DEFAULT_LIB_CYCLONEDDS_DIR  = ROOT_DIR/"deps"/"cyclonedds"/"${APP_TARGET_ARCH}"
IDL_PAYLOAD_TYPE            = "octet"

DEFAULT_LIB_FILES = [
    f"{DEFAULT_LIB_CYCLONEDDS_DIR}/lib/libddsc.so",
    f"{DEFAULT_LIB_CYCLONEDDS_DIR}/lib/libcycloneddsidl.so",
    f"{DEFAULT_LIB_CYCLONEDDS_DIR}/lib/libcycloneddsidlc.so",
    f"{DEFAULT_LIB_OCORAPI_DIR}/lib/libocorapi.so",
    f"{DEFAULT_LIB_RAFT_DIR}/lib/libraft.so",
]

def sanitize_identifier(name: str) -> str:
    """Return an identifier safe for generated artifacts."""
    clean = re.sub(r"[^0-9A-Za-z_]", "_", name)
    if clean and clean[0].isdigit():
        clean = f"_{clean}"
    return clean or "_"


def upper_identifier(name: str) -> str:
    """Return an uppercase identifier suitable for header guards."""
    return sanitize_identifier(name).upper()
