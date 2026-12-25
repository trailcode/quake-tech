#!/usr/bin/env python3
"""Drop duplicate lesson world_test copies; use quake-tech-lib world/test (lesson 02+)."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LESSONS = [
    "03_bsp_node_theory",
    "04_bsp_node_compiler",
    "05_bsp_leaf_theory",
    "06_bsp_leaf_compiler",
    "07_portal_generation",
    "08_portal_clipping",
    "09_pvs_theory",
]


def main() -> None:
    for lesson in LESSONS:
        for name in ("world_test.h", "world_test.cpp"):
            path = ROOT / "tuts" / lesson / name
            if path.exists():
                path.unlink()
                print("deleted", path.relative_to(ROOT))

    for lesson in LESSONS:
        folder = ROOT / "tuts" / lesson
        for path in folder.rglob("*"):
            if path.suffix not in (".cpp", ".h"):
                continue
            text = path.read_text(encoding="utf-8")
            if '#include "world_test.h"' not in text:
                continue
            text = text.replace(
                '#include "world_test.h"',
                "#include <world/test.h> // lesson 02",
            )
            path.write_text(text, encoding="utf-8", newline="\n")
            print("include", path.relative_to(ROOT))


if __name__ == "__main__":
    main()