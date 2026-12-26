#!/usr/bin/env python3
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
text = subprocess.check_output(
    ["git", "-C", str(ROOT), "show", "91e4830^:tuts/03_bsp_node_theory/main.cpp"],
    text=True,
    encoding="utf-8",
    errors="replace",
)
start = text.index("Plane split_plane_(const Split_settings")
# implementations live in the final anonymous namespace before EOF
ns_start = text.rindex("namespace\n{", 0, start)
ns_end = text.rindex("} // namespace")
impl = text[ns_start : ns_end + len("} // namespace")]

header = """// Lesson 03 split-view helpers (partition tint for the debug plane).

#include "geom/partition.h"
#include "geom/plane.h"

#include <geom/mesh.h>
#include <geom/polygon.h>
#include <world/test.h>

#include <glm/glm.hpp>

#include <vector>

"""
# Split_settings and declarations stay in tut03.cpp; move only implementations to .cpp
# Extract from Plane split_plane_ through build_shown_polygons_ closing brace

body_start = impl.index("Plane split_plane_(const Split_settings")
body = impl[body_start:]
# drop trailing namespace close from body - we'll put functions in named namespace

out_h = ROOT / "tuts/03_bsp_node_theory/partition_view.h"
out_cpp = ROOT / "tuts/03_bsp_node_theory/partition_view.cpp"

out_h.write_text(
    """#pragma once

#include "geom/partition.h"
#include "geom/plane.h"

#include <geom/polygon.h>

#include <vector>

struct Split_settings
{
  bool  enabled           = true;
  bool  use_polygon_plane = false;
  int   polygon_index     = 0;
  int   axis              = 0;
  float offset            = 3.0f;
  bool  flip              = false;
};

Plane split_plane(const Split_settings& settings, const std::vector<Convex_polygon>& world);

std::vector<Convex_polygon> build_shown_polygons(const Split_settings& settings,
                                                 const std::vector<Convex_polygon>& world,
                                                 Polygon_partition& partition_out);
""",
    encoding="utf-8",
    newline="\n",
)

# Rename functions: remove trailing underscore for public API
body = body.replace("split_plane_", "split_plane")
body = body.replace("build_shown_polygons_", "build_shown_polygons")
# Remove anonymous namespace wrapper from body
body = body.split("} // namespace")[0].strip()

out_cpp.write_text(header + body + "\n", encoding="utf-8", newline="\n")
print("wrote partition_view.h/cpp")