#include <render/camera.h> // lesson 02

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace qt
{

namespace
{
constexpr float c_pitch_limit_rad = glm::radians(89.0f);
constexpr float c_fast_multiplier = 4.0f;
const glm::vec3 c_world_up(0.0f, 0.0f, 1.0f);
} // namespace

void Camera::update(float dt, const Camera_input& input)
{
  // Mouse: moving right turns right. Yaw grows counter-clockwise seen from above (+X toward +Y, which is the
  // camera's left), so turning right lowers yaw. Pitch looks up when the mouse moves up (screen Y grows downward).
  yaw_rad -= input.look_dx * look_sensitivity;
  pitch_rad -= input.look_dy * look_sensitivity;

  // Keyboard look (Doom / Quake): arrows turn, Page Up / Page Down tilt, End levels. Shift doubles the rates.
  const float key_boost = input.fast ? 2.0f : 1.0f;
  yaw_rad -= input.turn_right * glm::radians(key_turn_rate_dps) * key_boost * dt;
  pitch_rad += input.look_up_key * glm::radians(key_pitch_rate_dps) * key_boost * dt;
  if (input.center_pitch)
    pitch_rad = 0.0f;
  pitch_rad = std::clamp(pitch_rad, -c_pitch_limit_rad, c_pitch_limit_rad);

  const float speed = move_speed_mps * (input.fast ? c_fast_multiplier : 1.0f);
  const float step  = speed * dt;
  position += forward() * (input.move_forward * step);
  position += right() * (input.move_right * step);
}

void Camera::look_at(const glm::vec3& target)
{
  const glm::vec3 delta = target - position;
  const float     len   = glm::length(delta);
  if (len < 1.0e-6f)
    return;

  const glm::vec3 f = delta / len;
  pitch_rad         = std::asin(std::clamp(f.z, -1.0f, 1.0f));
  yaw_rad           = std::atan2(f.y, f.x);
  pitch_rad         = std::clamp(pitch_rad, -c_pitch_limit_rad, c_pitch_limit_rad);
}

void Camera::orbit_around(const glm::vec3& pivot, float dx_px, float dy_px)
{
  // Rotate the camera and its offset by the same change. Placing the camera on -forward * dist
  // would snap an off-center pivot into the middle of the view.
  glm::vec3   offset = position - pivot;
  const float dist   = glm::length(offset);
  if (dist < c_orbit_min_distance_m)
  {
    if (dist < 1.0e-6f)
      offset = -forward() * c_orbit_min_distance_m;
    else
      offset *= c_orbit_min_distance_m / dist;
  }

  const glm::mat3 old_basis(right(), up(), forward());
  yaw_rad -= dx_px * look_sensitivity;
  pitch_rad -= dy_px * look_sensitivity;
  pitch_rad = std::clamp(pitch_rad, -c_pitch_limit_rad, c_pitch_limit_rad);
  const glm::mat3 new_basis(right(), up(), forward());
  position = pivot + new_basis * glm::transpose(old_basis) * offset;
}

void Camera::zoom_toward(const glm::vec3& pivot, float factor)
{
  // Dolly along the pivot offset only: do not look_at, or a depth-picked / off-axis pivot swings the view.
  factor = std::clamp(factor, 0.01f, 100.0f);
  const glm::vec3 offset = position - pivot;
  const float     dist   = glm::length(offset);
  if (dist < 1.0e-6f)
    return;

  const float new_dist = std::max(c_orbit_min_distance_m, dist * factor);
  position             = pivot + offset * (new_dist / dist);
}

void Camera::pan_along_view(glm::vec3& pivot, float dx_px, float dy_px, float meters_per_pixel)
{
  // Drag right moves the world right: the camera (and pivot) slide left.
  const glm::vec3 delta = right() * (-dx_px * meters_per_pixel) + up() * (dy_px * meters_per_pixel);
  position += delta;
  pivot += delta;
}

glm::vec3 Camera::forward() const
{
  const float cp = std::cos(pitch_rad);
  return glm::vec3(cp * std::cos(yaw_rad), cp * std::sin(yaw_rad), std::sin(pitch_rad));
}

glm::vec3 Camera::right() const
{
  // Only degenerate if forward is parallel to world up, which the pitch clamp prevents.
  return glm::normalize(glm::cross(forward(), c_world_up));
}

glm::vec3 Camera::up() const
{
  return glm::cross(right(), forward());
}

glm::mat4 Camera::view() const
{
  return glm::lookAtRH(position, position + forward(), up());
}

glm::mat4 Camera::projection(float aspect) const
{
  // _ZO: depth maps near to 0 and far to 1, which is what WebGPU expects.
  return glm::perspectiveRH_ZO(glm::radians(fov_y_deg), aspect, near_m, far_m);
}

} // namespace qt
