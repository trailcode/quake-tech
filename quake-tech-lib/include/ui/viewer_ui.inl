// Template implementations for viewer_ui.h (included only from that header).

#include <GLFW/glfw3.h>

namespace qt
{

namespace ui
{

template <typename Camera_input>
Camera_input viewer_read_camera_input(GLFWwindow* window, const ImGuiIO& io, bool mouse_captured, double& last_cursor_x,
                                      double& last_cursor_y)
{
  Camera_input cam_input;

  if (mouse_captured)
  {
    // Keep looking even if the cursor clips an ImGui pane (GLFW_CURSOR_DISABLED still reports motion).
    double cx = 0.0, cy = 0.0;
    glfwGetCursorPos(window, &cx, &cy);
    cam_input.look_dx = static_cast<float>(cx - last_cursor_x);
    cam_input.look_dy = static_cast<float>(cy - last_cursor_y);
    last_cursor_x     = cx;
    last_cursor_y     = cy;

    cam_input.move_forward =
        (viewer_key_down(window, GLFW_KEY_W) ? 1.0f : 0.0f) - (viewer_key_down(window, GLFW_KEY_S) ? 1.0f : 0.0f);
    cam_input.move_right =
        (viewer_key_down(window, GLFW_KEY_D) ? 1.0f : 0.0f) - (viewer_key_down(window, GLFW_KEY_A) ? 1.0f : 0.0f);
    cam_input.fast = viewer_key_down(window, GLFW_KEY_LEFT_SHIFT) || viewer_key_down(window, GLFW_KEY_RIGHT_SHIFT);
  }

  if (!io.WantTextInput)
  {
    // Doom / Quake: Up / Down walk, Left / Right turn, Alt (or , and .) strafe, Page Up / Page Down look, End levels.
    const bool  alt = viewer_key_down(window, GLFW_KEY_LEFT_ALT) || viewer_key_down(window, GLFW_KEY_RIGHT_ALT);
    const float arrow_x =
        (viewer_key_down(window, GLFW_KEY_RIGHT) ? 1.0f : 0.0f) - (viewer_key_down(window, GLFW_KEY_LEFT) ? 1.0f : 0.0f);
    if (alt)
      cam_input.move_right += arrow_x;
    else
      cam_input.turn_right = arrow_x;
    cam_input.move_right +=
        (viewer_key_down(window, GLFW_KEY_PERIOD) ? 1.0f : 0.0f) - (viewer_key_down(window, GLFW_KEY_COMMA) ? 1.0f : 0.0f);
    cam_input.move_forward +=
        (viewer_key_down(window, GLFW_KEY_UP) ? 1.0f : 0.0f) - (viewer_key_down(window, GLFW_KEY_DOWN) ? 1.0f : 0.0f);
    cam_input.look_up_key = (viewer_key_down(window, GLFW_KEY_PAGE_UP) ? 1.0f : 0.0f) -
                            (viewer_key_down(window, GLFW_KEY_PAGE_DOWN) ? 1.0f : 0.0f);
    cam_input.center_pitch = viewer_key_down(window, GLFW_KEY_END);
    cam_input.fast |= viewer_key_down(window, GLFW_KEY_LEFT_SHIFT) || viewer_key_down(window, GLFW_KEY_RIGHT_SHIFT);

    cam_input.move_forward = glm::clamp(cam_input.move_forward, -1.0f, 1.0f);
    cam_input.move_right   = glm::clamp(cam_input.move_right, -1.0f, 1.0f);
  }

  return cam_input;
}

template <typename Camera>
void viewer_draw_camera_panel(bool& camera_open, Camera& camera, Earth_nav_state& earth, GLFWwindow* window,
                              bool& mouse_captured, double& last_cursor_x, double& last_cursor_y,
                              const Viewer_camera_panel& opts)
{
  if (!camera_open)
    return;

  ImGui::SetNextWindowPos(ImVec2(12.0f, 34.0f), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2(380.0f, 400.0f), ImGuiCond_FirstUseEver);
  ImGui::Begin("Camera", &camera_open);
  ImGui::Text("Camera: x %.2f  y %.2f  z %.2f m", camera.position.x, camera.position.y, camera.position.z);
  ImGui::Text("Yaw %.1f deg  pitch %.1f deg", glm::degrees(camera.yaw_rad), glm::degrees(camera.pitch_rad));
  {
    int mode = mouse_captured ? 1 : 0;
    if (ImGui::Combo("Camera mode", &mode, "Earth\0FPV\0"))
    {
      if (mode == 1)
      {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        glfwGetCursorPos(window, &last_cursor_x, &last_cursor_y);
        mouse_captured        = true;
        earth.orbit_lmb_down  = false;
        earth.orbit_rmb_down  = false;
        earth.orbit_lmb_moved = false;
      }
      else
      {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        mouse_captured = false;
      }
    }
  }
  ImGui::SliderFloat("Fly speed (m/s)", &camera.move_speed_mps, 0.5f, opts.fly_speed_max);
  if (opts.collide)
  {
    if (opts.collide_disabled)
    {
      ImGui::BeginDisabled(*opts.collide_disabled);
      ImGui::Checkbox("Collide with walls", opts.collide);
      ImGui::EndDisabled();
      if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) && opts.collide_tooltip)
        ImGui::SetTooltip("%s", opts.collide_tooltip);
    }
    else
    {
      ImGui::Checkbox("Collide with walls", opts.collide);
      if (ImGui::IsItemHovered() && opts.collide_tooltip)
        ImGui::SetTooltip("%s", opts.collide_tooltip);
    }

    if (opts.collide_disabled && *opts.collide_disabled)
      ImGui::TextDisabled("  Collision: off (render set locked, press L)");
    else if (!*opts.collide)
      ImGui::TextDisabled("  Collision: off");
    else if (!mouse_captured)
      ImGui::TextDisabled("  Collision: on, but only FPV collides (Camera mode -> FPV)");
    else
      ImGui::TextDisabled("  Collision: active (FPV)");
  }
  ImGui::SliderFloat("Field of view (deg)", &camera.fov_y_deg, 30.0f, 110.0f);
  ImGui::SliderFloat("Look sensitivity", &camera.look_sensitivity, 0.0005f, 0.01f, "%.4f", ImGuiSliderFlags_Logarithmic);
  ImGui::Text("Orbit pivot: x %.2f  y %.2f  z %.2f m", earth.orbit_pivot.x, earth.orbit_pivot.y, earth.orbit_pivot.z);
  ImGui::Separator();
  ImGui::TextDisabled("%s", mouse_captured
                                ? "FPV: WASD move, Shift fast, mouse look, Esc or Camera mode -> Earth"
                                : "Earth: LMB orbit, RMB pan, wheel/W/S zoom; double-click or Camera mode -> FPV");
  if (opts.show_aux_help)
    ImGui::TextDisabled("Aux view (View menu): same draw set as the main camera; Earth orbit only.");
  ImGui::TextDisabled("Arrows: Up/Down move, Left/Right turn (Alt strafes)");
  ImGui::TextDisabled("PgUp/PgDn look up/down, End levels the view");
  if (opts.lock_help)
    ImGui::TextDisabled("%s", opts.lock_help);
  ImGui::End();
}

template <typename Renderer, typename Draw_options>
void viewer_draw_render_panel(bool& render_open, Draw_options& draw_opts, Renderer& renderer, glm::vec4& clear_color,
                              const Viewer_ssao_panel* ssao)
{
  if (render_open)
  {
    ImGui::SetNextWindowPos(ImVec2(12.0f, 446.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(380.0f, 420.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Render", &render_open);
    ImGui::Checkbox("Back-face culling", &draw_opts.back_face_cull);
    ImGui::Checkbox("Edges (wireframe)", &draw_opts.edges);
    ImGui::Checkbox("Headlamp (light at the camera)", &draw_opts.lighting);
    if (draw_opts.lighting)
    {
      ImGui::SliderFloat("Light radius (m)", &draw_opts.light_radius_m, 2.0f, 30.0f);
      ImGui::SliderFloat("Light intensity", &draw_opts.light_intensity, 0.0f, 3.0f);
      ImGui::SliderFloat("Ambient", &draw_opts.ambient, 0.0f, 1.0f);
    }

    ImGui::Checkbox("Grid", &draw_opts.grid);
    if (draw_opts.grid)
      ImGui::SliderFloat("Grid spacing (m)", &draw_opts.grid_spacing_m, 0.25f, 4.0f);

    if (ssao && ssao->enabled)
    {
      ImGui::Checkbox("SSAO", ssao->enabled);
      if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Screen-space ambient occlusion from the depth buffer. Darkens contacts and corners.");

      if (*ssao->enabled)
      {
        ImGui::SliderFloat("SSAO radius (m)", ssao->radius_m, 0.10f, 2.50f);
        ImGui::SliderFloat("SSAO bias (m)", ssao->bias_m, 0.005f, 0.120f);
        ImGui::SliderFloat("SSAO strength", ssao->strength, 0.0f, 1.0f);
      }
    }

    ImGui::SeparatorText("Sky");
    auto& sky_opts = renderer.sky_options();
    ImGui::Checkbox("Space sky", &sky_opts.enabled);
    if (sky_opts.enabled)
    {
      ImGui::SliderFloat("Star brightness", &sky_opts.star_brightness, 0.0f, 2.0f);
      ImGui::SliderFloat("Nebula", &sky_opts.nebula, 0.0f, 2.0f);
      ImGui::Checkbox("Planet, moon, and sun", &sky_opts.planet);
    }

    if (!sky_opts.enabled)
      ImGui::ColorEdit3("Clear", &clear_color.x);

    ImGui::End();
  }

  renderer.set_clear_color(clear_color);
}

template <typename Camera, typename Camera_input>
void viewer_apply_earth_and_camera(Earth_nav_state& earth, Camera& camera, GLFWwindow* window, float aspect,
                                   bool& mouse_captured, double& last_cursor_x, double& last_cursor_y,
                                   const Earth_pivot_pick_fn& pick_pivot, const ImGuiIO& io,
                                   const Camera_input& cam_input)
{
  earth_nav_after_imgui(earth, camera, window, aspect, mouse_captured, last_cursor_x, last_cursor_y, pick_pivot);
  if (!io.WantTextInput)
    earth_nav_keyboard_zoom(earth, camera, io, aspect, mouse_captured, viewer_key_down(window, GLFW_KEY_W),
                            viewer_key_down(window, GLFW_KEY_S), pick_pivot);
  camera.update(io.DeltaTime, cam_input);
}

} // namespace ui

} // namespace qt
