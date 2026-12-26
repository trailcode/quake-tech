#pragma once

// Convex solid shapes for the lesson-12 CSG viewer. Each shape is a closed set of faces whose
// normals point into empty (out of the solid). Fitted into an AABB. Pure CPU.

#include <geom/aabb.h> // lesson 03
#include <geom/polygon.h> // lesson 02

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

enum class Csg_shape : uint8_t
{
  Box,
  Sphere,
  Cone,
  Tetrahedron, // regular tetrahedron ("3D triangle")
  Cylinder,
};

// Tessellation for curved shapes. Sphere uses a subdivided icosahedron; cone and cylinder use this
// many sides around the axis.
constexpr int c_csg_shape_segments     = 48;
constexpr int c_csg_sphere_subdivs     = 2; // icosahedron -> 80 * 4^subdivs triangles

// Faces of `shape` fitted inside `bounds` (axis-aligned). Empty if the box has non-positive size.
std::vector<qt::Convex_polygon> csg_shape_faces(Csg_shape shape, const qt::Aabb& bounds);
