// Template implementations for view_collide.h (included only from that header).

#include <algorithm>
#include <cmath>

namespace qt
{

namespace view
{

inline Aabb player_collision_aabb_(const glm::vec3& eye, float radius)
{
  const Aabb      standing = player_standing_aabb(eye);
  const glm::vec3 center   = standing.center();
  glm::vec3       half     = standing.half_extent();
  half.x                   = radius;
  half.y                   = radius;
  return aabb_from_center_half(center, half);
}

template <typename Tree> bool player_box_overlaps_solid_(const Tree& tree, const glm::vec3& eye, float radius)
{
  return bsp_aabb_overlaps_solid(tree, player_collision_aabb_(eye, radius));
}

template <typename Tree>
bool find_free_xy_(const Tree& tree, const glm::vec3& origin, float radius, float step_m, float reach_m, glm::vec3& out)
{
  const int rings = std::max(1, static_cast<int>(std::ceil(reach_m / step_m)));
  for (int ring = 1; ring <= rings; ++ring)
  {
    bool      found = false;
    float     best  = 0.0f;
    glm::vec3 pick  = origin;
    for (int ix = -ring; ix <= ring; ++ix)
      for (int iy = -ring; iy <= ring; ++iy)
      {
        if (std::max(std::abs(ix), std::abs(iy)) != ring)
          continue;

        glm::vec3 cand = origin;
        cand.x += step_m * static_cast<float>(ix);
        cand.y += step_m * static_cast<float>(iy);
        if (player_box_overlaps_solid_(tree, cand, radius))
          continue;

        const float dx = cand.x - origin.x;
        const float dy = cand.y - origin.y;
        const float d2 = dx * dx + dy * dy;
        if (!found || d2 < best)
        {
          found = true;
          best  = d2;
          pick  = cand;
        }
      }

    if (found)
    {
      out = pick;
      return true;
    }
  }
  return false;
}

template <typename Tree> glm::vec3 unstick_player_solid_(const Tree& tree, const glm::vec3& from, float radius)
{
  if (!player_box_overlaps_solid_(tree, from, radius))
    return from;

  constexpr float c_step_m     = 0.05f;
  constexpr float c_z_reach_m  = 3.0f;
  constexpr float c_xy_reach_m = 4.0f;
  const int       z_steps      = std::max(1, static_cast<int>(std::ceil(c_z_reach_m / c_step_m)));

  for (int i = 1; i <= z_steps; ++i)
  {
    glm::vec3 cand = from;
    cand.z += c_step_m * static_cast<float>(i);
    if (!player_box_overlaps_solid_(tree, cand, radius))
      return cand;
  }

  for (int i = 1; i <= z_steps; ++i)
  {
    glm::vec3 cand = from;
    cand.z -= c_step_m * static_cast<float>(i);
    if (!player_box_overlaps_solid_(tree, cand, radius))
      return cand;
  }

  glm::vec3 free_xy = from;
  if (find_free_xy_(tree, from, radius, c_step_m, c_xy_reach_m, free_xy))
    return free_xy;

  constexpr float c_combo_step_m  = 0.10f;
  constexpr float c_combo_reach_m = 2.5f;
  const int       combo_z         = std::max(1, static_cast<int>(std::ceil(c_z_reach_m / c_combo_step_m)));
  for (int sign = 1; sign >= -1; sign -= 2)
    for (int i = 1; i <= combo_z; ++i)
    {
      glm::vec3 origin = from;
      origin.z += static_cast<float>(sign) * c_combo_step_m * static_cast<float>(i);
      if (find_free_xy_(tree, origin, radius, c_combo_step_m, c_combo_reach_m, free_xy))
        return free_xy;
    }

  return from;
}

template <typename Tree>
glm::vec3 slide_move_solid(const Tree& tree, const glm::vec3& from, const glm::vec3& wanted, float radius)
{
  constexpr float c_slide_step_m = 0.10f;
  glm::vec3       position       = unstick_player_solid_(tree, from, radius);
  for (int axis = 0; axis < 3; ++axis)
    if (const float delta = wanted[axis] - position[axis]; delta != 0.0f)
    {
      const int   steps = std::max(1, static_cast<int>(std::ceil(std::fabs(delta) / c_slide_step_m)));
      const float step  = delta / static_cast<float>(steps);
      for (int i = 0; i < steps; ++i)
      {
        glm::vec3 next = position;
        next[axis] += step;
        if (player_box_overlaps_solid_(tree, next, radius))
          break;

        position = next;
      }
    }
  return position;
}

} // namespace view

} // namespace qt
