#pragma once

#include <geom/polygon.h> // lesson 02

#include <vector>

// Hardcoded two-room test world. Every face bounds empty space on its front and solid space on its
// back (Quake solid-leaf input). Rooms are cavities joined by a thick shared wall with a doorway
// tunnel; there are no zero-thickness double-sided walls. Units are meters.
//
//   Room A empty:  x 0..6,           y 0..6, z 0..3
//   Shared wall:   x 6..6.25 (solid except the doorway tunnel)
//   Room B empty:  x 6.25..12.25,    y 0..6, z 0..3
//   Doorway empty: x 6..6.25, y 2.5..3.5, z 0..2.2
//
// Lesson 04 adds two solid pillars in room B. They are closed boxes yawed about Z (not axis-aligned)
// so compiling must split room faces for real.
//
// Normals always point into empty space.

namespace qt
{

std::vector<Convex_polygon> build_test_world();

// The same two rooms and doorway as build_test_world, without the pillars in room B.
std::vector<Convex_polygon> build_two_room_doorway_world();

// Four peripheral rooms around a central hub. Each room has exactly one doorway into the hub
// (lessons 09-10 PVS demo: opposite rooms are occluded from each other).
//
//   Hub empty:   x 6..10,  y 6..10,  z 0..3
//   West room:   x 0..5.75, y 6..10
//   East room:   x 10.25..16, y 6..10
//   South room:  x 6..10,  y 0..5.75
//   North room:  x 6..10,  y 10.25..16
//   Doorways: 1 m wide, 2.2 m tall, through the 0.25 m walls into the hub (offsets so opposite
//   rooms do not share a straight sightline).
std::vector<Convex_polygon> build_four_room_hub_world();

// Shared wall thickness (meters).
constexpr float c_wall_thickness_m = 0.25f;

// Oriented solid pillars in room B (local half-extents, yaw about Z in radians). Tests use these for
// point-in-solid oracles.
struct Test_pillar
{
  glm::vec3 center;
  glm::vec3 half_extents; // local X, Y, Z
  float     yaw_rad;
};

constexpr Test_pillar c_test_pillars[2] = {
    {{8.5f, 1.8f, 1.5f}, {0.35f, 1.10f, 1.10f}, 0.6981317f},  // ~40 deg
    {{10.2f, 4.0f, 1.5f}, {0.35f, 1.00f, 1.10f}, -0.8726646f}, // ~-50 deg
};

} // namespace qt
