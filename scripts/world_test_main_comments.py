#!/usr/bin/env python3
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

REPLACEMENTS = [
    (
        "tuts/02_camera_polygons/tut02.cpp",
        "  // Hardcoded test world, built and uploaded once (see world_test.h).\n"
        "  const std::vector<Convex_polygon> world          = build_test_world();",
        "  // `build_test_world()` from lesson 02 (this lesson's `world_test`).\n"
        "  const std::vector<Convex_polygon> world = build_test_world();",
    ),
    (
        "tuts/03_bsp_node_theory/tut03.cpp",
        "  // Hardcoded test world (see world_test.h). The split view re-uploads a partitioned, tinted copy when its settings change.\n"
        "  const std::vector<Convex_polygon> world = build_test_world();",
        "  // `build_test_world()` from lesson 02 (<world/test.h>). Split view re-uploads a partitioned, tinted copy when settings change.\n"
        "  const std::vector<Convex_polygon> world = build_test_world();",
    ),
    (
        "tuts/04_bsp_node_compiler/tut04.cpp",
        "  // Hardcoded test world (see world_test.h), compiled into a solid node BSP tree. The mesh holds either the\n"
        "  // world as written or the tree's polygons in back-to-front order for the current eye position.\n"
        "  const std::vector<Convex_polygon> world = build_test_world();",
        "  // `build_test_world()` from lesson 02 (<world/test.h>). Compiled into a solid node BSP tree; mesh is the world or polygons in painter's order.\n"
        "  const std::vector<Convex_polygon> world = build_test_world();",
    ),
    (
        "tuts/05_bsp_leaf_theory/tut05.cpp",
        "  // Hardcoded test world (see world_test.h), compiled into a solid node BSP tree. The mesh holds either the\n"
        "  // world as written or the tree's polygons in back-to-front order for the current eye position.\n"
        "  const std::vector<Convex_polygon> world = build_test_world();",
        "  // `build_test_world()` from lesson 02 (<world/test.h>). Compiled into a solid node BSP tree; mesh is the world or polygons in painter's order.\n"
        "  const std::vector<Convex_polygon> world = build_test_world();",
    ),
]

HUB_OLD = (
    "  // Hardcoded test world (see world_test.h), compiled twice from the same polygons: the solid node tree (lesson 04,\n"
    "  // the oracle and the painter's order) and the solid leaf tree (lesson 06), drawn through a placeholder PVS.\n"
    "  const std::vector<Convex_polygon> world = build_four_room_hub_world();"
)
HUB_NEW = (
    "  // `build_four_room_hub_world()` from lesson 09 (<world/test.h>). Node tree (lesson 04) and leaf tree (lesson 06); placeholder PVS.\n"
    "  const std::vector<Convex_polygon> world = build_four_room_hub_world();"
)

TWO_TREE_OLD = (
    "  // Hardcoded test world (see world_test.h), compiled twice from the same polygons: the solid node tree (lesson 04,\n"
    "  // the oracle and the painter's order) and the solid leaf tree (lesson 06), drawn through a placeholder PVS.\n"
    "  const std::vector<Convex_polygon> world = build_test_world();"
)
TWO_TREE_NEW = (
    "  // `build_test_world()` from lesson 02 (<world/test.h>). Node tree (lesson 04) and leaf tree (lesson 06); placeholder PVS.\n"
    "  const std::vector<Convex_polygon> world = build_test_world();"
)

LEAF_OLD = (
    "  // Hardcoded test world (see world_test.h), compiled twice from the same polygons: the solid node tree (lesson 04,\n"
    "  // the oracle and the painter's order) and the solid leaf tree (lesson 06, drawn by default).\n"
    "  const std::vector<Convex_polygon> world = build_test_world();"
)
LEAF_NEW = (
    "  // `build_test_world()` from lesson 02 (<world/test.h>). Node tree (lesson 04) and leaf tree (lesson 06, drawn by default).\n"
    "  const std::vector<Convex_polygon> world = build_test_world();"
)


def main() -> None:
    for rel, old, new in REPLACEMENTS:
        path = ROOT / rel
        text = path.read_text(encoding="utf-8")
        if old not in text:
            raise SystemExit(f"missing block in {rel}")
        path.write_text(text.replace(old, new), encoding="utf-8", newline="\n")

    for rel in (
        "tuts/06_bsp_leaf_compiler/tut06.cpp",
        "tuts/07_portal_generation/tut07.cpp",
        "tuts/08_portal_clipping/tut08.cpp",
    ):
        path = ROOT / rel
        old = LEAF_OLD if rel.endswith("06_bsp_leaf_compiler/tut06.cpp") else TWO_TREE_OLD
        new = LEAF_NEW if rel.endswith("06_bsp_leaf_compiler/tut06.cpp") else TWO_TREE_NEW
        text = path.read_text(encoding="utf-8")
        path.write_text(text.replace(old, new), encoding="utf-8", newline="\n")

    for rel in (
        "tuts/09_pvs_theory/tut09.cpp",
        "tuts/10_pvs_calculator/tut10.cpp",
        "tuts/11_culling_io_validation/tut11.cpp",
    ):
        path = ROOT / rel
        text = path.read_text(encoding="utf-8")
        if "build_four_room_hub_world();" in text and HUB_OLD in text:
            text = text.replace(HUB_OLD, HUB_NEW)
        elif rel.endswith("11_culling_io_validation/tut11.cpp"):
            text = text.replace(
                "  // Hardcoded test world (see world_test.h), compiled twice from the same polygons: the solid node tree (lesson 04,\n"
                "  // the oracle and the painter's order) and the solid leaf tree (lesson 06), drawn through a placeholder PVS.\n"
                "  std::vector<Convex_polygon> world = build_four_room_hub_world();",
                "  // `build_four_room_hub_world()` from lesson 09 (<world/test.h>). Node tree (lesson 04) and leaf tree (lesson 06); placeholder PVS.\n"
                "  std::vector<Convex_polygon> world = build_four_room_hub_world();",
            )
        path.write_text(text, encoding="utf-8", newline="\n")
    print("main comments updated")


if __name__ == "__main__":
    main()