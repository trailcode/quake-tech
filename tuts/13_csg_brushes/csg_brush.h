#pragma once

// Quake-style convex brush: intersection of half-spaces with an owned solid-node BSP tree (lesson 13).
// Face normals point into empty. Bake any transform into face vertices before compiling the tree.

#include <bsp/compile_node.h> // lesson 04
#include <geom/polygon.h> // lesson 02

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

// Optional per-face attributes carried into CSG results (source brush index, face index on that brush).
struct Csg_face_attr
{
  int32_t brush_id{-1};
  int32_t face_id{-1};
};

struct Csg_brush
{
  glm::mat4                   transform{1.0f}; // applied once when rebuilding; faces store world space
  glm::vec3                   bounds_min{0.0f};
  glm::vec3                   bounds_max{0.0f};
  std::vector<qt::Convex_polygon> faces; // world-space after bake; outward / into empty
  std::vector<Csg_face_attr>  face_attr;
  qt::Bsp_tree                    tree;
};

// Axis-aligned box brush. `transform` is baked into faces before the tree is built.
Csg_brush csg_brush_box(const glm::vec3& min, const glm::vec3& max, const glm::mat4& transform = glm::mat4(1.0f),
                        int32_t brush_id = -1);

// Convex brush from an already-authored face list (e.g. csg_shape faces). Transform is baked first.
Csg_brush csg_brush_from_faces(std::vector<qt::Convex_polygon> faces, const glm::mat4& transform = glm::mat4(1.0f),
                               int32_t brush_id = -1);

// Bake `brush.transform` into faces, recompute bounds, compile `brush.tree`. Clears the transform to identity.
void csg_brush_rebuild(Csg_brush& brush);

// Deep copy of a solid-node tree so a brush can be reused after clipping consumes polygons elsewhere.
qt::Bsp_tree csg_copy_tree(const qt::Bsp_tree& tree);

// True when the two AABBs overlap (inclusive, with plane epsilon slack).
bool csg_bounds_overlap(const glm::vec3& a_min, const glm::vec3& a_max, const glm::vec3& b_min, const glm::vec3& b_max);
