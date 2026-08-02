#!/usr/bin/env python3
"""Reject incomplete or contaminated Python release artifacts."""

from __future__ import annotations

import argparse
import tarfile
import zipfile
from pathlib import Path, PurePosixPath


REQUIRED_SDIST_SUFFIXES = {
    "CMakeLists.txt",
    "LICENSE",
    "NOTICE",
    "README.md",
    "pyproject.toml",
    "include/varsculpt/binning.hpp",
    "src/binning.cpp",
    "python-package/CMakeLists.txt",
    "python-package/varsculpt/__init__.py",
    "python-package/varsculpt/cpp/c_api_binning.cc",
}
FORBIDDEN_SDIST_PARTS = {
    ".git",
    ".github",
    ".pytest_cache",
    "__pycache__",
    "varsculpt_env",
    "benchmarks",
    "benchmark-results",
    "build",
    "dist",
    "old",
    "pruebas",
    "r-package",
    "varsculpt.Rcheck",
    "tools",
}
FORBIDDEN_SUFFIXES = {".o", ".obj", ".pyc", ".pyd", ".so"}


def validate_sdist(path: Path) -> None:
    with tarfile.open(path, "r:gz") as archive:
        names = [PurePosixPath(name) for name in archive.getnames()]
    relative = [PurePosixPath(*name.parts[1:]) for name in names if len(name.parts) > 1]
    available = {str(name) for name in relative}
    missing = sorted(REQUIRED_SDIST_SUFFIXES - available)
    if missing:
        raise SystemExit(f"sdist incompleto; faltan: {', '.join(missing)}")
    contaminated = sorted(
        str(name) for name in relative
        if FORBIDDEN_SDIST_PARTS.intersection(name.parts)
        or name.suffix.lower() in FORBIDDEN_SUFFIXES
    )
    if contaminated:
        raise SystemExit("sdist contaminado:\n" + "\n".join(contaminated[:30]))


def validate_wheel(path: Path) -> None:
    with zipfile.ZipFile(path) as archive:
        names = [PurePosixPath(name) for name in archive.namelist()]
    forbidden = sorted(
        str(name) for name in names
        if "cpp" in name.parts
        or name.suffix.lower() in {".cc", ".cpp", ".hpp", ".a"}
        or name.name.startswith("libvarsculpt")
    )
    if forbidden:
        raise SystemExit("wheel contiene fuentes/librerías auxiliares:\n" +
                         "\n".join(forbidden))
    legal_files = {
        name.name for name in names
        if name.parent.name == "licenses"
    }
    missing_legal = {"LICENSE", "NOTICE"} - legal_files
    if missing_legal:
        raise SystemExit(
            "wheel sin archivos legales: " + ", ".join(sorted(missing_legal))
        )
    if not any(name.name.startswith("_varsculpt") for name in names):
        raise SystemExit("wheel sin extensión nativa _varsculpt")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--sdist", type=Path, required=True)
    parser.add_argument("--wheel", type=Path, action="append", required=True)
    args = parser.parse_args()
    validate_sdist(args.sdist)
    for wheel in args.wheel:
        validate_wheel(wheel)
    print(f"Validated 1 sdist and {len(args.wheel)} wheel(s)")


if __name__ == "__main__":
    main()
