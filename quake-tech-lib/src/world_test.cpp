#include <world/test.h> // lesson 02

#include <cassert>
#include <cmath>

namespace qt
{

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

// Like add_room_shell_, but the open side is on Y (north/south rooms into a hub).
void add_room_shell_open_y_(std::vector<Convex_polygon>& out, float x0, float x1, float y0, float y1, float z0,
                            float z1, float y_full_wall, const glm::vec3& c_floor, const glm::vec3& c_ceil,
                            const glm::vec3& c_wall)
{
  const float dx = x1 - x0;
  const float dy = y1 - y0;
  const float dz = z1 - z0;

  add_quad_(out, {x0, y0, z0}, {dx, 0, 0}, {0, dy, 0}, {0, 0, 1}, c_floor);
  add_quad_(out, {x0, y0, z1}, {0, dy, 0}, {dx, 0, 0}, {0, 0, -1}, c_ceil);

  // Walls at x0 / x1.
  add_quad_(out, {x0, y0, z0}, {0, dy, 0}, {0, 0, dz}, {1, 0, 0}, c_wall);
  add_quad_(out, {x1, y0, z0}, {0, 0, dz}, {0, dy, 0}, {-1, 0, 0}, c_wall);

  // Far wall on Y (the side without the doorway).
  if (y_full_wall == y0)
    add_quad_(out, {x0, y0, z0}, {0, 0, dz}, {dx, 0, 0}, {0, 1, 0}, c_wall);
  else
    add_quad_(out, {x0, y1, z0}, {dx, 0, 0}, {0, 0, dz}, {0, -1, 0}, c_wall);
}

// Three strips on the room side of a shared wall in X (left, right, lintel).
void add_shared_wall_strips_(std::vector<Convex_polygon>& out, float x, const glm::vec3& into_room, float y0, float y1,
                             float z0, float z1, float door_y0, float door_y1, float door_z1, const glm::vec3& color)
{
  const float dy_left  = door_y0 - y0;
  const float dy_right = y1 - door_y1;
  const float dy_door  = door_y1 - door_y0;
  const float dz       = z1 - z0;
  const float dz_lint  = z1 - door_z1;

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

// Three strips on a shared wall in Y (below, above, lintel along X).
void add_shared_wall_strips_y_(std::vector<Convex_polygon>& out, float y, const glm::vec3& into_room, float x0,
                               float x1, float z0, float z1, float door_x0, float door_x1, float door_z1,
                               const glm::vec3& color)
{
  const float dx_lo   = door_x0 - x0;
  const float dx_hi   = x1 - door_x1;
  const float dx_door = door_x1 - door_x0;
  const float dz      = z1 - z0;
  const float dz_lint = z1 - door_z1;

  // Match add_shared_wall_strips_ (X): edge order must make cross(a, b) equal into_room.
  // cross((dx,0,0), (0,0,dz)) = (0, -dx*dz, 0) = -Y; cross((0,0,dz), (dx,0,0)) = (0, +dz*dx, 0) = +Y.
  if (into_room.y < 0.0f)
  {
    add_quad_(out, {x0, y, z0}, {dx_lo, 0, 0}, {0, 0, dz}, into_room, color);
    add_quad_(out, {door_x1, y, z0}, {dx_hi, 0, 0}, {0, 0, dz}, into_room, color);
    add_quad_(out, {door_x0, y, door_z1}, {dx_door, 0, 0}, {0, 0, dz_lint}, into_room, color);
  }
  else
  {
    add_quad_(out, {x0, y, z0}, {0, 0, dz}, {dx_lo, 0, 0}, into_room, color);
    add_quad_(out, {door_x1, y, z0}, {0, 0, dz}, {dx_hi, 0, 0}, into_room, color);
    add_quad_(out, {door_x0, y, door_z1}, {0, 0, dz_lint}, {dx_door, 0, 0}, into_room, color);
  }
}

// Doorway tunnel through a wall along X (jambs in Y).
void add_doorway_frame_(std::vector<Convex_polygon>& out, float x0, float x1, float door_y0, float door_y1, float z0,
                        float door_z1, const glm::vec3& color)
{
  const float dx = x1 - x0;
  const float dy = door_y1 - door_y0;
  const float dz = door_z1 - z0;

  add_quad_(out, {x0, door_y0, z0}, {dx, 0, 0}, {0, dy, 0}, {0, 0, 1}, color);
  add_quad_(out, {x0, door_y0, z0}, {0, 0, dz}, {dx, 0, 0}, {0, 1, 0}, color);
  add_quad_(out, {x0, door_y1, z0}, {dx, 0, 0}, {0, 0, dz}, {0, -1, 0}, color);
  add_quad_(out, {x0, door_y0, door_z1}, {0, dy, 0}, {dx, 0, 0}, {0, 0, -1}, color);
}

// Doorway tunnel through a wall along Y (jambs in X).
void add_doorway_frame_y_(std::vector<Convex_polygon>& out, float y0, float y1, float door_x0, float door_x1, float z0,
                          float door_z1, const glm::vec3& color)
{
  const float dx = door_x1 - door_x0;
  const float dy = y1 - y0;
  const float dz = door_z1 - z0;

  add_quad_(out, {door_x0, y0, z0}, {dx, 0, 0}, {0, dy, 0}, {0, 0, 1}, color);
  add_quad_(out, {door_x0, y0, z0}, {0, dy, 0}, {0, 0, dz}, {1, 0, 0}, color);
  add_quad_(out, {door_x1, y0, z0}, {0, 0, dz}, {0, dy, 0}, {-1, 0, 0}, color);
  add_quad_(out, {door_x0, y0, door_z1}, {0, dy, 0}, {dx, 0, 0}, {0, 0, -1}, color);
}

// Closed solid box yawed about Z. Normals point into empty (out of the solid).
void add_solid_oriented_box_(std::vector<Convex_polygon>& out, const Test_pillar& pillar, const glm::vec3& color)
{
  const float     c  = std::cos(pillar.yaw_rad);
  const float     s  = std::sin(pillar.yaw_rad);
  const glm::vec3 ex(c, s, 0.0f);
  const glm::vec3 ey(-s, c, 0.0f);
  const glm::vec3 ez(0.0f, 0.0f, 1.0f);
  const glm::vec3 hx = ex * pillar.half_extents.x;
  const glm::vec3 hy = ey * pillar.half_extents.y;
  const glm::vec3 hz = ez * pillar.half_extents.z;
  const glm::vec3 o  = pillar.center;

  add_quad_(out, o - hx - hy - hz, 2.0f * hy, 2.0f * hx, -ez, color);
  add_quad_(out, o - hx - hy + hz, 2.0f * hx, 2.0f * hy, ez, color);
  add_quad_(out, o - hx - hy - hz, 2.0f * hx, 2.0f * hz, -ey, color);
  add_quad_(out, o - hx + hy - hz, 2.0f * hz, 2.0f * hx, ey, color);
  add_quad_(out, o - hx - hy - hz, 2.0f * hz, 2.0f * hy, -ex, color);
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

  add_room_shell_(polys, 0.0f, x_wall0, y0, y1, z0, z1, 0.0f, c_floor_a, c_ceil_a, c_wall_a);
  add_shared_wall_strips_(polys, x_wall0, {-1, 0, 0}, y0, y1, z0, z1, door_y0, door_y1, door_z1, c_wall_a);

  add_room_shell_(polys, x_wall1, x_b1, y0, y1, z0, z1, x_b1, c_floor_b, c_ceil_b, c_wall_b);
  add_shared_wall_strips_(polys, x_wall1, {1, 0, 0}, y0, y1, z0, z1, door_y0, door_y1, door_z1, c_wall_b);

  add_doorway_frame_(polys, x_wall0, x_wall1, door_y0, door_y1, z0, door_z1, c_door);

  assert(polys.size() == 20 && "Two-room doorway world must have 20 polygons");
  return polys;
}

std::vector<Convex_polygon> build_test_world()
{
  std::vector<Convex_polygon> polys = build_two_room_doorway_world();
  polys.reserve(32);

  const glm::vec3 c_pillar(0.75f, 0.65f, 0.30f);
  add_solid_oriented_box_(polys, c_test_pillars[0], c_pillar);
  add_solid_oriented_box_(polys, c_test_pillars[1], c_pillar);

  assert(polys.size() == 32 && "Test world must have 32 polygons");
  return polys;
}

std::vector<Convex_polygon> build_four_room_hub_world()
{
  const glm::vec3 c_hub_floor(0.45f, 0.45f, 0.40f);
  const glm::vec3 c_hub_ceil(0.78f, 0.78f, 0.82f);
  const glm::vec3 c_hub_wall(0.50f, 0.48f, 0.42f);
  const glm::vec3 c_w(0.70f, 0.35f, 0.30f);
  const glm::vec3 c_e(0.35f, 0.45f, 0.70f);
  const glm::vec3 c_s(0.40f, 0.55f, 0.40f);
  const glm::vec3 c_n(0.60f, 0.40f, 0.55f);
  const glm::vec3 c_door(0.55f, 0.40f, 0.50f);

  const float t  = c_wall_thickness_m;
  const float z0 = 0.0f;
  const float z1 = 3.0f;
  const float door_z1 = 2.2f;

  // Hub cavity.
  const float hx0 = 6.0f, hx1 = 10.0f;
  const float hy0 = 6.0f, hy1 = 10.0f;

  // Peripheral rooms (each open only toward the hub).
  const float west_x0 = 0.0f, west_x1 = hx0 - t;
  const float east_x0 = hx1 + t, east_x1 = 16.0f;
  const float south_y0 = 0.0f, south_y1 = hy0 - t;
  const float north_y0 = hy1 + t, north_y1 = 16.0f;

  // Door openings offset on each hub face so opposite rooms do not share a straight-through sightline.
  // West/east doors sit toward opposite Y ends; south/north toward opposite X ends.
  const float door_w_y0 = 6.5f, door_w_y1 = 7.5f; // west doorway
  const float door_e_y0 = 8.5f, door_e_y1 = 9.5f; // east doorway
  const float door_s_x0 = 6.5f, door_s_x1 = 7.5f; // south doorway
  const float door_n_x0 = 8.5f, door_n_x1 = 9.5f; // north doorway

  std::vector<Convex_polygon> polys;
  polys.reserve(80);

  // Hub floor / ceiling.
  add_quad_(polys, {hx0, hy0, z0}, {hx1 - hx0, 0, 0}, {0, hy1 - hy0, 0}, {0, 0, 1}, c_hub_floor);
  add_quad_(polys, {hx0, hy0, z1}, {0, hy1 - hy0, 0}, {hx1 - hx0, 0, 0}, {0, 0, -1}, c_hub_ceil);

  // Hub wall strips (one opening per side into a room).
  add_shared_wall_strips_(polys, hx0, {1, 0, 0}, hy0, hy1, z0, z1, door_w_y0, door_w_y1, door_z1, c_hub_wall);
  add_shared_wall_strips_(polys, hx1, {-1, 0, 0}, hy0, hy1, z0, z1, door_e_y0, door_e_y1, door_z1, c_hub_wall);
  add_shared_wall_strips_y_(polys, hy0, {0, 1, 0}, hx0, hx1, z0, z1, door_s_x0, door_s_x1, door_z1, c_hub_wall);
  add_shared_wall_strips_y_(polys, hy1, {0, -1, 0}, hx0, hx1, z0, z1, door_n_x0, door_n_x1, door_z1, c_hub_wall);

  // West room: open on +X toward hub.
  add_room_shell_(polys, west_x0, west_x1, hy0, hy1, z0, z1, west_x0, c_w, c_w * 0.9f + glm::vec3(0.1f), c_w);
  add_shared_wall_strips_(polys, west_x1, {-1, 0, 0}, hy0, hy1, z0, z1, door_w_y0, door_w_y1, door_z1, c_w);
  add_doorway_frame_(polys, west_x1, hx0, door_w_y0, door_w_y1, z0, door_z1, c_door);

  // East room: open on -X toward hub.
  add_room_shell_(polys, east_x0, east_x1, hy0, hy1, z0, z1, east_x1, c_e, c_e * 0.9f + glm::vec3(0.1f), c_e);
  add_shared_wall_strips_(polys, east_x0, {1, 0, 0}, hy0, hy1, z0, z1, door_e_y0, door_e_y1, door_z1, c_e);
  add_doorway_frame_(polys, hx1, east_x0, door_e_y0, door_e_y1, z0, door_z1, c_door);

  // South room: open on +Y toward hub.
  add_room_shell_open_y_(polys, hx0, hx1, south_y0, south_y1, z0, z1, south_y0, c_s, c_s * 0.9f + glm::vec3(0.1f), c_s);
  add_shared_wall_strips_y_(polys, south_y1, {0, -1, 0}, hx0, hx1, z0, z1, door_s_x0, door_s_x1, door_z1, c_s);
  add_doorway_frame_y_(polys, south_y1, hy0, door_s_x0, door_s_x1, z0, door_z1, c_door);

  // North room: open on -Y toward hub.
  add_room_shell_open_y_(polys, hx0, hx1, north_y0, north_y1, z0, z1, north_y1, c_n, c_n * 0.9f + glm::vec3(0.1f), c_n);
  add_shared_wall_strips_y_(polys, north_y0, {0, 1, 0}, hx0, hx1, z0, z1, door_n_x0, door_n_x1, door_z1, c_n);
  add_doorway_frame_y_(polys, hy1, north_y0, door_n_x0, door_n_x1, z0, door_z1, c_door);

  // Hub: 2 + 12 strips. Each room: 5 shell + 3 strips + 4 door = 12. Four rooms: 48. Total 62.
  assert(polys.size() == 62 && "Four-room hub world must have 62 polygons");
  return polys;
}

} // namespace qt
