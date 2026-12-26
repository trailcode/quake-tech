#pragma once

// Hand-derived CSG fixtures for two overlapping boxes (lesson 12). Phase 13's clipper must match
// these fragment lists, volumes, and surface areas. Pure CPU.

#include <csg/bool.h> // lesson 12
#include <geom/aabb.h> // lesson 03
#include <geom/polygon.h> // lesson 02

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

enum class Csg_brush_id : uint8_t
{
  A,
  B,
};

// One surviving face piece. `flipped` is true when difference inverted a B fragment.
struct Csg_fragment
{
  Csg_brush_id   source{Csg_brush_id::A};
  int            face{0}; // 0:-X 1:+X 2:-Y 3:+Y 4:-Z 5:+Z on the source box
  bool           flipped{false};
  qt::Convex_polygon polygon;
};

// Axis-aligned CSG box. Same layout as qt::Aabb.
using Csg_box = qt::Aabb;

// Six outward quads, face order -X +X -Y +Y -Z +Z.
std::vector<qt::Convex_polygon> csg_box_faces(const Csg_box& box);

bool csg_point_in_box(const Csg_box& box, const glm::vec3& p);

// Corner overlap, no coplanar faces: A [0,2]^3, B [1,3]^3.
Csg_box csg_fixture_corner_a();
Csg_box csg_fixture_corner_b();

// Aligned overlap with same-facing coplanar sides: A [0,2]^3, B [1,3] x [0,2] x [0,2].
Csg_box csg_fixture_aligned_a();
Csg_box csg_fixture_aligned_b();

// Touching, no volume overlap: A [0,1]^3, B [1,2] x [0,1] x [0,1]. Opposite-facing shared wall.
Csg_box csg_fixture_touch_a();
Csg_box csg_fixture_touch_b();

std::vector<Csg_fragment> csg_fixture_fragments(const Csg_box& a, const Csg_box& b, qt::Csg_op op);

// Lesson 12 operations on a known fixture pair. Each call evaluates the boolean rules, then returns
// the surviving fragments. Unknown pairs return an empty list.
std::vector<Csg_fragment> csg_apply(qt::Csg_op op, const Csg_box& a, const Csg_box& b);
std::vector<Csg_fragment> csg_union(const Csg_box& a, const Csg_box& b);
std::vector<Csg_fragment> csg_intersection(const Csg_box& a, const Csg_box& b);
std::vector<Csg_fragment> csg_difference(const Csg_box& a, const Csg_box& b);

// Axis-aligned inclusion-exclusion volumes (independent of the fragment lists).
float csg_box_volume(const Csg_box& box);
float csg_overlap_volume(const Csg_box& a, const Csg_box& b);
float csg_result_volume(const Csg_box& a, const Csg_box& b, qt::Csg_op op);

float csg_fragments_area(const std::vector<Csg_fragment>& fragments);

// Closed-mesh volume from the divergence theorem (independent of inclusion-exclusion).
float csg_fragments_volume(const std::vector<Csg_fragment>& fragments);
