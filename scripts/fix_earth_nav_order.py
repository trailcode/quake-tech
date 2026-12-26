#!/usr/bin/env python3
"""Move Google Earth mouse input to after ImGui and route through ui::earth_nav (lesson 02)."""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

MAINS = [
    ROOT / "tuts/04_bsp_node_compiler/tut04.cpp",
    ROOT / "tuts/05_bsp_leaf_theory/tut05.cpp",
    ROOT / "tuts/06_bsp_leaf_compiler/tut06.cpp",
    ROOT / "tuts/07_portal_generation/tut07.cpp",
    ROOT / "tuts/08_portal_clipping/tut08.cpp",
    ROOT / "tuts/09_pvs_theory/tut09.cpp",
    ROOT / "tuts/10_pvs_calculator/tut10.cpp",
    ROOT / "tuts/11_culling_io_validation/tut11.cpp",
    ROOT / "tuts/12_csg_theory/tut12.cpp",
    ROOT / "tuts/13_csg_brushes/tut13.cpp",
    ROOT / "src/main.cpp",
]

EARTH_BLOCK_START = re.compile(r"\n    else if \(!io\.WantCaptureMouse\)\n    \{")
EARTH_BLOCK_END_MARK = "    if (!io.WantTextInput)"

DOUBLE_CLICK = re.compile(
    r"\n    if \(!mouse_captured && !io\.WantCaptureMouse && ImGui::IsMouseDoubleClicked\(ImGuiMouseButton_Left\)\)\n"
    r"    \{[^}]+\}\n",
    re.DOTALL,
)

WS_ZOOM = re.compile(
    r"\n      if \(!mouse_captured\)\n      \{\n"
    r"        const float zoom_dir = \(key_down\(GLFW_KEY_W\) \? 1\.0f : 0\.0f\) - \(key_down\(GLFW_KEY_S\) \? 1\.0f : 0\.0f\);\n"
    r"        if \(zoom_dir != 0\.0f\)\n"
    r"          camera\.zoom_toward\(orbit_pivot, std::exp\(-zoom_dir \* 1\.5f \* io\.DeltaTime\)\);\n"
    r"      \}\n",
)

INSERT_BEFORE_NAV = re.compile(
    r"\n    // Earth navigation feedback:"
)

CAM_UPDATE_BEFORE_IMGUI = re.compile(r"\n    camera\.update\(io\.DeltaTime, cam_input\);\n\n    if \(ImGui::BeginMainMenuBar\(\)\)")


def strip_earth_mouse_block(text: str) -> str:
    m = EARTH_BLOCK_START.search(text)
    if not m:
        return text
    start = m.start()
    idx = text.find(EARTH_BLOCK_END_MARK, m.end())
    if idx < 0:
        raise RuntimeError("earth block without WantTextInput follow-up")
    return text[:start] + "\n" + text[idx:]


def ensure_includes(text: str) -> str:
    if "<ui/earth_nav.h>" in text:
        return text
    m = re.search(r'#include [<"]ui[/_]nav_cursor\.h[>"].*\n', text)
    if not m:
        raise RuntimeError("nav_cursor include not found")
    insert_at = m.end()
    return text[:insert_at] + "#include <ui/earth_nav.h>  // lesson 02\n" + text[insert_at:]


def ensure_earth_state(text: str) -> str:
    if "ui::Earth_nav_state earth" in text:
        return text
    block = re.search(
        r"  glm::vec3 orbit_pivot[^\n]+\n"
        r"  bool\s+orbit_lmb_down[^\n]+\n"
        r"  bool\s+orbit_rmb_down[^\n]+\n"
        r"  bool\s+orbit_lmb_moved[^\n]+\n"
        r"  ImVec2\s+orbit_last_mouse[^\n]+\n",
        text,
    )
    if not block:
        raise RuntimeError("orbit state block not found")
    return text[: block.start()] + "  ui::Earth_nav_state earth;\n\n" + text[block.end() :]


def rename_earth_fields(text: str) -> str:
    for old, new in [
        ("orbit_pivot", "earth.orbit_pivot"),
        ("orbit_lmb_down", "earth.orbit_lmb_down"),
        ("orbit_rmb_down", "earth.orbit_rmb_down"),
        ("orbit_lmb_moved", "earth.orbit_lmb_moved"),
        ("orbit_last_mouse", "earth.orbit_last_mouse"),
    ]:
        text = re.sub(rf"\b{re.escape(old)}\b", new, text)
    return text


def wrap_depth_pick(text: str) -> str:
    if "earth_pick_pivot" in text:
        return text
    m = re.search(r"  auto depth_pick_point_ = \[&\]\(.*?\n  \};\n", text, re.DOTALL)
    if not m:
        raise RuntimeError("depth_pick_point_ lambda not found")
    lam = m.group(0)
    lam = lam.replace("depth_pick_point_", "earth_pick_pivot")
    lam = lam.replace("auto ", "const ui::Earth_pivot_pick_fn ")
    return text[: m.start()] + lam + text[m.end() :]


def insert_after_imgui(text: str) -> str:
    if "earth_nav_after_imgui" in text:
        return text
    insert = (
        "\n    ui::earth_nav_after_imgui(earth, camera, window, view_proj_input, mouse_captured, last_cursor_x,"
        " last_cursor_y,\n"
        "                              earth_pick_pivot);\n"
        "    if (!io.WantTextInput)\n"
        "      ui::earth_nav_keyboard_zoom(earth, camera, io, mouse_captured, key_down(GLFW_KEY_W),"
        " key_down(GLFW_KEY_S));\n"
        "    camera.update(io.DeltaTime, cam_input);\n"
    )
    m = INSERT_BEFORE_NAV.search(text)
    if not m:
        raise RuntimeError("Earth navigation feedback comment not found")
    return text[: m.start()] + insert + text[m.start() :]


def move_camera_update(text: str) -> str:
    return CAM_UPDATE_BEFORE_IMGUI.sub("\n    if (ImGui::BeginMainMenuBar())", text)


def process(path: Path) -> None:
    text = path.read_text(encoding="utf-8")
    if "earth_nav_after_imgui" in text:
        print(f"skip {path.relative_to(ROOT)} (already patched)")
        return
    if "else if (!io.WantCaptureMouse)" not in text:
        print(f"skip {path.relative_to(ROOT)} (no earth block)")
        return
    text = ensure_includes(text)
    text = DOUBLE_CLICK.sub("\n", text)
    text = strip_earth_mouse_block(text)
    text = WS_ZOOM.sub("\n", text)
    text = move_camera_update(text)
    text = ensure_earth_state(text)
    text = wrap_depth_pick(text)
    text = rename_earth_fields(text)
    text = insert_after_imgui(text)
    path.write_text(text, encoding="utf-8", newline="\n")
    print(f"updated {path.relative_to(ROOT)}")


def main() -> int:
    for path in MAINS:
        if not path.is_file():
            print(f"skip missing {path}", file=sys.stderr)
            continue
        process(path)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())