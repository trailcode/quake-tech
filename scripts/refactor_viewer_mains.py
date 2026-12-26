#!/usr/bin/env python3
"""Point tutorial mains and src/main.cpp at hal/wgpu_app and view/viewer_glue."""
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

REPLACEMENTS = [
    ("g_surface_config", "hal::viewer_platform().surface_config"),
    ("g_surface_width", "hal::viewer_platform().surface_width"),
    ("g_surface_height", "hal::viewer_platform().surface_height"),
    ("g_instance", "hal::viewer_platform().instance"),
    ("g_device", "hal::viewer_platform().device"),
    ("g_surface", "hal::viewer_platform().surface"),
    ("g_queue", "hal::viewer_platform().queue"),
    ("resize_surface_(", "hal::viewer_resize_surface("),
    ("polygons_in_order_(", "view::polygons_in_bsp_order("),
    ("append_mesh_(", "view::append_mesh("),
    ("tint_highlight_(", "view::tint_bsp_node_highlight("),
    ("slide_move_(", "view::slide_move_solid("),
    ("player_aabb_(", "view::player_standing_aabb("),
    ("load_viewer_prefs_(", "view::load_viewer_prefs("),
    ("save_viewer_prefs_(", "view::save_viewer_prefs("),
    ("exe_directory_(", "hal::viewer_exe_directory("),
    ("c_camera_radius_m", "view::Player_body::camera_radius_m"),
    ("c_player_below_eye_m", "view::Player_body::player_below_eye_m"),
    ("c_player_above_eye_m", "view::Player_body::player_above_eye_m"),
]

FORWARD_DROP = re.compile(
    r"^void\s+glfw_error_callback_\("
    r"|^void\s+resize_surface_\("
    r"|^bool\s+init_wgpu_\("
    r"|^WGPUSurface\s+create_wgpu_surface_\("
    r"|^std::filesystem::path\s+exe_directory_\("
    r"|^std::vector<Convex_polygon>\s+polygons_in_order_\("
    r"|^glm::vec3\s+slide_move_\("
    r"|^void\s+player_aabb_\("
    r"|^void\s+tint_highlight_\("
    r"|^void\s+append_mesh_\("
    r"|^bool\s+load_viewer_prefs_\("
    r"|^bool\s+save_viewer_prefs_\("
)


def strip_platform_tail(text: str) -> str:
    main_end = text.rfind("return 0;")
    if main_end == -1:
        return text
    main_end = text.find("\n}", main_end)
    if main_end == -1:
        return text
    tail_start = text.find("#ifndef __EMSCRIPTEN__\n#if defined(__linux__)", main_end)
    if tail_start == -1:
        return text
    return text[:tail_start].rstrip() + "\n"


def strip_wgpu_globals(text: str) -> str:
    return re.sub(
        r"WGPUInstance\s+g_instance\s*=.*?int\s+g_surface_height\s*=\s*800;\n",
        "",
        text,
        count=1,
        flags=re.DOTALL,
    )


def strip_forward_decls(text: str) -> str:
    lines = text.splitlines(keepends=True)
    out: list[str] = []
    for line in lines:
        core = line.strip()
        if FORWARD_DROP.search(core):
            continue
        out.append(line)
    return "".join(out)


def remove_viewer_prefs_struct(text: str) -> str:
    pat = re.compile(
        r"\n// Viewer checkboxes.*?\nstruct Viewer_prefs\n\{.*?\n\};\n",
        re.DOTALL,
    )
    return pat.sub("\n", text, count=1)


def add_includes(text: str) -> str:
    if "<hal/wgpu_app.h>" in text:
        return text
    if '#include "renderer.h"' in text:
        idx = text.index('#include "renderer.h"') + len('#include "renderer.h"')
    else:
        idx = 0
    ins = '\n#include <hal/wgpu_app.h>\n#include <view/viewer_glue.h>\n'
    return text[:idx] + ins + text[idx:]


def refactor_main(path: Path) -> bool:
    text = path.read_text(encoding="utf-8")
    orig = text
    if "01_scaffold" in path.as_posix():
        return False

    text = add_includes(text)
    text = remove_viewer_prefs_struct(text)
    text = strip_wgpu_globals(text)
    text = strip_forward_decls(text)
    text = strip_platform_tail(text)

    title = "quake-tech" if path.parent.name == "src" else "pvs"
    startup_pat = re.compile(
        r"  glfwSetErrorCallback\(glfw_error_callback_\);\n.*?"
        r"    font = io\.Fonts->AddFontDefaultVector\(\);\n  \}\n\n",
        re.DOTALL,
    )
    startup_new = (
        f'  if (!hal::viewer_startup(argc, argv, "{title}"))\n'
        "    return 1;\n\n"
        "  GLFWwindow* const window = hal::viewer_platform().window;\n\n"
    )
    text, n = startup_pat.subn(startup_new, text, count=1)

    for old, new in REPLACEMENTS:
        text = text.replace(old, new)

    text = re.sub(r"\bViewer_prefs\b", "view::Viewer_prefs", text)
    text = text.replace("view::view::", "view::")

    old_shutdown = (
        "  ImGui_ImplWGPU_Shutdown();\n"
        "  ImGui_ImplGlfw_Shutdown();\n"
        "  ImGui::DestroyContext();\n\n"
        "  wgpuSurfaceUnconfigure(hal::viewer_platform().surface);\n"
        "  wgpuSurfaceRelease(hal::viewer_platform().surface);\n"
        "  wgpuQueueRelease(hal::viewer_platform().queue);\n"
        "  wgpuDeviceRelease(hal::viewer_platform().device);\n"
        "  wgpuInstanceRelease(hal::viewer_platform().instance);\n\n"
        "  glfwDestroyWindow(window);\n"
        "  glfwTerminate();\n"
    )
    if old_shutdown in text:
        text = text.replace(old_shutdown, "  hal::viewer_shutdown();\n")

    if text != orig:
        path.write_text(text, encoding="utf-8", newline="\n")
        return True
    return False


def main() -> int:
    paths = list((ROOT / "tuts").glob("*/tut*.cpp"))
    paths.append(ROOT / "src/main.cpp")
    changed = 0
    for p in sorted(paths):
        if refactor_main(p):
            print("updated", p.relative_to(ROOT), "startup" if True else "")
            changed += 1
    print("done", changed, "files")
    return 0


if __name__ == "__main__":
    sys.exit(main())