#include <view/view_aux.h> // lesson 04

#include "imgui.h"

#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace qt
{

namespace
{
constexpr WGPUTextureFormat c_depth_format = WGPUTextureFormat_Depth32Float;

// Near/far from the world AABB in view space so zooming out does not clip the rooms.
void clip_range_for_bounds_(const glm::mat4& view, const Aabb& world, float& near_m, float& far_m)
{
  float zmin = 1.0e30f;
  float zmax = -1.0e30f;
  for (int i = 0; i < 8; ++i)
  {
    const glm::vec3 p((i & 1) != 0 ? world.hi.x : world.lo.x, (i & 2) != 0 ? world.hi.y : world.lo.y,
                      (i & 4) != 0 ? world.hi.z : world.lo.z);
    const float     z = -(view * glm::vec4(p, 1.0f)).z;
    zmin              = std::min(zmin, z);
    zmax              = std::max(zmax, z);
  }
  const float span = std::max(zmax - zmin, 1.0f);
  const float pad  = std::max(1.0f, 0.08f * span);
  if (zmax <= 0.05f)
  {
    near_m = 0.05f;
    far_m  = 500.0f;
    return;
  }

  near_m = (zmin > 0.10f) ? std::max(0.05f, 0.5f * zmin) : 0.05f;
  far_m  = std::max(near_m + 1.0f, zmax + pad);
}
}

bool View_aux::init(WGPUDevice device, WGPUTextureFormat color_format, std::string& error)
{
  if (!device)
  {
    error = "WGPUDevice is null";
    return false;
  }

  m_device       = device;
  m_color_format = color_format;
  return true;
}

void View_aux::shutdown()
{
  release_targets_();
  m_device       = nullptr;
  m_color_format = WGPUTextureFormat_Undefined;
}

void View_aux::reset_camera(const Aabb& world)
{
  m_world                = world;
  const glm::vec3 center = world.center();
  const glm::vec3 extent = world.extent();
  const float     radius = 0.5f * glm::length(extent);
  m_orbit_pivot          = center;
  m_follow_valid = false;
  m_camera.position      = center + glm::vec3(-radius * 1.6f, -radius * 1.2f, radius * 0.9f);
  m_camera.look_at(center);
}

void View_aux::follow(const glm::vec3& player_position)
{
  if (m_follow_player && m_follow_valid)
  {
    const glm::vec3 delta = player_position - m_follow_last;
    m_camera.position += delta;
    m_orbit_pivot += delta;
  }
  m_follow_last  = player_position;
  m_follow_valid = true;
}

void View_aux::release_targets_()
{
  if (m_display_view)
  {
    wgpuTextureViewRelease(m_display_view);
    m_display_view = nullptr;
  }

  if (m_display_texture)
  {
    wgpuTextureRelease(m_display_texture);
    m_display_texture = nullptr;
  }

  if (m_color_view)
  {
    wgpuTextureViewRelease(m_color_view);
    m_color_view = nullptr;
  }

  if (m_color_texture)
  {
    wgpuTextureRelease(m_color_texture);
    m_color_texture = nullptr;
  }

  if (m_depth_view)
  {
    wgpuTextureViewRelease(m_depth_view);
    m_depth_view = nullptr;
  }

  if (m_depth_texture)
  {
    wgpuTextureRelease(m_depth_texture);
    m_depth_texture = nullptr;
  }
  m_width  = 0;
  m_height = 0;
}

bool View_aux::resize_targets_(uint32_t width, uint32_t height, std::string& error)
{
  if (!m_device)
  {
    error = "View_aux not initialized";
    return false;
  }

  if (width == 0 || height == 0)
  {
    release_targets_();
    return true;
  }

  if (width == m_width && height == m_height && m_color_view && m_depth_view && m_display_view)
    return true;

  release_targets_();

  WGPUTextureDescriptor color_desc = {};
  color_desc.dimension             = WGPUTextureDimension_2D;
  color_desc.size                  = {width, height, 1};
  color_desc.format                = m_color_format;
  color_desc.mipLevelCount         = 1;
  color_desc.sampleCount           = 1;
  color_desc.usage                 = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding;
  m_color_texture                  = wgpuDeviceCreateTexture(m_device, &color_desc);
  if (!m_color_texture)
  {
    error = "Failed to create aux color texture";
    return false;
  }

  WGPUTextureViewDescriptor color_view_desc = {};
  color_view_desc.format                    = m_color_format;
  color_view_desc.dimension                 = WGPUTextureViewDimension_2D;
  color_view_desc.mipLevelCount             = 1;
  color_view_desc.arrayLayerCount           = 1;
  color_view_desc.aspect                    = WGPUTextureAspect_All;
  m_color_view                              = wgpuTextureCreateView(m_color_texture, &color_view_desc);
  if (!m_color_view)
  {
    error = "Failed to create aux color view";
    release_targets_();
    return false;
  }

  WGPUTextureDescriptor depth_desc = {};
  depth_desc.dimension             = WGPUTextureDimension_2D;
  depth_desc.size                  = {width, height, 1};
  depth_desc.format                = c_depth_format;
  depth_desc.mipLevelCount         = 1;
  depth_desc.sampleCount           = 1;
  depth_desc.usage                 = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding;
  m_depth_texture                  = wgpuDeviceCreateTexture(m_device, &depth_desc);
  if (!m_depth_texture)
  {
    error = "Failed to create aux depth texture";
    release_targets_();
    return false;
  }

  WGPUTextureViewDescriptor depth_view_desc = {};
  depth_view_desc.format                    = c_depth_format;
  depth_view_desc.dimension                 = WGPUTextureViewDimension_2D;
  depth_view_desc.mipLevelCount             = 1;
  depth_view_desc.arrayLayerCount           = 1;
  depth_view_desc.aspect                    = WGPUTextureAspect_DepthOnly;
  m_depth_view                              = wgpuTextureCreateView(m_depth_texture, &depth_view_desc);
  if (!m_depth_view)
  {
    error = "Failed to create aux depth view";
    release_targets_();
    return false;
  }

  WGPUTextureDescriptor display_desc = {};
  display_desc.dimension             = WGPUTextureDimension_2D;
  display_desc.size                  = {width, height, 1};
  display_desc.format                = m_color_format;
  display_desc.mipLevelCount         = 1;
  display_desc.sampleCount           = 1;
  display_desc.usage                 = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding;
  m_display_texture                  = wgpuDeviceCreateTexture(m_device, &display_desc);
  if (!m_display_texture)
  {
    error = "Failed to create aux display texture";
    release_targets_();
    return false;
  }

  WGPUTextureViewDescriptor display_view_desc = {};
  display_view_desc.format                    = m_color_format;
  display_view_desc.dimension                 = WGPUTextureViewDimension_2D;
  display_view_desc.mipLevelCount             = 1;
  display_view_desc.arrayLayerCount           = 1;
  display_view_desc.aspect                    = WGPUTextureAspect_All;
  m_display_view                              = wgpuTextureCreateView(m_display_texture, &display_view_desc);
  if (!m_display_view)
  {
    error = "Failed to create aux display view";
    release_targets_();
    return false;
  }

  m_width  = width;
  m_height = height;
  return true;
}

glm::mat4 View_aux::view_proj() const
{
  const float     aspect = (m_height > 0) ? static_cast<float>(m_width) / static_cast<float>(m_height) : 1.0f;
  const glm::mat4 view   = m_camera.view();
  float           near_m = m_camera.near_m;
  float           far_m  = m_camera.far_m;
  clip_range_for_bounds_(view, m_world, near_m, far_m);
  return glm::perspectiveRH_ZO(glm::radians(m_camera.fov_y_deg), aspect, near_m, far_m) * view;
}

bool View_aux::image_ray_(float screen_x, float screen_y, glm::vec3& origin, glm::vec3& direction) const
{
  if (m_image_size_x <= 0.0f || m_image_size_y <= 0.0f)
    return false;

  const float u     = (screen_x - m_image_min_x) / m_image_size_x;
  const float v     = (screen_y - m_image_min_y) / m_image_size_y;
  const float ndc_x = 2.0f * u - 1.0f;
  const float ndc_y = 1.0f - 2.0f * v;

  const glm::mat4 inverse = glm::inverse(view_proj());
  const glm::vec4 near_h  = inverse * glm::vec4(ndc_x, ndc_y, 0.0f, 1.0f);
  const glm::vec4 far_h   = inverse * glm::vec4(ndc_x, ndc_y, 1.0f, 1.0f);
  const glm::vec3 near_p  = glm::vec3(near_h) / near_h.w;
  const glm::vec3 far_p   = glm::vec3(far_h) / far_h.w;
  origin                  = near_p;
  direction               = glm::normalize(far_p - near_p);
  return true;
}

bool View_aux::screen_ray(float screen_x, float screen_y, glm::vec3& origin, glm::vec3& direction) const
{
  if (screen_x < m_image_min_x || screen_y < m_image_min_y || screen_x > m_image_min_x + m_image_size_x ||
      screen_y > m_image_min_y + m_image_size_y)
    return false;

  return image_ray_(screen_x, screen_y, origin, direction);
}

void View_aux::draw_gui(const char* title, bool enable_nav,
                        const std::function<bool(float screen_x, float screen_y, glm::vec3& out)>& pick_pivot)
{
  m_hovered = false;
  if (!m_open)
  {
    m_orbit_lmb_down = false;
    m_orbit_rmb_down = false;
    m_pan_grab_ok    = false;
    return;
  }

  ImGui::SetNextWindowSize(ImVec2(420.0f, 320.0f), ImGuiCond_FirstUseEver);
  if (!ImGui::Begin(title, &m_open))
  {
    ImGui::End();
    m_orbit_lmb_down = false;
    m_orbit_rmb_down = false;
    m_pan_grab_ok    = false;
    return;
  }

  ImGui::Checkbox("Follow player", &m_follow_player);
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("Pan this view with the player so the player stays in the same place.");
  ImGui::Checkbox("Back-face culling", &m_back_face_cull);
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("Drop wall backs so an outside orbit reads as a dollhouse. Independent of Render.");
  ImGui::Checkbox("Camera frustum", &m_show_frustum);
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("Main camera clip volume. Drawn only in this pane (the eye sits inside it).");

  ImGui::SameLine();
  ImGui::Checkbox("Active portals", &m_show_active_portals);
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("Portals of the leaves the main camera is drawing. This pane only.\n"
                      "With Portal frustum cull on: blue/white meet the view cone; orange miss it.");

  ImGui::SameLine();
  ImGui::BeginDisabled(!m_show_active_portals);
  ImGui::SetNextItemWidth(110.0f);
  ImGui::SliderFloat("Edge px", &m_portal_edge_px, 0.5f, 8.0f, "%.1f");
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("White edge width of active portals, in pixels.");
  ImGui::EndDisabled();

  ImGui::Checkbox("Hidden leaves", &m_show_hidden_leaves);
  if (ImGui::IsItemHovered())
    ImGui::SetTooltip("Leaves the main camera is not drawing. This pane only, one shared color.");

  if (m_show_hidden_leaves)
  {
    ImGui::SameLine();
    ImGui::SetNextItemWidth(140.0f);
    ImGui::ColorEdit3("##hidden_leaf_color", &m_hidden_leaf_color.x, ImGuiColorEditFlags_NoInputs);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(110.0f);
    ImGui::SliderFloat("Alpha", &m_hidden_leaf_alpha, 0.05f, 0.85f, "%.2f");
    ImGui::Checkbox("Hidden leaf outlines", &m_show_hidden_leaf_outlines);
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip("Screen-space edges of the hidden leaves. This pane only.");

    if (m_show_hidden_leaf_outlines)
    {
      ImGui::SameLine();
      ImGui::SetNextItemWidth(140.0f);
      ImGui::ColorEdit3("##hidden_leaf_outline_color", &m_hidden_leaf_outline_color.x, ImGuiColorEditFlags_NoInputs);
      ImGui::SameLine();
      ImGui::SetNextItemWidth(110.0f);
      ImGui::SliderFloat("Outline px", &m_hidden_leaf_outline_px, 0.5f, 8.0f, "%.1f");
      if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Hidden-leaf edge width, in pixels (default 2).");
    }
  }

  const ImVec2   content = ImGui::GetContentRegionAvail();
  const uint32_t want_w  = static_cast<uint32_t>(std::max(1.0f, std::floor(content.x)));
  const uint32_t want_h  = static_cast<uint32_t>(std::max(1.0f, std::floor(content.y)));
  std::string    err;
  if (!resize_targets_(want_w, want_h, err))
    std::fprintf(stderr, "Aux view resize failed: %s\n", err.c_str());

  const ImVec2 image_pos = ImGui::GetCursorScreenPos();
  m_image_min_x          = image_pos.x;
  m_image_min_y          = image_pos.y;
  m_image_size_x         = static_cast<float>(m_width);
  m_image_size_y         = static_cast<float>(m_height);

  const ImVec2 image_size(static_cast<float>(m_width > 0 ? m_width : want_w),
                          static_cast<float>(m_height > 0 ? m_height : want_h));
  // InvisibleButton owns LMB/RMB so the window does not drag while orbiting or panning.
  ImGui::InvisibleButton("##aux_view", image_size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
  ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
  if (m_display_view && m_width > 0 && m_height > 0)
  {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)m_display_view), image_pos,
                 ImVec2(image_pos.x + image_size.x, image_pos.y + image_size.y));
  }

  m_hovered   = ImGui::IsItemHovered();
  ImGuiIO& io = ImGui::GetIO();

  // Only navigate when Earth mode asked for it and the pointer is over the image (or a drag started there).
  // Hover-alone must not steal W/S from the main Earth camera.
  if (!enable_nav)
  {
    m_orbit_lmb_down = false;
    m_orbit_rmb_down = false;
    m_pan_grab_ok    = false;
    ImGui::End();
    return;
  }

  if (m_hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
  {
    m_orbit_lmb_down  = true;
    m_orbit_lmb_moved = false;
    m_orbit_last_x    = io.MousePos.x;
    m_orbit_last_y    = io.MousePos.y;
    glm::vec3 hit;
    if (pick_pivot && pick_pivot(io.MousePos.x, io.MousePos.y, hit))
      m_orbit_pivot = hit;
  }

  if (m_orbit_lmb_down && ImGui::IsMouseDown(ImGuiMouseButton_Left))
  {
    const float dx = io.MousePos.x - m_orbit_last_x;
    const float dy = io.MousePos.y - m_orbit_last_y;
    if (dx * dx + dy * dy > 4.0f)
      m_orbit_lmb_moved = true;

    if (m_orbit_lmb_moved)
      m_camera.orbit_around(m_orbit_pivot, dx, dy);
    m_orbit_last_x = io.MousePos.x;
    m_orbit_last_y = io.MousePos.y;
  }

  if (ImGui::IsMouseReleased(ImGuiMouseButton_Left))
    m_orbit_lmb_down = false;

  if (m_hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
  {
    m_orbit_rmb_down = true;
    m_orbit_last_x   = io.MousePos.x;
    m_orbit_last_y   = io.MousePos.y;
    begin_pan_(io.MousePos.x, io.MousePos.y, pick_pivot);
  }

  if (m_orbit_rmb_down && ImGui::IsMouseDown(ImGuiMouseButton_Right))
  {
    const float dx = io.MousePos.x - m_orbit_last_x;
    const float dy = io.MousePos.y - m_orbit_last_y;
    drag_pan_(io.MousePos.x, io.MousePos.y, dx, dy);
    m_orbit_last_x = io.MousePos.x;
    m_orbit_last_y = io.MousePos.y;
  }

  if (ImGui::IsMouseReleased(ImGuiMouseButton_Right))
  {
    m_orbit_rmb_down = false;
    m_pan_grab_ok    = false;
  }

  if (m_hovered && io.MouseWheel != 0.0f)
    m_camera.zoom_toward(m_orbit_pivot, std::exp(-io.MouseWheel * 0.15f));

  ImGui::End();
}

bool View_aux::hit_plane_(float screen_x, float screen_y, const glm::vec3& normal, float plane_d, glm::vec3& out) const
{
  glm::vec3 origin, direction;
  if (!image_ray_(screen_x, screen_y, origin, direction))
    return false;

  const float denom = glm::dot(direction, normal);
  if (std::fabs(denom) < 1.0e-6f)
    return false;

  // Intersect from the camera so a grab plane between the eye and the near origin still counts.
  const float t = (plane_d - glm::dot(m_camera.position, normal)) / denom;
  if (t < 0.0f)
    return false;

  out = m_camera.position + direction * t;
  return true;
}

void View_aux::begin_pan_(float screen_x, float screen_y,
                          const std::function<bool(float screen_x, float screen_y, glm::vec3& out)>& pick_pivot)
{
  m_pan_grab_ok = false;

  glm::vec3  hit;
  const bool geometry = pick_pivot && pick_pivot(screen_x, screen_y, hit);
  if (geometry)
  {
    m_pan_grab    = hit;
    m_pan_plane_n = m_camera.forward();
    m_pan_plane_d = glm::dot(m_pan_plane_n, hit);
    m_pan_grab_ok = true;
    return;
  }

  const glm::vec3 xy_n(0.0f, 0.0f, 1.0f);
  const float     xy_d = m_world.center().z;
  if (hit_plane_(screen_x, screen_y, xy_n, xy_d, hit))
  {
    m_pan_grab    = hit;
    m_pan_plane_n = xy_n;
    m_pan_plane_d = xy_d;
    m_pan_grab_ok = true;
    return;
  }

  glm::vec3 origin, direction;
  if (!image_ray_(screen_x, screen_y, origin, direction))
    return;

  const float dist = std::max(Camera::c_orbit_min_distance_m, glm::length(m_orbit_pivot - m_camera.position));
  hit              = m_camera.position + direction * dist;
  m_pan_grab       = hit;
  m_pan_plane_n    = m_camera.forward();
  m_pan_plane_d    = glm::dot(m_pan_plane_n, hit);
  m_pan_grab_ok    = true;
}

void View_aux::drag_pan_(float screen_x, float screen_y, float dx, float dy)
{
  if (!m_pan_grab_ok)
  {
    const float dist = std::max(Camera::c_orbit_min_distance_m, glm::length(m_camera.position - m_orbit_pivot));
    m_camera.pan_along_view(m_orbit_pivot, dx, dy, 0.0015f * dist);
    return;
  }

  for (int i = 0; i < 4; ++i)
  {
    glm::vec3 hit;
    if (!hit_plane_(screen_x, screen_y, m_pan_plane_n, m_pan_plane_d, hit))
      return;

    const glm::vec3 delta = m_pan_grab - hit;
    if (glm::dot(delta, delta) < 1.0e-10f)
      return;

    m_camera.position += delta;
    m_orbit_pivot += delta;
  }
}

WGPURenderPassEncoder View_aux::begin_pass(WGPUCommandEncoder encoder, const glm::vec4& clear_color)
{
  if (!encoder || !has_target())
    return nullptr;

  WGPURenderPassColorAttachment color = {};
  color.depthSlice                    = WGPU_DEPTH_SLICE_UNDEFINED;
  color.loadOp                        = WGPULoadOp_Clear;
  color.storeOp                       = WGPUStoreOp_Store;
  color.clearValue = {clear_color.r * clear_color.a, clear_color.g * clear_color.a, clear_color.b * clear_color.a,
                      clear_color.a};
  color.view       = m_color_view;

  WGPURenderPassDepthStencilAttachment depth = {};
  depth.view                                 = m_depth_view;
  depth.depthLoadOp                          = WGPULoadOp_Clear;
  depth.depthStoreOp                         = WGPUStoreOp_Store;
  depth.depthClearValue                      = 1.0f;
  depth.depthReadOnly                        = false;

  WGPURenderPassDescriptor desc = {};
  desc.colorAttachmentCount     = 1;
  desc.colorAttachments         = &color;
  desc.depthStencilAttachment   = &depth;
  return wgpuCommandEncoderBeginRenderPass(encoder, &desc);
}

void View_aux::end_pass(WGPURenderPassEncoder pass)
{
  if (!pass)
    return;

  wgpuRenderPassEncoderEnd(pass);
  wgpuRenderPassEncoderRelease(pass);
}

} // namespace qt
