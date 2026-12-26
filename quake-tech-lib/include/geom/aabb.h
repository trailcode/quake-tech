#pragma once

// Axis-aligned bounding box (lesson 03). `lo` and `hi` are the inclusive corner points.

#include <glm/glm.hpp>

namespace qt
{

struct Aabb
{
  glm::vec3 lo{0.0f};
  glm::vec3 hi{0.0f};

  glm::vec3 center() const
  {
    return 0.5f * (lo + hi);
  }

  glm::vec3 extent() const
  {
    return hi - lo;
  }

  glm::vec3 half_extent() const
  {
    return 0.5f * (hi - lo);
  }
};

inline Aabb aabb_from_center_half(const glm::vec3& center, const glm::vec3& half)
{
  return Aabb{center - half, center + half};
}

} // namespace qt
