#include "world_test.h"

#include <cassert>
#include <cmath>

namespace
{
// Quad from origin p0 along edges a then b: corners p0, p0+a, p0+a+b, p0+b.
// Its normal is normalize(cross(a, b)). The intended normal is checked against it, so a
// winding mistake fails here instead of as a missing wall on screen.
void add_quad_(std::vector<Convex_polygon>& out, const glm::vec3& p0, const glm::vec3& a, const glm::vec3& b,
               const glm::vec3& intended_normal, const glm::vec3& color)
{
  Convex_polygon poly;
  poly.vertices = {p0, p0 + a, p0 + a + b, p0 + b};
  poly.color    = color;

  const glm::vec3 n = poly.normal();
  assert(glm::dot(n, glm::normalize(intended_normal)) > 0.999f && "Convex_polygon winding disagrees with intended normal");
  out.push_back(poly);
}

// Floor, ceiling, and the three outer walls of an axis-aligned room cavity. The open side (shared
// wall) is omitted; the caller adds the shared-wall strips and doorway frame. Normals face empty.
void add_room_shell_(std::vector<Convex_polygon>& out, float x0, float x1, float y0, float y1, float z0, float z1,
                     float x_full_wall, const glm::vec3& c_floor, const glm::vec3& c_ceil, const glm::vec3& c_wall)
{
  const float dx = x1 - x0;
  const float dy = y1 - y0;
  const float dz = z1 - z0;

  // Floor: normal +Z.
  add_quad_(out, {x0, y0, z0}, {dx, 0, 0}, {0, dy, 0}, {0, 0, 1}, c_floor);
  // Ceiling: normal -Z.
  add_quad_(out, {x0, y0, z1}, {0, dy, 0}, {dx, 0, 0}, {0, 0, -1}, c_ceil);

  // Wall at y = y0: normal +Y.
  add_quad_(out, {x0, y0, z0}, {0, 0, dz}, {dx, 0, 0}, {0, 1, 0}, c_wall);
  // Wall at y = y1: normal -Y.
  add_quad_(out, {x0, y1, z0}, {dx, 0, 0}, {0, 0, dz}, {0, -1, 0}, c_wall);

  // Far wall at x_full_wall (the side without the doorway): normal points into the room.
  if (x_full_wall == x0)
    add_quad_(out, {x0, y0, z0}, {0, dy, 0}, {0, 0, dz}, {1, 0, 0}, c_wall);
  else
    add_quad_(out, {x1, y0, z0}, {0, 0, dz}, {0, dy, 0}, {-1, 0, 0}, c_wall);
}

// Three strips on the room side of the shared wall (left, right, lintel). `x` is the face plane,
// `into_room` is the inward unit normal (+/- X).
void add_shared_wall_strips_(std::vector<Convex_polygon>& out, float x, const glm::vec3& into_room, float y0, float y1,
                             float z0, float z1, float door_y0, float door_y1, float door_z1, const glm::vec3& color)
{
  const float dy_left  = door_y0 - y0;
  const float dy_right = y1 - door_y1;
  const float dy_door  = door_y1 - door_y0;
  const float dz       = z1 - z0;
  const float dz_lint  = z1 - door_z1;

  // Edge along +Y then +Z for a face with normal -X; swap for +X so cross(a,b) matches into_room.
  if (into_room.x < 0.0f)
  {
    add_quad_(out, {x, y0, z0}, {0, 0, dz}, {0, dy_left, 0}, into_room, color);
    add_quad_(out, {x, door_y1, z0}, {0, 0, dz}, {0, dy_right, 0}, into_room, color);
    add_quad_(out, {x, door_y0, door_z1}, {0, 0, dz_lint}, {0, dy_door, 0}, into_room, color);
  }
  else
  {
    add_quad_(out, {x, y0, z0}, {0, dy_left, 0}, {0, 0, dz}, into_room, color);
    add_quad_(out, {x, door_y1, z0}, {0, dy_right, 0}, {0, 0, dz}, into_room, color);
    add_quad_(out, {x, door_y0, door_z1}, {0, dy_door, 0}, {0, 0, dz_lint}, into_room, color);
  }
}

// Doorway tunnel through the shared wall: floor, two jambs, and a soffit. The floor seals the tunnel
// so empty space cannot leak below z = 0 through the opening.
void add_doorway_frame_(std::vector<Convex_polygon>& out, float x0, float x1, float door_y0, float door_y1, float z0,
                        float door_z1, const glm::vec3& color)
{
  const float dx = x1 - x0;
  const float dy = door_y1 - door_y0;
  const float dz = door_z1 - z0;

  // Floor under the doorway: normal +Z into the doorway.
  add_quad_(out, {x0, door_y0, z0}, {dx, 0, 0}, {0, dy, 0}, {0, 0, 1}, color);
  // Left jamb (y = door_y0): normal +Y into the doorway.
  add_quad_(out, {x0, door_y0, z0}, {0, 0, dz}, {dx, 0, 0}, {0, 1, 0}, color);
  // Right jamb (y = door_y1): normal -Y into the doorway.
  add_quad_(out, {x0, door_y1, z0}, {dx, 0, 0}, {0, 0, dz}, {0, -1, 0}, color);
  // Soffit (z = door_z1): normal -Z into the doorway.
  add_quad_(out, {x0, door_y0, door_z1}, {0, dy, 0}, {dx, 0, 0}, {0, 0, -1}, color);
}

// Closed solid box yawed about Z. Normals point into empty (out of the solid).
void add_solid_oriented_box_(std::vector<Convex_polygon>& out, const Test_pillar& pillar, const glm::vec3& color)
{
  const float     c  = std::cos(pillar.yaw_rad);
  const float     s  = std::sin(pillar.yaw_rad);
  const glm::vec3 ex(c, s, 0.0f);   // local +X in world
  const glm::vec3 ey(-s, c, 0.0f);  // local +Y in world
  const glm::vec3 ez(0.0f, 0.0f, 1.0f);
  const glm::vec3 hx = ex * pillar.half_extents.x;
  const glm::vec3 hy = ey * pillar.half_extents.y;
  const glm::vec3 hz = ez * pillar.half_extents.z;
  const glm::vec3 o  = pillar.center;

  // -Z (bottom): normal -ez.
  add_quad_(out, o - hx - hy - hz, 2.0f * hy, 2.0f * hx, -ez, color);
  // +Z (top): normal +ez.
  add_quad_(out, o - hx - hy + hz, 2.0f * hx, 2.0f * hy, ez, color);
  // -Y: normal -ey.
  add_quad_(out, o - hx - hy - hz, 2.0f * hx, 2.0f * hz, -ey, color);
  // +Y: normal +ey.
  add_quad_(out, o - hx + hy - hz, 2.0f * hz, 2.0f * hx, ey, color);
  // -X: normal -ex.
  add_quad_(out, o - hx - hy - hz, 2.0f * hz, 2.0f * hy, -ex, color);
  // +X: normal +ex.
  add_quad_(out, o + hx - hy - hz, 2.0f * hy, 2.0f * hz, ex, color);
}
} // namespace

std::vector<Convex_polygon> build_two_room_doorway_world()
{
  const glm::vec3 c_floor_a(0.55f, 0.50f, 0.42f);
  const glm::vec3 c_ceil_a(0.80f, 0.80f, 0.85f);
  const glm::vec3 c_wall_a(0.70f, 0.35f, 0.30f);
  const glm::vec3 c_floor_b(0.40f, 0.52f, 0.45f);
  const glm::vec3 c_ceil_b(0.75f, 0.85f, 0.80f);
  const glm::vec3 c_wall_b(0.35f, 0.45f, 0.70f);
  const glm::vec3 c_door(0.55f, 0.40f, 0.50f);

  const float t       = c_wall_thickness_m;
  const float x_wall0 = 6.0f;
  const float x_wall1 = 6.0f + t;
  const float x_b1    = 12.0f + t;
  const float y0 = 0.0f, y1 = 6.0f;
  const float z0 = 0.0f, z1 = 3.0f;
  const float door_y0 = 2.5f, door_y1 = 3.5f, door_z1 = 2.2f;

  std::vector<Convex_polygon> polys;
  polys.reserve(20);

  // Room A cavity: open on +X toward the shared wall at x = 6.
  add_room_shell_(polys, 0.0f, x_wall0, y0, y1, z0, z1, 0.0f, c_floor_a, c_ceil_a, c_wall_a);
  add_shared_wall_strips_(polys, x_wall0, {-1, 0, 0}, y0, y1, z0, z1, door_y0, door_y1, door_z1, c_wall_a);

  // Room B cavity: open on -X toward the shared wall at x = 6.25.
  add_room_shell_(polys, x_wall1, x_b1, y0, y1, z0, z1, x_b1, c_floor_b, c_ceil_b, c_wall_b);
  add_shared_wall_strips_(polys, x_wall1, {1, 0, 0}, y0, y1, z0, z1, door_y0, door_y1, door_z1, c_wall_b);

  // Doorway tunnel through the solid wall (jambs + soffit).
  add_doorway_frame_(polys, x_wall0, x_wall1, door_y0, door_y1, z0, door_z1, c_door);

  assert(polys.size() == 20 && "Two-room doorway world must have 20 polygons");
  return polys;
}

std::vector<Convex_polygon> build_test_world()
{
  std::vector<Convex_polygon> polys = build_two_room_doorway_world();
  polys.reserve(32);

  // Two yawed solid pillars in room B. Angled faces cut the axis-aligned room shell, so the BSP
  // compile must split polygons for real. Empty outside, solid inside.
  const glm::vec3 c_pillar(0.75f, 0.65f, 0.30f);
  add_solid_oriented_box_(polys, c_test_pillars[0], c_pillar);
  add_solid_oriented_box_(polys, c_test_pillars[1], c_pillar);

  assert(polys.size() == 32 && "Test world must have 32 polygons");
  return polys;
}
