from __future__ import annotations
import os
import subprocess
import glob
from typing import Dict, List
from ..common import IDL_PAYLOAD_TYPE
from .shared import write_file
from pathlib import Path

def generate_dds_types(
    app_target_arch: str,
    idl_filename: str,
    idl_dir: Path,
    project_dir: Path,
    ):
    idlc_path = f"{project_dir}/deps/cyclonedds/x86_64/bin/idlc"
    dds_include_path = f"{project_dir}/deps/cyclonedds/{app_target_arch}/include"
    flow_msg_path = f"{project_dir}/src/flow/adapter/cyclonedds"
    
    if not os.path.exists(idlc_path):
        raise FileNotFoundError(f"Cyclone DDS IDL compiler (idlc) not found at {idlc_path}")

    # Setup directories (Equivalent to set(APP_IDL_DIR ...))
    # Using Path(__file__) to mimic CMAKE_CURRENT_LIST_DIR
#    current_dir = Path(__file__).parent.absolute()
#    idl_dir = current_dir / "idl"
    
    # File discovery
    idl_files = glob.glob(str(idl_dir / "**" / "*.idl"), recursive=True)

    generated_c_files = []
    generated_h_files = []

    # Process files
    for idl_path_str in idl_files:
        idl_path = Path(idl_path_str)
        idl_name = idl_path.stem  
        
        gen_c = idl_dir / f"{idl_name}.c"
        gen_h = idl_dir / f"{idl_name}.h"

        print(f"-- Generating DDS types for {idl_name}")

        idl_dir.mkdir(parents=True, exist_ok=True)

        command = [
            idlc_path,
            "-l", "c",
            "-I", f"{flow_msg_path}",
            str(idl_path),
            "-o", str(idl_dir)
        ]

        try:
            subprocess.run(command, check=True)
            generated_c_files.append(str(gen_c))
            generated_h_files.append(str(gen_h))
        except subprocess.CalledProcessError as e:
            print(f"Error generating types for {idl_name}: {e}")
            exit(1)

    return generated_c_files, generated_h_files
