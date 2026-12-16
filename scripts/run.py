#!/usr/bin/env python3
#
# This scripts generates application manifest and source files from the given manifest json file
#
# run.py --manifest examples/1to1/1to1-manifest.json --target x86_64 --skip-build
# or
# run.py --manifest examples/1to1/1to1-manifest.json --target aarch64 --skip-build
#
"""Entry point orchestrating the OCORA build pipeline."""

from __future__ import annotations

import argparse
import sys
import os
from pathlib import Path

from pipeline.common import (
    DEFAULT_SCHEMA,
    DEFAULT_LIB_RAFT_DIR,
    DEFAULT_LIB_OCORAPI_DIR,
    DEFAULT_LIB_CYCLONEDDS_DIR,
    ROOT_DIR,
)
from pipeline.build_application import build_application
from pipeline.generate_artifacts import generate_artifacts
from pipeline.parse_manifest import list_flow_identifiers, parse_manifest


def _build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description="Run OCORA application build pipeline")
    parser.add_argument(
        "--manifest", 
        type=Path, 
        required=True, 
        help="Path to the application manifest JSON file")
    parser.add_argument(
        "--target", 
        type=str,
        help="Target architecture for application build"
    )
    parser.add_argument(
        "--schema",
        type=Path,
        default=DEFAULT_SCHEMA,
        help=f"Path to the manifest JSON schema (default: {DEFAULT_SCHEMA})",
    )
    parser.add_argument(
        "--out-dir",
        type=Path,
        help=f"Output directory for generated headers/sources",
    )
    parser.add_argument(
        "--idl-dir",
        type=Path,
        help=f"Output directory for generated IDL files",
    )
    parser.add_argument(
        "--build-dir",
        type=Path,
        help=f"Build directory for CMake output",
    )
    parser.add_argument(
        "--install-dir",
        type=Path,
        help=f"Installation directory for the built artifacts",
    )
    parser.add_argument(
        "--build-type",
        default="Debug",
        help="CMake build type to use (default: Debug)",
    )
    parser.add_argument(
        "--skip-build", 
        action="store_true", 
        help="Skip the CMake build/install pipeline step"
    )
    parser.add_argument(
        "--list-flows", 
        action="store_true", 
        help="Print sanitised flow identifiers and exit"
    )
    parser.add_argument(
        "--no-clean-build",
        dest="clean_build",
        action="store_false",
        help="Preserve existing build/install directories instead of removing them first",
    )
    parser.set_defaults(clean_build=True)
    return parser


def main(argv: list[str]) -> int:
    parser = _build_parser()
    args = parser.parse_args(argv)

    manifest_path = args.manifest.resolve()
    schema_path = args.schema.resolve()
    app_out_dir = args.out_dir or (manifest_path.parent / "src")
    app_out_dir = app_out_dir.resolve()
    app_idl_dir = args.idl_dir  or (manifest_path.parent / "idl")
    app_idl_dir = app_idl_dir.resolve()
    app_build_dir = args.build_dir  or (manifest_path.parent / "build")
    app_build_dir = app_build_dir.resolve()
    app_install_dir = args.install_dir  or (manifest_path.parent / "install")
    app_install_dir = app_install_dir.resolve()
    app_deploy_dir = args.out_dir or (manifest_path.parent / "deploy")
    app_deploy_dir = app_deploy_dir.resolve()
    app_target_arch = args.target or ("x86_64")
    
    script_path = Path(__file__).resolve()
    script_path = script_path.parent
    project_path = script_path.parent

    manifest_result = parse_manifest(manifest_path, schema_path)

    if args.list_flows:
        for identifier in list_flow_identifiers(manifest_result):
            print(identifier)
        return 0

    generate_artifacts(manifest_result, app_target_arch, app_out_dir, app_idl_dir, app_deploy_dir, project_path)

"""     if args.skip_build:
        return 0

    build_application(
        source_dir=ROOT_DIR,
        build_dir=build_dir,
        install_dir=install_dir,
        lib_ocorapi_dir=DEFAULT_LIB_OCORAPI_DIR,
        lib_cyclonedds_dir=DEFAULT_LIB_CYCLONEDDS_DIR,
        build_type=args.build_type,
        clean=args.clean_build,
    )
    return 0 """


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
