#pragma once

// Player collision: standing box, slide along solid, and unstick when the start pose overlaps.
// Query helpers are found by ADL on the tree type passed to slide_move_solid.

#include <geom/aabb.h> // lesson 03

#include <glm/glm.hpp>

// Player body: 5 ft 9 in tall, eyes 4.5 in below the top. XY half-width matches wall probe.
struct Player_body
{
  static constexpr float camera_radius_m    = 0.25f;
  static constexpr float player_below_eye_m = 1.6383f;
  static constexpr float player_above_eye_m = 0.1143f;
};

qt::Aabb player_standing_aabb(const glm::vec3& eye);

// Slide `from` toward `wanted` without entering solid. If the standing box already overlaps
// (Earth can leave the camera there), move it to a nearby free pose first, preferring a lift.
template <typename Tree>
glm::vec3 slide_move_solid(const Tree& tree, const glm::vec3& from, const glm::vec3& wanted, float radius);

#include "view_collide.inl"
