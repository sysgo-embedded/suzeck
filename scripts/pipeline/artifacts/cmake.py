"""Generation helper for the CMake configuration artifact."""

from __future__ import annotations
from typing import Dict, List
from pathlib import Path
from .shared import write_file
from ..common import (
    DEFAULT_SCHEMA,
    DEFAULT_LIB_RAFT_DIR,
    DEFAULT_LIB_OCORAPI_DIR,
    DEFAULT_LIB_CYCLONEDDS_DIR,
    DEFAULT_LIB_FILES,
    ROOT_DIR,
)


def generate_cmake(
    metadata: Dict[str, str],
    target_arch: str,
    actors: List[Dict[str, object]],
    flows: List[Dict[str, object]],
    out_dir: Path
    ):
    # -> str:
    ocora_root = ROOT_DIR.resolve().as_posix()

    lines: List[str] = []
    lines.append("#")
    lines.append("# Please run the following commands to build the OCORAPI Application")
    lines.append("#")
    lines.append("# cmake -S . -B build -DAPP_TARGET_ARCH=x86_64 -DCMAKE_TOOLCHAIN_FILE=../../toolchains/x86_64-linux.cmake")
    lines.append("# cmake --build build --target install")
    lines.append("#")
    lines.append("")

    lines.append("cmake_minimum_required(VERSION 3.20)")
    lines.append(f"project({metadata['application']}_actors LANGUAGES C)")
    lines.append("")

    lines.append("include(GNUInstallDirs)")
    lines.append("")

    lines.append("if(NOT APP_TARGET_ARCH)")
    lines.append("    message(FATAL_ERROR \"APP_TARGET_ARCH is not set. Pass -DAPP_TARGET_ARCH=x86_64 or aarch64\")")
    lines.append("endif()")
    lines.append("")

    lines.append("# Enable each module of the OCORA PI middleware")
    lines.append("add_compile_definitions(")
    lines.append("    OCORAPI_FLOW_ENABLED=1          # Enable (1) or disable (0) Flow")
    lines.append("    OCORAPI_RUNTIME_ENABLED=1       # Enable (1) or disable (0) Runtime of Flow")
    lines.append("    OCORAPI_ADAPTER_ENABLED=1       # Enable (1) or disable (0) Adapter of Flow")
    lines.append("    OCORAPI_CYCLONEDDS_ENABLED=1    # Enable (1) or disable (0) CycloneDDS of Flow")
    lines.append("    OCORAPI_VOTING_ENABLED=1        # Enable (1) or disable (0) Voting")
    lines.append("    OCORAPI_CONSENSUS_ENABLED=1     # Enable (1) or disable (0) Consensus")
    lines.append(")")

    lines.append("if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)")
    lines.append("    set(CMAKE_INSTALL_PREFIX \"${CMAKE_CURRENT_SOURCE_DIR}/install/${APP_TARGET_ARCH}\" CACHE PATH \"Default install path\" FORCE)")
    lines.append("endif()")
    
    lines.append(f"set(CYCLONEDDS_DIR \"{DEFAULT_LIB_CYCLONEDDS_DIR}\")")
    lines.append(f"set(RAFT_DIR \"{DEFAULT_LIB_RAFT_DIR}\")")
    lines.append(f"set(OCORAPI_DIR \"{DEFAULT_LIB_OCORAPI_DIR}\")")
    lines.append("")

    lines.append("find_package(Threads REQUIRED)")
    lines.append("")

    lines.append("set(APP_IDL_DIR ${CMAKE_CURRENT_LIST_DIR}/idl)")
    lines.append("file(GLOB_RECURSE APP_IDL_GENERATED_C \"${APP_IDL_DIR}/*.c\")")
    lines.append("file(GLOB_RECURSE APP_IDL_GENERATED_H \"${APP_IDL_DIR}/*.h\")")
    lines.append("")

    lines.append("add_custom_target(app_idl_codegen DEPENDS ${APP_IDL_GENERATED_C} ${APP_IDL_GENERATED_H})")
    lines.append("")

    lines.append("set(APP_EXTERNAL_LIBS")
    lines.append("    \"${OCORAPI_DIR}/lib/libocorapi.a\"")
    lines.append("    \"${CYCLONEDDS_DIR}/lib/libddsc.a\"")
    lines.append("    \"${RAFT_DIR}/lib/libraft.a\"")
    lines.append("    \"m\"")
    lines.append("    \"rt\"")
    lines.append("    \"dl\"")
    lines.append(")")
    lines.append("")
    
    lines.append("set(APP_INCLUDE_DIRS")
    lines.append("    ${CMAKE_CURRENT_LIST_DIR}")
    lines.append("    ${APP_IDL_DIR}")
    lines.append("    ${OCORAPI_DIR}/include")
    lines.append("    ${CYCLONEDDS_DIR}/include")
    lines.append("    ${RAFT_DIR}/include")
    lines.append(")")
    lines.append("")
    
    lines.append("# ================================")
    lines.append("# Common function for executables")
    lines.append("# ================================")
    lines.append("function(configure_app TARGET_NAME SOURCE_FILE)")
    lines.append("    add_executable(${TARGET_NAME}")
    lines.append("        ${SOURCE_FILE}")
    lines.append("        ${CMAKE_CURRENT_LIST_DIR}/src/app.manifest.c")
    lines.append("        ${APP_IDL_GENERATED_C}")
    lines.append("    )")
    lines.append("    target_include_directories(${TARGET_NAME} PRIVATE ${APP_INCLUDE_DIRS})")
    lines.append("    target_link_libraries(${TARGET_NAME} PRIVATE Threads::Threads ${APP_EXTERNAL_LIBS})")
    lines.append("    target_compile_features(${TARGET_NAME} PRIVATE c_std_99)")
    lines.append("    target_compile_definitions(${TARGET_NAME} PRIVATE _POSIX_C_SOURCE=200809L)")
    lines.append("    add_dependencies(${TARGET_NAME} app_idl_codegen)")
    lines.append("    install(TARGETS ${TARGET_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_PREFIX})")
    lines.append("endfunction()")

    lines.append("# ================================")
    lines.append("# Targets")
    lines.append("# ================================")
    lines.append("")
    lines.append("")

    for index, actor in enumerate(actors):
        target_name = actor["identifier"].lower()
        actor_source_path = f"${{CMAKE_CURRENT_LIST_DIR}}/src/{actor['name'].lower()}.c"
        lines.append(f"configure_app({target_name} {actor_source_path})")

    lines.append("")
    lines.append("message(STATUS \"Configured ${PROJECT_NAME} with ${EXTERNAL_LIB_DIR}\")")
    write_file(out_dir.parent / "CMakeLists.txt", "\n".join(lines))
#    return "\n".join(lines)

__all__ = ["generate_cmake"]
