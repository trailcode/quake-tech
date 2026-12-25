#include "csg_world.h"

#include "bsp_compile_leaf.h"
#include "csg_clip.h"
#include <portal/ops.h>
#include "pvs_calc.h"
#include "render_overlay.h"
#include "world_validate.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <random>
#include <vector>

namespace
{
using clock = std::chrono::steady_clock;

constexpr float c_margin_m  = 0.25f;
constexpr float c_room_m    = 5.50f;
constexpr float c_wall_m    = 0.75f;
constexpr float c_hull_y_m  = 6.00f;
constexpr float c_hull_z_m  = 3.00f;
constexpr float c_floor_z_m = 0.25f;
constexpr float c_ceil_z_m  = 2.75f;
constexpr float c_door_z_m  = 2.20f;
constexpr float c_door_y0_m = 2.50f;
constexpr float c_door_y1_m = 3.50f;
constexpr float c_eye_z_m   = 1.8883f;

float ms_since_(clock::time_point start) { return std::chrono::duration<float, std::milli>(clock::now() - start).count(); }

void report_progress_(const Csg_progress_fn& progress, const char* stage, float fraction)
{
  if (progress)
    progress(stage, fraction);
}

Csg_brush box_brush_(const glm::vec3& min, const glm::vec3& max, int32_t id)
{
  return csg_brush_box(min, max, glm::mat4(1.0f), id);
}

std::vector<qt::Convex_polygon> faces_from_frags_(const std::vector<Csg_fragment>& frags)
{
  std::vector<qt::Convex_polygon> faces;
  faces.reserve(frags.size());
  for (const Csg_fragment& frag : frags)
  {
    if (frag.polygon.vertices.size() < 3)
      continue;
    else
      faces.push_back(frag.polygon);
  }
  return faces;
}

Csg_brush subtract_(const Csg_brush& solid, const Csg_brush& cavity, int32_t id)
{
  return csg_brush_from_faces(faces_from_frags_(csg_clip(qt::Csg_op::Difference, solid, cavity)), glm::mat4(1.0f), id);
}

// Outer hull faces sit on the AABB; cavity walls have centroids strictly inside the hull.
bool interior_centroid_(const qt::Convex_polygon& poly, const glm::vec3& hull_min, const glm::vec3& hull_max)
{
  if (poly.vertices.empty())
    return false;

  glm::vec3 c(0.0f);
  for (const glm::vec3& v : poly.vertices)
    c += v;
  c /= static_cast<float>(poly.vertices.size());
  constexpr float e = 1.0e-3f;
  return c.x > hull_min.x + e && c.x < hull_max.x - e && c.y > hull_min.y + e && c.y < hull_max.y - e && c.z > hull_min.z + e &&
         c.z < hull_max.z - e;
}

std::vector<qt::Convex_polygon> keep_interior_(const Csg_brush& carved, const glm::vec3& hull_min, const glm::vec3& hull_max)
{
  std::vector<qt::Convex_polygon> polys;
  polys.reserve(carved.faces.size());
  for (const qt::Convex_polygon& face : carved.faces)
  {
    if (interior_centroid_(face, hull_min, hull_max))
      polys.push_back(face);
  }
  return polys;
}

void fill_compile_timings_(const std::vector<qt::Convex_polygon>& polys, Csg_world_timings& timings,
                           const Csg_progress_fn& progress)
{
  report_progress_(progress, "Compiling leaves...", 0.45f);
  const auto    t_leaf = clock::now();
  qt::Bsp_leaf_tree tree   = compile_bsp_leaf(polys);
  timings.leaf_ms      = ms_since_(t_leaf);
  timings.leaf_count   = tree.leaves.size();

  glm::vec3 lo(0.0f);
  glm::vec3 hi(1.0f);
  if (!polys.empty())
    polygon_bounds(polys, lo, hi);

  report_progress_(progress, "Building portals...", 0.58f);
  const auto t_portal  = clock::now();
  qt::Portal_set portals   = qt::build_portals(tree, lo, hi);
  timings.portal_ms    = ms_since_(t_portal);
  timings.portal_count = portals.portals.size();

  report_progress_(progress, "Calculating PVS...", 0.70f);
  const auto  t_pvs       = clock::now();
  Pvs_portals pvs_portals = make_one_way_portals(portals);
  calculate_pvs(pvs_portals);
  const Pvs_leaf_output leaf_out = write_leaf_pvs(pvs_portals, tree.leaves.size());
  timings.pvs_ms                 = ms_since_(t_pvs);

  size_t visible = 0;
  for (uint8_t bit : leaf_out.decoded.bits)
  {
    for (int b = 0; b < 8; ++b)
    {
      if ((bit & static_cast<uint8_t>(1u << b)) != 0)
        ++visible;
    }
  }
  timings.pvs_visible_pairs = visible;

  report_progress_(progress, "Validating...", 0.92f);
  const auto        t_val  = clock::now();
  const World_check check  = validate_compiled_world(tree, lo, hi);
  timings.validate_ms      = ms_since_(t_val);
  timings.sealed           = check.ok;
  timings.validate_message = check.message;
}

std::vector<qt::Convex_polygon> build_scripted_polys_(Csg_world_timings* timings)
{
  // Outer solid hull. Rooms as unions of cavities; doorway as an extra difference through the shared wall.
  //   Room A empty:  x 0.25..5.75,  y 0.25..5.75,  z 0.25..2.75
  //   Room B empty:  x 6.50..11.75, y 0.25..5.75,  z 0.25..2.75
  //   Doorway:       x 5.75..6.50,  y 2.50..3.50,  z 0.25..2.20
  const glm::vec3 hull_min(0.0f, 0.0f, 0.0f);
  const glm::vec3 hull_max(12.0f, 6.0f, 3.0f);

  const auto t0     = clock::now();
  Csg_brush  hull   = box_brush_(hull_min, hull_max, 0);
  Csg_brush  room_a = box_brush_({0.25f, 0.25f, 0.25f}, {5.75f, 5.75f, 2.75f}, 1);
  Csg_brush  room_b = box_brush_({6.50f, 0.25f, 0.25f}, {11.75f, 5.75f, 2.75f}, 2);
  Csg_brush  door   = box_brush_({5.75f, 2.50f, 0.25f}, {6.50f, 3.50f, 2.20f}, 3);
  if (timings != nullptr)
    timings->brush_ms = ms_since_(t0);

  qt::Bsp_tree hull_copy = csg_copy_tree(hull.tree);
  (void)hull_copy;

  const auto t_clip = clock::now();
  Csg_brush  rooms  = csg_brush_from_faces(faces_from_frags_(csg_clip(qt::Csg_op::Union, room_a, room_b)), glm::mat4(1.0f), 4);
  Csg_brush  carved = subtract_(hull, rooms, 5);
  carved            = subtract_(carved, door, 6);

  std::vector<qt::Convex_polygon> polys = keep_interior_(carved, hull_min, hull_max);
  if (timings != nullptr)
  {
    timings->clip_ms        = ms_since_(t_clip);
    timings->fragment_count = polys.size();
  }
  return polys;
}

float room_x0_(int index) { return c_margin_m + static_cast<float>(index) * (c_room_m + c_wall_m); }

std::vector<qt::Convex_polygon> build_generated_polys_(int room_count, Csg_world_timings* timings)
{
  const int       n = std::min(csg_rooms_clamp_count(room_count), c_csg_chain_max);
  const glm::vec3 hull_min(0.0f, 0.0f, 0.0f);
  const float     hull_x = c_margin_m + static_cast<float>(n) * c_room_m + static_cast<float>(n - 1) * c_wall_m + c_margin_m;
  const glm::vec3 hull_max(hull_x, c_hull_y_m, c_hull_z_m);

  const auto             t0    = clock::now();
  Csg_brush              solid = box_brush_(hull_min, hull_max, 0);
  std::vector<Csg_brush> cavities;
  cavities.reserve(static_cast<size_t>(n + n - 1));
  int32_t id = 1;
  for (int i = 0; i < n; ++i)
  {
    const float x0 = room_x0_(i);
    cavities.push_back(box_brush_({x0, c_margin_m, c_floor_z_m}, {x0 + c_room_m, c_margin_m + c_room_m, c_ceil_z_m}, id));
    ++id;
  }
  for (int i = 0; i < n - 1; ++i)
  {
    const float x0 = room_x0_(i) + c_room_m;
    cavities.push_back(box_brush_({x0, c_door_y0_m, c_floor_z_m}, {x0 + c_wall_m, c_door_y1_m, c_door_z_m}, id));
    ++id;
  }
  if (timings != nullptr)
    timings->brush_ms = ms_since_(t0);

  const auto t_clip = clock::now();
  for (size_t i = 0; i < cavities.size(); ++i)
    solid = subtract_(solid, cavities[i], id++);

  std::vector<qt::Convex_polygon> polys = keep_interior_(solid, hull_min, hull_max);
  if (timings != nullptr)
  {
    timings->clip_ms        = ms_since_(t_clip);
    timings->fragment_count = polys.size();
  }
  return polys;
}

// Half the hall width for the world being built. Thread-local so the many hall helpers below do not
// each carry a parameter; `build_random_world_` sets it before any hall math runs.
thread_local float g_hall_half_m = 0.50f;

constexpr float c_snap_m        = 0.25f;
constexpr float c_door_margin_m = 0.25f;
constexpr float c_hall_clear_m  = 0.25f;
constexpr float c_hall_eps_m    = 1.0e-3f;
constexpr int   c_place_tries   = 80;

struct Room_box
{
  glm::vec3 min{0.0f};
  glm::vec3 max{0.0f};
};

struct Hall_xy
{
  float minx{0.0f};
  float miny{0.0f};
  float maxx{0.0f};
  float maxy{0.0f};
};

float snap_m_(float v) { return std::round(v / c_snap_m) * c_snap_m; }

float rand_range_(std::mt19937& rng, float lo, float hi)
{
  std::uniform_real_distribution<float> dist(lo, hi);
  return dist(rng);
}

glm::vec3 room_center_(const Room_box& room) { return 0.5f * (room.min + room.max); }

bool rooms_overlap_gap_(const Room_box& a, const Room_box& b, float gap)
{
  return a.min.x < b.max.x + gap && a.max.x + gap > b.min.x && a.min.y < b.max.y + gap && a.max.y + gap > b.min.y;
}

Hall_xy hall_h_(float x0, float x1, float y)
{
  return Hall_xy{std::min(x0, x1), y - g_hall_half_m, std::max(x0, x1), y + g_hall_half_m};
}

Hall_xy hall_v_(float y0, float y1, float x)
{
  return Hall_xy{x - g_hall_half_m, std::min(y0, y1), x + g_hall_half_m, std::max(y0, y1)};
}

bool hall_overlaps_room_(const Hall_xy& hall, const Room_box& room)
{
  return hall.minx < room.max.x - c_hall_eps_m && hall.maxx > room.min.x + c_hall_eps_m &&
         hall.miny < room.max.y - c_hall_eps_m && hall.maxy > room.min.y + c_hall_eps_m;
}

bool hall_overlaps_hall_(const Hall_xy& a, const Hall_xy& b)
{
  return a.minx < b.maxx - c_hall_eps_m && a.maxx > b.minx + c_hall_eps_m && a.miny < b.maxy - c_hall_eps_m &&
         a.maxy > b.miny + c_hall_eps_m;
}

// Carry each leg through the full elbow square so a leg does not stop on the other leg's centerline.
void cover_joint_(Hall_xy& horizontal, Hall_xy& vertical)
{
  const Hall_xy h = horizontal;
  const Hall_xy v = vertical;
  horizontal.minx = std::min(h.minx, v.minx);
  horizontal.maxx = std::max(h.maxx, v.maxx);
  vertical.miny   = std::min(v.miny, h.miny);
  vertical.maxy   = std::max(v.maxy, h.maxy);
}

bool hall_overlaps_expanded_(const Hall_xy& hall, const Room_box& room, float pad)
{
  return hall.minx < room.max.x + pad - c_hall_eps_m && hall.maxx > room.min.x - pad + c_hall_eps_m &&
         hall.miny < room.max.y + pad - c_hall_eps_m && hall.maxy > room.min.y - pad + c_hall_eps_m;
}

bool hall_hits_foreign_(const Hall_xy& hall, const std::vector<Room_box>& rooms, int ia, int ib)
{
  for (int i = 0; i < static_cast<int>(rooms.size()); ++i)
  {
    if (i != ia && i != ib && hall_overlaps_expanded_(hall, rooms[static_cast<size_t>(i)], c_hall_clear_m))
      return true;
  }
  return false;
}

// Full-width doorway through one wall, kept off the room corners when margin allows.
bool hall_opens_room_(const Room_box& room, const Hall_xy& hall, float margin)
{
  if (!hall_overlaps_room_(hall, room))
    return false;

  const float ox0       = std::max(hall.minx, room.min.x);
  const float ox1       = std::min(hall.maxx, room.max.x);
  const float oy0       = std::max(hall.miny, room.min.y);
  const float oy1       = std::min(hall.maxy, room.max.y);
  const bool  through_y = ox1 - ox0 + c_hall_eps_m >= 2.0f * g_hall_half_m &&
                         (hall.miny < room.min.y - c_hall_eps_m || hall.maxy > room.max.y + c_hall_eps_m);
  const bool through_x = oy1 - oy0 + c_hall_eps_m >= 2.0f * g_hall_half_m &&
                         (hall.minx < room.min.x - c_hall_eps_m || hall.maxx > room.max.x + c_hall_eps_m);
  if (through_y)
  {
    if (ox0 + c_hall_eps_m < room.min.x + margin || ox1 - c_hall_eps_m > room.max.x - margin)
      return false;
    else
      return true;
  }
  else if (through_x)
  {
    if (oy0 + c_hall_eps_m < room.min.y + margin || oy1 - c_hall_eps_m > room.max.y - margin)
      return false;
    else
      return true;
  }
  else
    return false;
}

bool halls_connect_(const std::vector<Hall_xy>& halls, const std::vector<Room_box>& rooms, int ia, int ib, float margin)
{
  if (halls.empty())
    return false;

  bool open_a = false;
  bool open_b = false;
  for (const Hall_xy& hall : halls)
  {
    if (hall.maxx - hall.minx < c_hall_eps_m || hall.maxy - hall.miny < c_hall_eps_m)
      return false;
    else if (hall_hits_foreign_(hall, rooms, ia, ib))
      return false;

    const Room_box& a = rooms[static_cast<size_t>(ia)];
    const Room_box& b = rooms[static_cast<size_t>(ib)];
    if (hall_overlaps_room_(hall, a) && !hall_opens_room_(a, hall, margin))
      return false;
    else if (hall_overlaps_room_(hall, b) && !hall_opens_room_(b, hall, margin))
      return false;
    else if (!hall_overlaps_room_(hall, a) && hall_overlaps_expanded_(hall, a, c_hall_clear_m))
      return false;
    else if (!hall_overlaps_room_(hall, b) && hall_overlaps_expanded_(hall, b, c_hall_clear_m))
      return false;

    if (hall_opens_room_(a, hall, margin))
      open_a = true;

    if (hall_opens_room_(b, hall, margin))
      open_b = true;
  }
  if (!open_a || !open_b)
    return false;
  else if (halls.size() == 1)
    return true;

  for (size_t i = 0; i < halls.size(); ++i)
  {
    bool linked = false;
    for (size_t j = 0; j < halls.size(); ++j)
    {
      if (i != j && hall_overlaps_hall_(halls[i], halls[j]))
        linked = true;
    }
    if (!linked)
      return false;
  }
  return true;
}

void door_centers_(float lo, float hi, float prefer, std::vector<float>& out)
{
  out.clear();
  if (hi + c_hall_eps_m < lo)
    return;

  const float mid   = std::min(hi, std::max(lo, prefer));
  float       first = snap_m_(mid);
  if (first + c_hall_eps_m < lo || first - c_hall_eps_m > hi)
    first = mid;
  out.push_back(first);

  for (float v = lo; v <= hi + c_hall_eps_m; v += c_snap_m)
  {
    const float s = snap_m_(v);
    if (!(s + c_hall_eps_m >= lo && s - c_hall_eps_m <= hi))
      continue;

    bool seen = false;
    for (float e : out)
    {
      if (std::abs(e - s) < c_hall_eps_m)
        seen = true;
    }
    if (!seen)
      out.push_back(s);
  }
}

bool try_straight_hall_(const Room_box& a, const Room_box& b, const std::vector<Room_box>& rooms, int ia, int ib, float margin,
                        std::vector<Hall_xy>& out)
{
  const glm::vec3 ac        = room_center_(a);
  const glm::vec3 bc        = room_center_(b);
  const bool      stacked_y = a.max.y < b.min.y || b.max.y < a.min.y;
  const bool      stacked_x = a.max.x < b.min.x || b.max.x < a.min.x;

  const float x_lo = std::max(a.min.x, b.min.x) + g_hall_half_m + margin;
  const float x_hi = std::min(a.max.x, b.max.x) - g_hall_half_m - margin;
  if (stacked_y && x_lo <= x_hi + c_hall_eps_m)
  {
    std::vector<float> xs;
    door_centers_(x_lo, x_hi, 0.5f * (ac.x + bc.x), xs);
    for (float x : xs)
    {
      std::vector<Hall_xy> halls{hall_v_(ac.y, bc.y, x)};
      if (halls_connect_(halls, rooms, ia, ib, margin))
      {
        out = halls;
        return true;
      }
    }
  }

  const float y_lo = std::max(a.min.y, b.min.y) + g_hall_half_m + margin;
  const float y_hi = std::min(a.max.y, b.max.y) - g_hall_half_m - margin;
  if (stacked_x && y_lo <= y_hi + c_hall_eps_m)
  {
    std::vector<float> ys;
    door_centers_(y_lo, y_hi, 0.5f * (ac.y + bc.y), ys);
    for (float y : ys)
    {
      std::vector<Hall_xy> halls{hall_h_(ac.x, bc.x, y)};
      if (halls_connect_(halls, rooms, ia, ib, margin))
      {
        out = halls;
        return true;
      }
    }
  }
  return false;
}

bool try_l_hall_(const Room_box& a, const Room_box& b, const std::vector<Room_box>& rooms, int ia, int ib, float margin,
                 std::vector<Hall_xy>& out)
{
  const glm::vec3 ac = room_center_(a);
  const glm::vec3 bc = room_center_(b);

  std::vector<float> ays;
  std::vector<float> bxs;
  std::vector<float> axs;
  std::vector<float> bys;
  door_centers_(a.min.y + g_hall_half_m + margin, a.max.y - g_hall_half_m - margin, ac.y, ays);
  door_centers_(b.min.x + g_hall_half_m + margin, b.max.x - g_hall_half_m - margin, bc.x, bxs);
  door_centers_(a.min.x + g_hall_half_m + margin, a.max.x - g_hall_half_m - margin, ac.x, axs);
  door_centers_(b.min.y + g_hall_half_m + margin, b.max.y - g_hall_half_m - margin, bc.y, bys);

  for (float ay : ays)
  {
    for (float bx : bxs)
    {
      std::vector<Hall_xy> halls;
      if (std::abs(ac.x - bx) > c_hall_eps_m)
        halls.push_back(hall_h_(ac.x, bx, ay));

      if (std::abs(ay - bc.y) > c_hall_eps_m)
        halls.push_back(hall_v_(ay, bc.y, bx));

      if (halls.size() == 2)
        cover_joint_(halls[0], halls[1]);

      if (!halls.empty() && halls_connect_(halls, rooms, ia, ib, margin))
      {
        out = halls;
        return true;
      }
    }
  }

  for (float ax : axs)
  {
    for (float by : bys)
    {
      std::vector<Hall_xy> halls;
      if (std::abs(ac.y - by) > c_hall_eps_m)
        halls.push_back(hall_v_(ac.y, by, ax));

      if (std::abs(ax - bc.x) > c_hall_eps_m)
        halls.push_back(hall_h_(ax, bc.x, by));

      if (halls.size() == 2)
        cover_joint_(halls[1], halls[0]);

      if (!halls.empty() && halls_connect_(halls, rooms, ia, ib, margin))
      {
        out = halls;
        return true;
      }
    }
  }
  return false;
}

bool try_z_hall_(const Room_box& a, const Room_box& b, const std::vector<Room_box>& rooms, int ia, int ib, float margin,
                 std::vector<Hall_xy>& out)
{
  const glm::vec3 ac = room_center_(a);
  const glm::vec3 bc = room_center_(b);

  float x0 = c_margin_m;
  float y0 = c_margin_m;
  float x1 = c_margin_m;
  float y1 = c_margin_m;
  for (const Room_box& room : rooms)
  {
    x0 = std::min(x0, room.min.x);
    y0 = std::min(y0, room.min.y);
    x1 = std::max(x1, room.max.x);
    y1 = std::max(y1, room.max.y);
  }

  std::vector<float> axs;
  std::vector<float> ays;
  std::vector<float> bxs;
  std::vector<float> bys;
  door_centers_(a.min.x + g_hall_half_m + margin, a.max.x - g_hall_half_m - margin, ac.x, axs);
  door_centers_(a.min.y + g_hall_half_m + margin, a.max.y - g_hall_half_m - margin, ac.y, ays);
  door_centers_(b.min.x + g_hall_half_m + margin, b.max.x - g_hall_half_m - margin, bc.x, bxs);
  door_centers_(b.min.y + g_hall_half_m + margin, b.max.y - g_hall_half_m - margin, bc.y, bys);

  for (float channel = y0 + g_hall_half_m; channel <= y1 - g_hall_half_m + c_hall_eps_m; channel += c_snap_m)
  {
    for (float ax : axs)
    {
      for (float bx : bxs)
      {
        std::vector<Hall_xy> halls;
        halls.push_back(hall_v_(ac.y, channel, ax));
        halls.push_back(hall_h_(ax, bx, channel));
        halls.push_back(hall_v_(channel, bc.y, bx));
        cover_joint_(halls[1], halls[0]);
        cover_joint_(halls[1], halls[2]);
        if (halls_connect_(halls, rooms, ia, ib, margin))
        {
          out = halls;
          return true;
        }
      }
    }
  }

  for (float channel = x0 + g_hall_half_m; channel <= x1 - g_hall_half_m + c_hall_eps_m; channel += c_snap_m)
  {
    for (float ay : ays)
    {
      for (float by : bys)
      {
        std::vector<Hall_xy> halls;
        halls.push_back(hall_h_(ac.x, channel, ay));
        halls.push_back(hall_v_(ay, by, channel));
        halls.push_back(hall_h_(channel, bc.x, by));
        cover_joint_(halls[0], halls[1]);
        cover_joint_(halls[2], halls[1]);
        if (halls_connect_(halls, rooms, ia, ib, margin))
        {
          out = halls;
          return true;
        }
      }
    }
  }
  return false;
}

bool route_hall_(const std::vector<Room_box>& rooms, int ia, int ib, std::vector<Hall_xy>& out)
{
  const Room_box& a = rooms[static_cast<size_t>(ia)];
  const Room_box& b = rooms[static_cast<size_t>(ib)];
  for (float margin : {c_door_margin_m, 0.0f})
  {
    if (try_straight_hall_(a, b, rooms, ia, ib, margin, out))
      return true;
    else if (try_l_hall_(a, b, rooms, ia, ib, margin, out))
      return true;
    else if (try_z_hall_(a, b, rooms, ia, ib, margin, out))
      return true;
  }
  return false;
}

void append_center_hall_(std::vector<Hall_xy>& halls, float x0, float y0, float x1, float y1)
{
  Hall_xy horizontal = hall_h_(x0, x1, y0);
  Hall_xy vertical   = hall_v_(y0, y1, x1);
  cover_joint_(horizontal, vertical);
  halls.push_back(horizontal);
  halls.push_back(vertical);
}

// Run of one staircase between adjacent levels. Halls between rooms on different levels carry it, so
// with more than one level every hall has at least this much straight gap.
float stair_len_m_(const Csg_gen_params& p)
{
  if (p.levels > 1)
    return std::ceil(p.level_rise_m / p.step_rise_m - 1.0e-4f) * p.step_run_m;
  else
    return 0.0f;
}

float hall_len_lo_(const Csg_gen_params& p) { return std::max(std::max(c_wall_m, p.hall_len_min_m), stair_len_m_(p)); }
float hall_len_hi_(const Csg_gen_params& p) { return std::max(hall_len_lo_(p), p.hall_len_max_m); }

// Manhattan gap between two room footprints: what the shortest hall between them has to span.
float room_gap_(const Room_box& a, const Room_box& b)
{
  const float dx = std::max(0.0f, std::max(a.min.x - b.max.x, b.min.x - a.max.x));
  const float dy = std::max(0.0f, std::max(a.min.y - b.max.y, b.min.y - a.max.y));
  return dx + dy;
}

// A candidate fits when it keeps `len_min` from every room and sits within `len_max` of the nearest one.
bool room_fits_(const Room_box& cand, const std::vector<Room_box>& rooms, const Csg_gen_params& p)
{
  const float gap_min = hall_len_lo_(p);
  float       nearest = 1.0e9f;
  for (const Room_box& room : rooms)
  {
    if (rooms_overlap_gap_(cand, room, gap_min))
      return false;
    else
      nearest = std::min(nearest, room_gap_(cand, room));
  }
  return rooms.empty() || nearest <= hall_len_hi_(p) + c_hall_eps_m;
}

bool try_place_room_(std::mt19937& rng, const std::vector<Room_box>& rooms, float area, const Csg_gen_params& p, Room_box& out)
{
  const float z0 = c_floor_z_m;
  const float z1 = c_floor_z_m + p.room_height_m;
  for (int attempt = 0; attempt < c_place_tries; ++attempt)
  {
    const float w = snap_m_(rand_range_(rng, p.room_min_m, p.room_max_m));
    const float d = snap_m_(rand_range_(rng, p.room_min_m, p.room_max_m));
    const float x = snap_m_(rand_range_(rng, c_margin_m, area - c_margin_m - w));
    const float y = snap_m_(rand_range_(rng, c_margin_m, area - c_margin_m - d));
    Room_box    cand{{x, y, z0}, {x + w, y + d, z1}};
    if (room_fits_(cand, rooms, p))
    {
      out = cand;
      return true;
    }
  }
  return false;
}

// Attach beside an existing room: pick an anchor, a side, and a gap in the hall-length range. Mostly
// the rooms face each other (a straight hall fits); sometimes they are corner-offset (an L hall).
bool try_attach_room_(std::mt19937& rng, const std::vector<Room_box>& rooms, const Csg_gen_params& p, Room_box& out)
{
  if (rooms.empty())
    return false;

  const float z0     = c_floor_z_m;
  const float z1     = c_floor_z_m + p.room_height_m;
  const float need   = p.hall_width_m + 2.0f * c_door_margin_m;
  const float len_lo = hall_len_lo_(p);
  const float len_hi = hall_len_hi_(p);
  for (int attempt = 0; attempt < c_place_tries; ++attempt)
  {
    const Room_box& anchor = rooms[static_cast<size_t>(rand_range_(rng, 0.0f, static_cast<float>(rooms.size()) - 0.001f))];
    const float     w      = snap_m_(rand_range_(rng, p.room_min_m, p.room_max_m));
    const float     d      = snap_m_(rand_range_(rng, p.room_min_m, p.room_max_m));
    const float     gap    = snap_m_(rand_range_(rng, len_lo, len_hi));
    const int       side   = static_cast<int>(rand_range_(rng, 0.0f, 3.999f));
    const bool      facing = rand_range_(rng, 0.0f, 1.0f) < 0.75f;
    const float     ax0    = anchor.min.x;
    const float     ax1    = anchor.max.x;
    const float     ay0    = anchor.min.y;
    const float     ay1    = anchor.max.y;
    float           x      = 0.0f;
    float           y      = 0.0f;
    if (side == 0 || side == 1)
    {
      const float ov = facing ? std::min(need, std::min(w, ax1 - ax0)) : 0.0f;
      x              = snap_m_(rand_range_(rng, ax0 - w + ov, ax1 - ov));
      y              = (side == 0) ? ay1 + gap : ay0 - gap - d;
    }
    else
    {
      const float ov = facing ? std::min(need, std::min(d, ay1 - ay0)) : 0.0f;
      y              = snap_m_(rand_range_(rng, ay0 - d + ov, ay1 - ov));
      x              = (side == 2) ? ax1 + gap : ax0 - gap - w;
    }
    if (x >= c_margin_m && y >= c_margin_m)
    {
      Room_box cand{{x, y, z0}, {x + w, y + d, z1}};
      if (room_fits_(cand, rooms, p))
      {
        out = cand;
        return true;
      }
    }
  }
  return false;
}

Room_box fallback_room_(const std::vector<Room_box>& rooms, const Csg_gen_params& p)
{
  float x0 = c_margin_m;
  for (const Room_box& room : rooms)
    x0 = std::max(x0, room.max.x + hall_len_lo_(p));
  const float side = 0.5f * (p.room_min_m + p.room_max_m);
  return Room_box{{x0, c_margin_m, c_floor_z_m}, {x0 + side, c_margin_m + side, c_floor_z_m + p.room_height_m}};
}

int nearest_room_(const std::vector<Room_box>& rooms, int index)
{
  int             best   = 0;
  float           best_d = 1.0e9f;
  const glm::vec3 c      = room_center_(rooms[static_cast<size_t>(index)]);
  for (int i = 0; i < index; ++i)
  {
    const glm::vec3 o = room_center_(rooms[static_cast<size_t>(i)]);
    const float     d = glm::length(glm::vec2(c.x - o.x, c.y - o.y));
    if (d < best_d)
    {
      best_d = d;
      best   = i;
    }
  }
  return best;
}

// One hall cavity: a footprint plus its own floor and ceiling, so a staircase can step through it.
// A sloped box keeps a flat floor `z0` and a ceiling that runs from `z1` at the low end of its long axis
// to `z1_hi` at the high end (`along_x` picks the axis), so a staircase can have a sloped ceiling.
struct Hall_box
{
  Hall_xy xy;
  float   z0{0.0f};
  float   z1{0.0f};
  float   z1_hi{0.0f};
  bool    sloped{false};
  bool    along_x{true};
};

float level_floor_(const Csg_gen_params& p, int level) { return c_floor_z_m + static_cast<float>(level) * p.level_rise_m; }

// A step edge can land a fraction of a millimeter off a room or hall wall. CSG then keeps a hairline of
// solid, and the validator's sample behind that face lands in empty space. Pull the new coordinate onto
// an existing one when they are within 1 mm.
void snap_coord_(float& value, std::vector<float>& anchors)
{
  for (float anchor : anchors)
  {
    if (std::abs(value - anchor) <= c_hall_eps_m)
    {
      value = anchor;
      return;
    }
  }
  anchors.push_back(value);
}

void weld_cavity_planes_(const std::vector<Room_box>& rooms, std::vector<Hall_box>& halls)
{
  std::vector<float> xs;
  std::vector<float> ys;
  for (const Room_box& room : rooms)
  {
    xs.push_back(room.min.x);
    xs.push_back(room.max.x);
    ys.push_back(room.min.y);
    ys.push_back(room.max.y);
  }
  for (Hall_box& hall : halls)
  {
    const bool  along_x = hall.along_x;
    const float u0      = along_x ? hall.xy.minx : hall.xy.miny;
    const float u1      = along_x ? hall.xy.maxx : hall.xy.maxy;
    const float z0      = hall.z1;
    const float z1      = hall.z1_hi;

    snap_coord_(hall.xy.minx, xs);
    snap_coord_(hall.xy.maxx, xs);
    snap_coord_(hall.xy.miny, ys);
    snap_coord_(hall.xy.maxy, ys);

    // Moving a step edge onto a nearby wall must keep the ceiling on the same slope, or the wall top
    // and the ceiling miss each other by a fraction of a millimeter.
    if (hall.sloped && std::abs(u1 - u0) > c_hall_eps_m)
    {
      const float v0 = along_x ? hall.xy.minx : hall.xy.miny;
      const float v1 = along_x ? hall.xy.maxx : hall.xy.maxy;
      hall.z1        = z0 + (z1 - z0) * (v0 - u0) / (u1 - u0);
      hall.z1_hi     = z0 + (z1 - z0) * (v1 - u0) / (u1 - u0);
    }
  }
}

void push_flat_halls_(std::vector<Hall_box>& out, const std::vector<Hall_xy>& route, float floor_z, float height)
{
  for (const Hall_xy& xy : route)
    out.push_back({xy, floor_z, floor_z + height});
}

bool hall_is_horizontal_(const Hall_xy& hall) { return hall.maxx - hall.minx >= hall.maxy - hall.miny; }

float hall_lo_(const Hall_xy& hall, bool horizontal) { return horizontal ? hall.minx : hall.miny; }
float hall_hi_(const Hall_xy& hall, bool horizontal) { return horizontal ? hall.maxx : hall.maxy; }

// The leg's footprint restricted to [u0, u1] along its long axis.
Hall_xy hall_span_(const Hall_xy& leg, bool horizontal, float u0, float u1)
{
  Hall_xy out = leg;
  if (horizontal)
  {
    out.minx = u0;
    out.maxx = u1;
  }
  else
  {
    out.miny = u0;
    out.maxy = u1;
  }
  return out;
}

// Give the route a staircase from floor `fa` (room a side) to `fb` (room b side). The staircase goes in the
// leg with the longest straight run clear of both rooms and the other legs. Legs before it sit at `fa`,
// legs after it at `fb`. Each step is its own cavity box, butted against the next; the clipper resolves
// the shared riser planes. Returns false (and writes nothing) when no leg is long enough.
bool plan_stair_halls_(const std::vector<Hall_xy>& route, const Room_box& a, const Room_box& b, float fa, float fb,
                       const Csg_gen_params& p, bool flat_roof, std::vector<Hall_box>& out)
{
  const float dz = fb - fa;
  const int   n  = std::max(1, static_cast<int>(std::ceil(std::abs(dz) / p.step_rise_m - 1.0e-4f)));
  const float rise = dz / static_cast<float>(n);
  const float length = static_cast<float>(n) * p.step_run_m;

  int   best_leg  = -1;
  float best_free = 0.0f;
  float best_lo   = 0.0f;
  float best_hi   = 0.0f;
  for (size_t k = 0; k < route.size(); ++k)
  {
    const bool  horizontal = hall_is_horizontal_(route[k]);
    const float leg_lo     = hall_lo_(route[k], horizontal);
    const float leg_hi     = hall_hi_(route[k], horizontal);
    const float mid        = 0.5f * (leg_lo + leg_hi);
    float       lo         = leg_lo;
    float       hi         = leg_hi;

    std::vector<Hall_xy> blockers;
    for (size_t j = 0; j < route.size(); ++j)
    {
      if (j != k)
        blockers.push_back(route[j]);
    }
    const auto clip_to = [&](const Hall_xy& other)
    {
      const float o0 = hall_lo_(other, horizontal);
      const float o1 = hall_hi_(other, horizontal);
      if (0.5f * (o0 + o1) < mid)
        lo = std::max(lo, o1);
      else
        hi = std::min(hi, o0);
    };

    for (const Hall_xy& other : blockers)
    {
      if (other.minx < route[k].maxx - c_hall_eps_m && other.maxx > route[k].minx + c_hall_eps_m &&
          other.miny < route[k].maxy - c_hall_eps_m && other.maxy > route[k].miny + c_hall_eps_m)
        clip_to(other);
    }
    for (const Room_box* room : {&a, &b})
    {
      const Hall_xy as_hall{room->min.x, room->min.y, room->max.x, room->max.y};
      if (hall_overlaps_room_(route[k], *room))
        clip_to(as_hall);
    }

    const float free_len = hi - lo;
    if (free_len + c_hall_eps_m >= length && free_len > best_free)
    {
      best_leg  = static_cast<int>(k);
      best_free = free_len;
      best_lo   = lo;
      best_hi   = hi;
    }
  }
  if (best_leg < 0)
    return false;

  const Hall_xy& leg        = route[static_cast<size_t>(best_leg)];
  const bool     horizontal = hall_is_horizontal_(leg);
  const float    leg_lo     = hall_lo_(leg, horizontal);
  const float    leg_hi     = hall_hi_(leg, horizontal);

  // The a-side end is the one nearer the previous leg (or room a for the first leg).
  glm::vec2 ref(0.5f * (a.min.x + a.max.x), 0.5f * (a.min.y + a.max.y));
  if (best_leg > 0)
  {
    const Hall_xy& prev = route[static_cast<size_t>(best_leg) - 1];
    ref                 = glm::vec2(0.5f * (prev.minx + prev.maxx), 0.5f * (prev.miny + prev.maxy));
  }
  const float ref_u = horizontal ? ref.x : ref.y;
  const bool  up    = ref_u < 0.5f * (leg_lo + leg_hi); // a-side is the low end: the stair climbs toward +u

  std::vector<Hall_box> boxes;
  for (int k = 0; k < static_cast<int>(route.size()); ++k)
  {
    if (k < best_leg)
      boxes.push_back({route[static_cast<size_t>(k)], fa, fa + p.hall_height_m});
    else if (k > best_leg)
      boxes.push_back({route[static_cast<size_t>(k)], fb, fb + p.hall_height_m});
  }

  float s = up ? best_lo : best_hi; // where step 0 starts (a side of the stair)
  float e = up ? best_lo + length : best_hi - length;
  const float a_end = up ? leg_lo : leg_hi;
  const float b_end = up ? leg_hi : leg_lo;
  // A leftover shorter than 1 mm cannot be its own landing. Leaving it uncut leaves a hairline of solid,
  // and the validator then sees the back of that face as empty. Absorb the leftover into the stair.
  if (std::abs(s - a_end) <= c_hall_eps_m)
    s = a_end;

  if (std::abs(e - b_end) <= c_hall_eps_m)
    e = b_end;
  const float run = (e - s) / static_cast<float>(n);
  const auto  ceiling_at = [&](float u) { return fa + p.hall_height_m + dz * (u - s) / (e - s); };

  // Flat landing from the leg's a-side end up to the stair.
  if (std::abs(s - a_end) > c_hall_eps_m)
    boxes.push_back({hall_span_(leg, horizontal, std::min(a_end, s), std::max(a_end, s)),
                     fa, fa + p.hall_height_m});

  for (int i = 0; i < n; ++i)
  {
    const float u0    = s + run * static_cast<float>(i);
    const float u1    = s + run * static_cast<float>(i + 1);
    const float tread = fa + rise * static_cast<float>(i + 1);
    Hall_box    step{hall_span_(leg, horizontal, std::min(u0, u1), std::max(u0, u1)), tread, 0.0f};
    if (flat_roof)
    {
      // One flat roof over the whole stair, at the top landing's ceiling height.
      step.z1    = std::max(fa, fb) + p.hall_height_m;
      step.z1_hi = step.z1;
    }
    else
    {
      // Ceiling plane parallel to the stair pitch: it meets the lower landing's ceiling at the stair start and
      // the upper landing's at the stair end.
      const float c0 = ceiling_at(u0);
      const float c1 = ceiling_at(u1);
      step.sloped    = true;
      step.along_x   = horizontal;
      step.z1        = u0 < u1 ? c0 : c1;
      step.z1_hi     = u0 < u1 ? c1 : c0;
    }
    boxes.push_back(step);
  }

  // Flat landing from the stair to the leg's b-side end.
  if (std::abs(b_end - e) > c_hall_eps_m)
    boxes.push_back({hall_span_(leg, horizontal, std::min(e, b_end), std::max(e, b_end)), fb, fb + p.hall_height_m});

  for (const Hall_box& box : boxes)
    out.push_back(box);
  return true;
}

// A box with a flat floor and a sloped ceiling: `c_lo` at the low end of the long axis, `c_hi` at the high end.
// Convex, six faces, wound outward (checked against the centroid so the corner order cannot get them wrong).
Csg_brush wedge_brush_(const Hall_xy& xy, float z0, float c_lo, float c_hi, bool along_x, int32_t id)
{
  const glm::vec3 a0(xy.minx, xy.miny, z0);
  const glm::vec3 a1(xy.maxx, xy.miny, z0);
  const glm::vec3 a2(xy.maxx, xy.maxy, z0);
  const glm::vec3 a3(xy.minx, xy.maxy, z0);
  const glm::vec3 b0(xy.minx, xy.miny, c_lo);
  const glm::vec3 b1(xy.maxx, xy.miny, along_x ? c_hi : c_lo);
  const glm::vec3 b2(xy.maxx, xy.maxy, c_hi);
  const glm::vec3 b3(xy.minx, xy.maxy, along_x ? c_lo : c_hi);

  const glm::vec3 center = 0.125f * (a0 + a1 + a2 + a3 + b0 + b1 + b2 + b3);
  const std::vector<std::vector<glm::vec3>> quads = {
    {a0, a1, a2, a3}, {b0, b1, b2, b3}, {a0, a1, b1, b0}, {a1, a2, b2, b1}, {a2, a3, b3, b2}, {a3, a0, b0, b3}};

  std::vector<qt::Convex_polygon> faces;
  for (const std::vector<glm::vec3>& quad : quads)
  {
    qt::Convex_polygon poly;
    poly.vertices = quad;
    glm::vec3 mid(0.0f);
    for (const glm::vec3& v : quad)
      mid += 0.25f * v;
    if (glm::dot(poly.normal(), mid - center) < 0.0f)
      std::reverse(poly.vertices.begin(), poly.vertices.end());
    faces.push_back(poly);
  }
  return csg_brush_from_faces(faces, glm::mat4(1.0f), id);
}

bool poly_overlaps_bounds_(const qt::Convex_polygon& poly, const glm::vec3& bmin, const glm::vec3& bmax)
{
  glm::vec3 lo(1.0e9f);
  glm::vec3 hi(-1.0e9f);
  for (const glm::vec3& v : poly.vertices)
  {
    lo = glm::min(lo, v);
    hi = glm::max(hi, v);
  }
  return csg_bounds_overlap(lo, hi, bmin, bmax);
}

qt::Convex_polygon flip_winding_(qt::Convex_polygon poly)
{
  std::reverse(poly.vertices.begin(), poly.vertices.end());
  return poly;
}

// Hull minus every cavity, without rebuilding a BSP of the growing solid for each cut (that rebuild
// dominated the generator once rooms were joined by staircases). Same result as subtracting one at a time:
//   - each surface face is clipped to outside the new cavity (the cavity is a small tree), and
//   - each wall of the new cavity survives only outside the earlier cavities, then faces into the cavity.
// Coplanar walls shared with an earlier cavity are dropped from the later one, so each wall appears once.
std::vector<qt::Convex_polygon> carve_cavities_(const Csg_brush& hull, const std::vector<Csg_brush>& cavities,
                                            const Csg_progress_fn& progress)
{
  std::vector<qt::Convex_polygon> surface = hull.faces;
  const float                 n       = static_cast<float>(std::max<size_t>(cavities.size(), 1));
  for (size_t k = 0; k < cavities.size(); ++k)
  {
    report_progress_(progress, "Carving CSG...", 0.08f + 0.32f * static_cast<float>(k) / n);
    const Csg_brush&            cut = cavities[k];
    std::vector<qt::Convex_polygon> next;
    next.reserve(surface.size() + 8);
    for (const qt::Convex_polygon& face : surface)
    {
      if (!poly_overlaps_bounds_(face, cut.bounds_min, cut.bounds_max))
        next.push_back(face);
      else
        csg_clip_poly_to_tree(face, cut.tree, cut.tree.root, false, qt::Csg_op::Difference, true, next);
    }

    for (const qt::Convex_polygon& wall : cut.faces)
    {
      std::vector<qt::Convex_polygon> pieces{wall};
      for (size_t j = 0; j < k && !pieces.empty(); ++j)
      {
        const Csg_brush&            prior = cavities[j];
        std::vector<qt::Convex_polygon> kept;
        for (const qt::Convex_polygon& piece : pieces)
        {
          if (!poly_overlaps_bounds_(piece, prior.bounds_min, prior.bounds_max))
            kept.push_back(piece);
          else
            csg_clip_poly_to_tree(piece, prior.tree, prior.tree.root, false, qt::Csg_op::Union, false, kept);
        }
        pieces.swap(kept);
      }
      for (const qt::Convex_polygon& piece : pieces)
        next.push_back(flip_winding_(piece));
    }
    surface.swap(next);
  }
  return surface;
}

Csg_generated_world build_random_world_(const Csg_gen_params& requested, Csg_world_timings* timings,
                                        const Csg_progress_fn& progress)
{
  const Csg_gen_params p = csg_gen_params_clamp(requested);
  g_hall_half_m          = 0.5f * p.hall_width_m;
  const float hull_z_m   = c_floor_z_m + p.room_height_m + 0.25f;

  Csg_generated_world out;
  out.seed       = p.seed;
  out.room_count = p.room_count;

  std::mt19937          rng(p.seed);
  std::vector<Room_box> rooms;
  rooms.reserve(static_cast<size_t>(out.room_count));
  const float area = 12.0f + 7.0f * static_cast<float>(out.room_count);

  const auto t0 = clock::now();
  report_progress_(progress, "Placing rooms...", 0.02f);
  for (int i = 0; i < out.room_count; ++i)
  {
    Room_box room;
    if (try_place_room_(rng, rooms, area, p, room))
      rooms.push_back(room);
    else if (try_attach_room_(rng, rooms, p, room))
      rooms.push_back(room);
    else
      rooms.push_back(fallback_room_(rooms, p));
  }

  // Level per room. A hall between rooms on different levels gets a staircase when one fits; otherwise
  // the new room joins its neighbor's level. Flat worlds (levels 1) draw nothing extra from the RNG.
  std::vector<int>      room_level(rooms.size(), 0);
  std::vector<Hall_box> halls;
  halls.reserve(static_cast<size_t>(out.room_count * 3));
  for (int i = 1; i < out.room_count; ++i)
  {
    const int            prev = nearest_room_(rooms, i);
    const int            lvl  = room_level[static_cast<size_t>(prev)];
    std::vector<Hall_xy> route;
    const bool           routed = route_hall_(rooms, prev, i, route);
    if (!routed)
    {
      route.clear();
      const glm::vec3 a = room_center_(rooms[static_cast<size_t>(prev)]);
      const glm::vec3 b = room_center_(rooms[static_cast<size_t>(i)]);
      append_center_hall_(route, a.x, a.y, b.x, b.y);
    }

    int  level   = lvl;
    bool staired = false;
    if (routed && p.levels > 1 && rand_range_(rng, 0.0f, 1.0f) < p.stair_chance)
    {
      const bool prefer_up = rand_range_(rng, 0.0f, 1.0f) < 0.5f;
      bool       flat_roof = p.stair_ceiling == c_csg_stair_ceiling_flat;
      if (p.stair_ceiling == c_csg_stair_ceiling_random)
        flat_roof = rand_range_(rng, 0.0f, 1.0f) < 0.5f;
      for (int attempt = 0; attempt < 2 && !staired; ++attempt)
        if (const int target = ((attempt == 0) == prefer_up) ? lvl + 1 : lvl - 1; target >= 0 && target < p.levels)
        {
          staired = plan_stair_halls_(route, rooms[static_cast<size_t>(prev)], rooms[static_cast<size_t>(i)],
                                      level_floor_(p, lvl), level_floor_(p, target), p, flat_roof, halls);
          if (staired)
          {
            level = target;
            ++out.stair_count;
          }
        }
    }

    if (!staired)
      push_flat_halls_(halls, route, level_floor_(p, lvl), p.hall_height_m);
    room_level[static_cast<size_t>(i)] = level;
  }

  int level_min = room_level.front();
  int level_max = room_level.front();
  for (size_t i = 0; i < rooms.size(); ++i)
  {
    rooms[i].min.z = level_floor_(p, room_level[i]);
    rooms[i].max.z = rooms[i].min.z + p.room_height_m;
    level_min      = std::min(level_min, room_level[i]);
    level_max      = std::max(level_max, room_level[i]);
  }
  out.level_count = level_max - level_min + 1;
  weld_cavity_planes_(rooms, halls);

  glm::vec3 hull_min(0.0f, 0.0f, 0.0f);
  glm::vec3 hull_max(c_margin_m, c_margin_m, hull_z_m);
  for (const Room_box& room : rooms)
  {
    hull_max.x = std::max(hull_max.x, room.max.x + c_margin_m);
    hull_max.y = std::max(hull_max.y, room.max.y + c_margin_m);
    hull_max.z = std::max(hull_max.z, room.max.z + 0.25f);
  }
  for (const Hall_box& hall : halls)
  {
    hull_max.x = std::max(hull_max.x, hall.xy.maxx + c_margin_m);
    hull_max.y = std::max(hull_max.y, hall.xy.maxy + c_margin_m);
    hull_max.z = std::max(hull_max.z, std::max(hall.z1, hall.sloped ? hall.z1_hi : hall.z1) + 0.25f);
  }

  Csg_brush              solid = box_brush_(hull_min, hull_max, 0);
  std::vector<Csg_brush> cavities;
  cavities.reserve(static_cast<size_t>(rooms.size() + halls.size()));
  int32_t id = 1;
  for (const Room_box& room : rooms)
  {
    cavities.push_back(box_brush_(room.min, room.max, id));
    ++id;
  }
  for (const Hall_box& box : halls)
    if (const Hall_xy& hall = box.xy; hall.maxx - hall.minx > c_hall_eps_m && hall.maxy - hall.miny > c_hall_eps_m)
    {
      if (box.sloped)
        cavities.push_back(wedge_brush_(hall, box.z0, box.z1, box.z1_hi, box.along_x, id));
      else
        cavities.push_back(box_brush_({hall.minx, hall.miny, box.z0}, {hall.maxx, hall.maxy, box.z1}, id));
      ++id;
    }
  if (timings != nullptr)
    timings->brush_ms = ms_since_(t0);

  const auto t_clip = clock::now();
  Csg_brush  carved;
  carved.faces = carve_cavities_(solid, cavities, progress);

  out.polygons = keep_interior_(carved, hull_min, hull_max);
  if (timings != nullptr)
  {
    timings->clip_ms        = ms_since_(t_clip);
    timings->fragment_count = out.polygons.size();
  }

  const glm::vec3 first = room_center_(rooms.front());
  const glm::vec3 last  = room_center_(rooms.back());
  out.spawn             = glm::vec3(first.x, first.y, rooms.front().min.z + (c_eye_z_m - c_floor_z_m));
  out.look_target       = glm::vec3(last.x, last.y, rooms.back().min.z + (c_eye_z_m - c_floor_z_m));
  return out;
}
} // namespace

int csg_rooms_clamp_count(int room_count)
{
  if (room_count < c_csg_rooms_min)
    return c_csg_rooms_min;
  else if (room_count > c_csg_rooms_max)
    return c_csg_rooms_max;
  else
    return room_count;
}

glm::vec3 csg_rooms_spawn(int room_count)
{
  (void)csg_rooms_clamp_count(room_count);
  return glm::vec3(c_margin_m + 0.5f * c_room_m, 0.5f * c_hull_y_m, c_eye_z_m);
}

glm::vec3 csg_rooms_look_target(int room_count)
{
  const int   n  = std::min(csg_rooms_clamp_count(room_count), c_csg_chain_max);
  const float x0 = room_x0_(n - 1);
  return glm::vec3(x0 + 0.5f * c_room_m, 0.5f * c_hull_y_m, c_eye_z_m);
}

std::vector<qt::Convex_polygon> csg_scripted_rooms_world() { return build_scripted_polys_(nullptr); }

std::vector<qt::Convex_polygon> csg_scripted_rooms_world(Csg_world_timings& timings)
{
  timings                           = Csg_world_timings{};
  std::vector<qt::Convex_polygon> polys = build_scripted_polys_(&timings);
  fill_compile_timings_(polys, timings, {});
  return polys;
}

std::vector<qt::Convex_polygon> csg_generate_rooms_world(int room_count) { return build_generated_polys_(room_count, nullptr); }

std::vector<qt::Convex_polygon> csg_generate_rooms_world(int room_count, Csg_world_timings& timings)
{
  timings                           = Csg_world_timings{};
  std::vector<qt::Convex_polygon> polys = build_generated_polys_(room_count, &timings);
  fill_compile_timings_(polys, timings, {});
  return polys;
}

Csg_gen_params csg_gen_params_clamp(const Csg_gen_params& params)
{
  Csg_gen_params p = params;
  p.room_count     = csg_rooms_clamp_count(p.room_count);
  p.hall_width_m   = std::min(c_csg_hall_width_hi, std::max(c_csg_hall_width_lo, p.hall_width_m));
  p.room_height_m  = std::min(c_csg_room_height_hi, std::max(c_csg_room_height_lo, p.room_height_m));

  // A room must hold a doorway with its margins on both sides.
  const float size_lo = std::max(c_csg_room_size_lo, p.hall_width_m + 2.0f * c_door_margin_m);
  p.room_min_m        = std::min(c_csg_room_size_hi, std::max(size_lo, p.room_min_m));
  p.room_max_m        = std::min(c_csg_room_size_hi, std::max(p.room_min_m, p.room_max_m));

  p.hall_len_min_m = std::min(c_csg_hall_len_hi, std::max(c_csg_hall_len_lo, p.hall_len_min_m));
  p.hall_len_max_m = std::min(c_csg_hall_len_hi, std::max(p.hall_len_min_m, p.hall_len_max_m));

  p.levels        = std::min(c_csg_levels_max, std::max(1, p.levels));
  p.level_rise_m  = std::min(c_csg_level_rise_hi, std::max(c_csg_level_rise_lo, p.level_rise_m));
  p.stair_chance  = std::min(1.0f, std::max(0.0f, p.stair_chance));
  p.step_rise_m   = std::min(c_csg_step_rise_hi, std::max(c_csg_step_rise_lo, p.step_rise_m));
  p.step_run_m    = std::min(c_csg_step_run_hi, std::max(c_csg_step_run_lo, p.step_run_m));
  p.stair_ceiling = std::min(c_csg_stair_ceiling_random, std::max(c_csg_stair_ceiling_sloped, p.stair_ceiling));

  // The doorway top stays below the ceiling.
  p.hall_height_m = std::min(p.room_height_m - 0.25f, std::max(1.85f, p.hall_height_m));
  return p;
}

Csg_generated_world csg_generate_random_world(const Csg_gen_params& params)
{
  return build_random_world_(params, nullptr, {});
}

Csg_generated_world csg_generate_random_world(const Csg_gen_params& params, const Csg_progress_fn& progress)
{
  return build_random_world_(params, nullptr, progress);
}

Csg_generated_world csg_generate_random_world(const Csg_gen_params& params, Csg_world_timings& timings)
{
  timings                   = Csg_world_timings{};
  Csg_generated_world world = build_random_world_(params, &timings, {});
  fill_compile_timings_(world.polygons, timings, {});
  return world;
}

Csg_generated_world csg_generate_random_world(const Csg_gen_params& params, Csg_world_timings& timings,
                                              const Csg_progress_fn& progress)
{
  timings = Csg_world_timings{};
  return build_random_world_(params, &timings, progress);
}

// The (count, seed) overloads keep the original compact flat world (the pre-scale defaults).
static Csg_gen_params legacy_params_(int room_count, uint32_t seed)
{
  Csg_gen_params params;
  params.room_count     = room_count;
  params.seed           = seed;
  params.room_min_m     = 4.0f;
  params.room_max_m     = 6.5f;
  params.hall_len_max_m = 20.0f;
  params.hall_width_m   = 1.0f;
  params.room_height_m  = 2.5f;
  params.hall_height_m  = 1.95f;
  params.levels         = 1;
  return params;
}

Csg_generated_world csg_generate_random_world(int room_count, uint32_t seed)
{
  const Csg_gen_params params = legacy_params_(room_count, seed);
  return csg_generate_random_world(params);
}

Csg_generated_world csg_generate_random_world(int room_count, uint32_t seed, Csg_world_timings& timings)
{
  const Csg_gen_params params = legacy_params_(room_count, seed);
  return csg_generate_random_world(params, timings);
}