"""Windows: where the tools the scripts start live, so they run from any shell.

The build lives in MSYS2 (docs/windows-build.md); git usually comes from Git for Windows. No one shell has both
on PATH: PowerShell and Git Bash lack make, gcc and pkg-config, and MSYS2's own shell lacks git. A script that
starts those programs calls `add_tool_dirs()` first; on other platforms it does nothing. Used by tools/oww.py,
tools/lint.py and tools/engine_boundary_audit.py.
"""

from __future__ import annotations

import os
import shutil
from pathlib import Path

# MSYS2 environment -> its folder below the MSYS2 root. CI and the releases build in MINGW64.
MSYS_PREFIX = {"MINGW64": "mingw64", "UCRT64": "ucrt64", "CLANG64": "clang64"}


def msys_root() -> Path | None:
    """The MSYS2 install: $MSYS2_ROOT, else the installer's and Chocolatey's default folders."""
    for value in (os.environ.get("MSYS2_ROOT"), r"C:\msys64", r"C:\tools\msys64"):
        if value and (Path(value) / "usr" / "bin" / "bash.exe").exists():
            return Path(value)
    return None


def msys_system() -> str:
    value = os.environ.get("MSYSTEM", "")
    return value if value in MSYS_PREFIX else "MINGW64"


def msys_bin() -> Path | None:
    """The folder holding gcc, pkg-config and the DLLs the built programs load (SDL2, zlib, ...)."""
    root = msys_root()
    return root / MSYS_PREFIX[msys_system()] / "bin" if root else None


def git_dir() -> Path | None:
    for base in (os.environ.get("ProgramFiles"), os.environ.get("ProgramW6432"),
                 os.path.join(os.environ.get("LOCALAPPDATA", ""), "Programs")):
        if base and (Path(base) / "Git" / "cmd" / "git.exe").exists():
            return Path(base) / "Git" / "cmd"
    return None


def add_tool_dirs() -> None:
    """Give PATH what it lacks: MSYS2's compiler folder when there is no gcc, Git for Windows when there is no git."""
    if os.name != "nt":
        return
    path = os.environ.get("PATH", "")
    if not shutil.which("gcc") and msys_bin():
        # In front: gcc's cc1.exe loads its DLLs through PATH, and Git Bash's own mingw64\bin holds other builds of
        # them (with it first, every compile exits 1 without a word).
        path = os.pathsep.join([str(msys_bin()), path])
    if not shutil.which("git") and git_dir():
        path = os.pathsep.join([path, str(git_dir())])
    os.environ["PATH"] = path
