"""Pipeline step that configures, builds, and installs the OCORA application."""

from __future__ import annotations

import shutil
import subprocess
from pathlib import Path
from typing import Sequence


def _run_command(command: Sequence[str], cwd: Path) -> None:
    completed = subprocess.run(command, cwd=str(cwd), check=False)
    if completed.returncode != 0:
        joined = " ".join(command)
        raise SystemExit(f"Command '{joined}' failed with exit code {completed.returncode}")


def build_application(
    source_dir: Path,
    build_dir: Path,
    install_dir: Path,
    lib_ocorapi_dir: Path,
    lib_cyclonedds_dir: Path,
    build_type: str = "Debug",
    clean: bool = True,
) -> None:
    """Configure and build the OCORA application along with its dependencies."""
    build_dir = build_dir.resolve()
    install_dir = install_dir.resolve()
    lib_ocorapi_dir = lib_ocorapi_dir.resolve()
    lib_cyclonedds_dir = lib_cyclonedds_dir.resolve()

    if clean:
        for path in (build_dir, install_dir):
            if path.exists():
                shutil.rmtree(path)

    build_dir.mkdir(parents=True, exist_ok=True)
    install_dir.mkdir(parents=True, exist_ok=True)

    configure_cmd = [
        "cmake",
        f"-DCMAKE_INSTALL_PREFIX={install_dir}",
        f"-DLIB_OCORAPI_DIR={lib_ocorapi_dir}"
        f"-DLIB_CYCLONEDDS_DIR={lib_cyclonedds_dir}",
#        f"-DCMAKE_C_FLAGS=\"-D{}\""
        f"-DCMAKE_BUILD_TYPE={build_type}",
        str(source_dir.resolve()),
    ]
    _run_command(configure_cmd, build_dir)
    _run_command(["make"], build_dir)
    _run_command(["make", "install"], build_dir)
