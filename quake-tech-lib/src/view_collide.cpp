// Player standing box for collision and the Aux overlay.

#include <view/view_collide.h>

namespace qt
{

namespace view
{

Aabb player_standing_aabb(const glm::vec3& eye)
{
  glm::vec3 center = eye;
  center.z         = eye.z + 0.5f * (Player_body::player_above_eye_m - Player_body::player_below_eye_m);
  const glm::vec3 half(Player_body::camera_radius_m, Player_body::camera_radius_m,
                       0.5f * (Player_body::player_below_eye_m + Player_body::player_above_eye_m));
  return aabb_from_center_half(center, half);
}

} // namespace view

} // namespace qt
