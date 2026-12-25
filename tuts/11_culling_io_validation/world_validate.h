#pragma once

// Sealed-level and illegal-geometry checks (lesson 11). Pure CPU: no WebGPU.
//
// Sealed: empty space must not reach outside the world's hull. Sample points just outside the polygon
// AABB; any that classify as empty are a leak, and the message names the point.
//
// Illegal: a front face cannot bound empty space on both sides. A point a few centimetres behind a
// leaf polygon must be solid; a point in front must be empty.

#include <bsp/leaf_tree.h> // lesson 05

#include <glm/glm.hpp>

#include <string>

struct World_check
{
  bool        ok{true};
  std::string message; // empty when ok; otherwise a readable location
};

// Points a short step outside [world_min, world_max] must be solid.
World_check validate_world_sealed(const qt::Bsp_leaf_tree& tree, const glm::vec3& world_min, const glm::vec3& world_max);

// Each leaf polygon: front sample empty, back sample solid.
World_check validate_world_faces(const qt::Bsp_leaf_tree& tree);

// Sealed first, then faces. First failure wins.
World_check validate_compiled_world(const qt::Bsp_leaf_tree& tree, const glm::vec3& world_min, const glm::vec3& world_max);
