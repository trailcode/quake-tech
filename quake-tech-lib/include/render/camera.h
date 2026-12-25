#pragma once

// First-person fly camera in the project's Z-up, right-handed world (see geom_polygon.h).
// Free-mouse "Google Earth" helpers orbit, zoom, and pan around a world pivot (depth-picked in the app).

#include <glm/glm.hpp>

// One frame of input, already translated from GLFW by the app.

namespace qt
{

struct Camera_input
{
  float move_forward = 0.0f; // +1 forward (W), -1 back (S)
  float move_right   = 0.0f; // +1 right (D), -1 left (A)
  bool  fast         = false; // Shift: 4x speed
  float look_dx      = 0.0f; // mouse motion this frame, in pixels (right is +)
  float look_dy      = 0.0f; // mouse motion this frame, in pixels (down is +)

  // Doom / Quake style keyboard look (Left / Right arrows, Page Up / Page Down, End).
  float turn_right   = 0.0f;  // +1 turn right, -1 turn left (yaw at key_turn_rate_dps)
  float look_up_key  = 0.0f;  // +1 look up, -1 look down (pitch at key_pitch_rate_dps)
  bool  center_pitch = false; // End: level the view (pitch 0)
};

class Camera
{
 public:
  // Apply one frame: mouse and keyboard look first, then translation along forward and right.
  void update(float dt, const Camera_input& input);

  // Orthonormal basis, rebuilt from yaw and pitch. forward includes pitch, so W flies up when looking up.
  glm::vec3 forward() const;
  glm::vec3 right() const;
  glm::vec3 up() const;

  glm::mat4 view() const;
  glm::mat4 projection(float aspect) const;

  // Point the camera at a world position (yaw/pitch only; position unchanged).
  void look_at(const glm::vec3& target);

  // Orbit around `pivot` by a pixel drag. The pivot stays where it is in the view, including when it is off center.
  void orbit_around(const glm::vec3& pivot, float dx_px, float dy_px);

  // Scale distance to `pivot` (`factor` < 1 moves closer). Orientation is unchanged.
  void zoom_toward(const glm::vec3& pivot, float factor);

  // Shift camera and `pivot` together in the view plane (Google Earth pan).
  void pan_along_view(glm::vec3& pivot, float dx_px, float dy_px, float meters_per_pixel);

  glm::vec3 position{2.0f, 3.0f, 1.64f};
  float     yaw_rad{0.0f};   // 0 looks along +X
  float     pitch_rad{0.0f}; // clamped to +-89 degrees by update()

  float move_speed_mps{6.0f};       // meters per second without Shift
  float look_sensitivity{0.0025f};  // radians per pixel

  float key_turn_rate_dps{120.0f};  // degrees per second for keyboard turning (doubled with Shift)
  float key_pitch_rate_dps{90.0f};  // degrees per second for Page Up / Page Down (doubled with Shift)

  float fov_y_deg{60.0f};
  float near_m{0.05f};
  float far_m{500.0f};

  static constexpr float c_orbit_min_distance_m = 0.25f;
};

} // namespace qt
