#include "csg_world.h"

#include "bsp_compile_leaf.h"
#include "csg_clip.h"
#include <portal/ops.h> // lesson 07
#include "pvs_calc.h"
#include "render_overlay.h"
#include "world_validate.h"

#include <chrono>
#include <vector>

namespace
{
using clock = std::chrono::steady_clock;

float ms_since_(clock::time_point start)
{
  return std::chrono::duration<float, std::milli>(clock::now() - start).count();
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
  return c.x > hull_min.x + e && c.x < hull_max.x - e && c.y > hull_min.y + e && c.y < hull_max.y - e &&
         c.z > hull_min.z + e && c.z < hull_max.z - e;
}

std::vector<qt::Convex_polygon> build_scripted_polys_(Csg_world_timings* timings)
{
  // Outer solid hull. Rooms as unions of cavities; doorway as an extra difference through the shared wall.
  //   Room A empty:  x 0.25..5.75,  y 0.25..5.75,  z 0.25..2.75
  //   Room B empty:  x 6.50..11.75, y 0.25..5.75,  z 0.25..2.75
  //   Doorway:       x 5.75..6.50,  y 2.50..3.50,  z 0.25..2.20
  const glm::vec3 hull_min(0.0f, 0.0f, 0.0f);
  const glm::vec3 hull_max(12.0f, 6.0f, 3.0f);

  const auto t0 = clock::now();
  Csg_brush  hull   = box_brush_(hull_min, hull_max, 0);
  Csg_brush  room_a = box_brush_({0.25f, 0.25f, 0.25f}, {5.75f, 5.75f, 2.75f}, 1);
  Csg_brush  room_b = box_brush_({6.50f, 0.25f, 0.25f}, {11.75f, 5.75f, 2.75f}, 2);
  Csg_brush  door   = box_brush_({5.75f, 2.50f, 0.25f}, {6.50f, 3.50f, 2.20f}, 3);
  if (timings != nullptr)
    timings->brush_ms = ms_since_(t0);

  qt::Bsp_tree hull_copy = csg_copy_tree(hull.tree);
  (void)hull_copy;

  const auto t_clip = clock::now();
  // Rooms unioned first; doorway carved as a difference so the shared-wall opening is explicit.
  Csg_brush rooms = csg_brush_from_faces(faces_from_frags_(csg_clip(qt::Csg_op::Union, room_a, room_b)), glm::mat4(1.0f), 4);
  Csg_brush carved = subtract_(hull, rooms, 5);
  carved           = subtract_(carved, door, 6);

  std::vector<qt::Convex_polygon> polys;
  polys.reserve(carved.faces.size());
  for (const qt::Convex_polygon& face : carved.faces)
  {
    if (interior_centroid_(face, hull_min, hull_max))
      polys.push_back(face);
  }
  if (timings != nullptr)
  {
    timings->clip_ms        = ms_since_(t_clip);
    timings->fragment_count = polys.size();
  }
  return polys;
}
} // namespace

std::vector<qt::Convex_polygon> csg_scripted_rooms_world()
{
  return build_scripted_polys_(nullptr);
}

std::vector<qt::Convex_polygon> csg_scripted_rooms_world(Csg_world_timings& timings)
{
  timings                           = Csg_world_timings{};
  std::vector<qt::Convex_polygon> polys = build_scripted_polys_(&timings);

  const auto    t_leaf = clock::now();
  qt::Bsp_leaf_tree tree   = compile_bsp_leaf(polys);
  timings.leaf_ms      = ms_since_(t_leaf);
  timings.leaf_count   = tree.leaves.size();

  glm::vec3 lo(0.0f);
  glm::vec3 hi(1.0f);
  if (!polys.empty())
    polygon_bounds(polys, lo, hi);

  const auto t_portal  = clock::now();
  qt::Portal_set portals   = qt::build_portals(tree, lo, hi);
  timings.portal_ms    = ms_since_(t_portal);
  timings.portal_count = portals.portals.size();

  const auto        t_pvs       = clock::now();
  Pvs_portals       pvs_portals = make_one_way_portals(portals);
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

  const auto        t_val  = clock::now();
  const World_check check  = validate_compiled_world(tree, lo, hi);
  timings.validate_ms      = ms_since_(t_val);
  timings.sealed           = check.ok;
  timings.validate_message = check.message;
  return polys;
}
