#include "world_validate.h"

#include <bsp/query_leaf.h> // lesson 06

#include <sstream>

namespace
{
constexpr float c_outside_step_m = 0.5f;
constexpr float c_face_step_m    = 0.02f; // 2 cm: inside wall thickness, outside epsilon

std::string point_msg_(const char* prefix, const glm::vec3& p)
{
  std::ostringstream out;
  out.setf(std::ios::fixed);
  out.precision(3);
  out << prefix << " at (" << p.x << ", " << p.y << ", " << p.z << ")";
  return out.str();
}

glm::vec3 centroid_(const qt::Convex_polygon& poly)
{
  glm::vec3 sum(0.0f);
  for (const glm::vec3& v : poly.vertices)
    sum += v;
  return sum / static_cast<float>(poly.vertices.size());
}
} // namespace

World_check validate_world_sealed(const qt::Bsp_leaf_tree& tree, const glm::vec3& world_min, const glm::vec3& world_max)
{
  const glm::vec3 lo = world_min - glm::vec3(c_outside_step_m);
  const glm::vec3 hi = world_max + glm::vec3(c_outside_step_m);
  const glm::vec3 c  = 0.5f * (world_min + world_max);

  const glm::vec3 samples[] = {
      {lo.x, c.y, c.z},  {hi.x, c.y, c.z},  {c.x, lo.y, c.z},  {c.x, hi.y, c.z},  {c.x, c.y, lo.z},  {c.x, c.y, hi.z},
      {lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z},
      {lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {lo.x, hi.y, hi.z}, {hi.x, hi.y, hi.z},
  };

  for (const glm::vec3& p : samples)
  {
    if (!qt::classify_point_solid(tree, p))
    {
      World_check check;
      check.ok      = false;
      check.message = point_msg_("unsealed: empty space outside the hull", p);
      return check;
    }
  }
  return {};
}

World_check validate_world_faces(const qt::Bsp_leaf_tree& tree)
{
  for (size_t leaf = 0; leaf < tree.leaves.size(); ++leaf)
  {
    const qt::Bsp_leaf& info = tree.leaves[leaf];
    for (uint32_t k = 0; k < info.polygon_count; ++k)
    {
      const qt::Convex_polygon& face = tree.polygons[info.first_polygon + k];
      if (face.vertices.size() < 3)
        continue;

      const glm::vec3 n      = face.normal();
      const glm::vec3 mid    = centroid_(face);
      const glm::vec3 front  = mid + n * c_face_step_m;
      const glm::vec3 back   = mid - n * c_face_step_m;

      if (qt::classify_point_solid(tree, front))
      {
        World_check check;
        check.ok      = false;
        check.message = point_msg_("illegal geometry: front of a face is solid", front);
        return check;
      }

      if (!qt::classify_point_solid(tree, back))
      {
        World_check check;
        check.ok      = false;
        check.message = point_msg_("illegal geometry: back of a face is empty", back);
        return check;
      }
    }
  }
  return {};
}

World_check validate_compiled_world(const qt::Bsp_leaf_tree& tree, const glm::vec3& world_min, const glm::vec3& world_max)
{
  const World_check sealed = validate_world_sealed(tree, world_min, world_max);
  if (!sealed.ok)
    return sealed;

  return validate_world_faces(tree);
}
