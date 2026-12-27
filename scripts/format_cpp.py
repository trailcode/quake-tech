#!/usr/bin/env python3
"""Run clang-format on C/C++ under src/, tests/, tuts/, and quake-tech-lib/.

Style comes from the repo-root .clang-format (clang-format walks up to find it).

Usage (from repo root):
  python scripts/format_cpp.py
  python scripts/format_cpp.py src/main.cpp quake-tech-lib/include/geom/polygon.h
  python scripts/format_cpp.py tuts/05_bsp_leaf_compiler/tut05.cpp

With no paths, formats every *.cpp, *.h, *.hpp, and *.inl in those trees.
Pass paths to format only the files you touched.

Requires clang-format on PATH or at the default LLVM install on Windows.
"""

from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
from pathlib import Path

CPP_SUFFIXES = {".cpp", ".h", ".hpp", ".inl"}
SOURCE_TREES = ("src", "tests", "tuts", "quake-tech-lib")
WINDOWS_LLVM = Path(r"C:\Program Files\LLVM\bin\clang-format.exe")


def repo_root() -> Path:
    return Path(__file__).resolve().parent.parent


def find_clang_format() -> Path:
    if sys.platform == "win32" and WINDOWS_LLVM.is_file():
        return WINDOWS_LLVM
    found = shutil.which("clang-format")
    if found:
        return Path(found)
    raise SystemExit(
        "clang-format not found. Install LLVM and add clang-format to PATH, "
        f"or on Windows install to {WINDOWS_LLVM.parent}."
    )


def is_cpp_source(path: Path) -> bool:
    return path.is_file() and path.suffix.lower() in CPP_SUFFIXES


def collect_all(root: Path) -> list[Path]:
    out: list[Path] = []
    for name in SOURCE_TREES:
        tree = root / name
        if not tree.is_dir():
            continue
        for path in tree.rglob("*"):
            if is_cpp_source(path):
                out.append(path)
    return sorted(out)


def collect_paths(root: Path, args: list[str]) -> list[Path]:
    out: list[Path] = []
    for raw in args:
        path = Path(raw)
        if not path.is_absolute():
            path = root / path
        path = path.resolve()
        if not path.exists():
            raise SystemExit(f"Not found: {path}")
        if path.is_dir():
            for child in path.rglob("*"):
                if is_cpp_source(child):
                    out.append(child)
            continue
        if not is_cpp_source(path):
            raise SystemExit(f"Not a C/C++ source file: {path}")
        try:
            path.relative_to(root.resolve())
        except ValueError as exc:
            raise SystemExit(f"Path must be under the repo: {path}") from exc
        out.append(path)
    return sorted(set(out))


def run_clang_format(clang: Path, files: list[Path]) -> None:
    for path in files:
        result = subprocess.run(
            [str(clang), "-i", str(path)],
            capture_output=True,
            text=True,
        )
        if result.returncode != 0:
            err = result.stderr.strip() or result.stdout.strip() or f"exit {result.returncode}"
            raise SystemExit(f"clang-format failed on {path}: {err}")


def main() -> int:
    parser = argparse.ArgumentParser(description="clang-format C/C++ sources in this repo.")
    parser.add_argument(
        "paths",
        nargs="*",
        help="Files or directories to format (default: all sources under src/, tests/, tuts/, quake-tech-lib/)",
    )
    args = parser.parse_args()

    root = repo_root()
    style_file = root / ".clang-format"
    if not style_file.is_file():
        raise SystemExit(f"Missing {style_file}")

    clang = find_clang_format()
    try:
        ver = subprocess.run([str(clang), "--version"], capture_output=True, text=True, check=True)
    except (OSError, subprocess.CalledProcessError) as exc:
        raise SystemExit(f"clang-format not runnable: {exc}") from exc

    files = collect_paths(root, args.paths) if args.paths else collect_all(root)
    if not files:
        print("No C/C++ sources to format.")
        return 0

    print(f"Formatting {len(files)} file(s) with {clang} ...")
    if ver.stdout:
        print(ver.stdout.strip().splitlines()[0])

    run_clang_format(clang, files)
    for path in files:
        try:
            print(path.resolve().relative_to(root.resolve()).as_posix())
        except ValueError:
            print(path)
    print("Done.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())