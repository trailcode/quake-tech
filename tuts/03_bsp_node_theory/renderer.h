#pragma once

#include <webgpu/webgpu.h>

#include <geom/mesh.h>  // lesson 02
#include <render/sky.h> // lesson 02

#include <glm/glm.hpp>

#include <cstdint>
#include <string>

// What to draw for the current mesh.
struct Draw_options
{
  bool back_face_cull = true;  // fill mode only
  bool edges          = false; // true: draw the edge list as lines instead of filled triangles

  // Headlamp: a point light at the camera, evaluated per pixel (no tessellation needed, no shadows).
  bool  lighting        = true;
  float light_radius_m  = 12.0f; // brightness falls to zero at this distance
  float light_intensity = 1.2f;
  float ambient         = 0.2f; // floor so surfaces outside the light are not black

  // Procedural grid in world space (no textures or UVs): darkens thin lines every grid_spacing_m.
  bool  grid           = true;
  float grid_spacing_m = 1.0f;
};

// SSAO composite controls. Radius is the hemisphere size in meters.
// player_aabb: samples inside aabb_lo/hi count as occluders. The standing box is an Aux overlay and
// does not write depth, and FPV sits inside it, so SSAO tests the box analytically.
struct Ssao_options
{
  bool      enabled     = true;
  float     radius_m    = 0.55f;
  float     bias_m      = 0.03f;
  float     strength    = 0.85f;
  bool      player_aabb = false;
  glm::vec3 aabb_lo{};
  glm::vec3 aabb_hi{};
};

// Depth-tested mesh renderer (native + Emscripten). Only the render thread may call these.
class Renderer
{
public:
  bool init(WGPUDevice device, WGPUTextureFormat surface_format, std::string& error);
  void shutdown();

  // Depth texture (Depth32Float) plus the offscreen scene color target. Call after every surface resize.
  // A zero width or height releases the textures and is not an error.
  bool            resize_depth(uint32_t width, uint32_t height, std::string& error);
  WGPUTextureView depth_view() const { return m_depth_view; }

  WGPUTextureView scene_color_view() const { return m_scene_color_view; }

  // Copy the offscreen scene onto `dest` (the swapchain view). When `ssao.enabled` is true, darken contacts from the
  // stored depth first. dest must match the surface format. Call after the scene pass has ended.
  void resolve_scene(WGPUCommandEncoder encoder, WGPUTextureView dest, const glm::mat4& view_proj, const glm::vec3& camera_pos,
                     const Ssao_options& ssao);

  // Upload vertex and index buffers, replacing any previous mesh. An empty mesh draws nothing.
  void     set_mesh(const qt::Mesh& mesh);
  uint32_t triangle_index_count() const { return m_triangle_index_count; }
  uint32_t edge_index_count() const { return m_edge_index_count; }

  void set_clear_color(const glm::vec4& color) { m_clear_color = color; }

  // Space sky backdrop. Call first in a pass, before draw(). bank 0 is the main pass, 1 the aux pass.
  qt::Sky_options& sky_options() { return m_sky.options; }
  void             draw_sky(WGPURenderPassEncoder pass, const glm::mat4& view_proj, int bank = 0);
  glm::vec4        get_clear_color() const { return m_clear_color; }

  // Draw the current mesh into an already-begun render pass that has a Depth32Float attachment.
  // view_proj is the full camera transform; GLM is column-major, matching WGSL mat4x4f.
  // camera_pos (world, meters) is where the headlamp sits.
  void draw(WGPURenderPassEncoder pass, const glm::mat4& view_proj, const glm::vec3& camera_pos, const Draw_options& options);

  // Unfilled split-plane wireframe. Empty mesh clears it. Draw after draw() in the same pass.
  void set_overlay_mesh(const qt::Mesh& mesh);
  void draw_overlay(WGPURenderPassEncoder pass, const glm::mat4& view_proj, const glm::vec3& camera_pos,
                    const Draw_options& options);

private:
  void release_scene_targets_();
  bool create_ssao_pipelines_(std::string& error);
  bool rebuild_ssao_bind_groups_(std::string& error);
  void write_ssao_uniforms_(const glm::mat4& view_proj, const glm::vec3& camera_pos, const Ssao_options& ssao);
  void write_uniforms_(WGPUBuffer buffer, const glm::mat4& view_proj, const glm::vec3& camera_pos, const Draw_options& options,
                       float overlay_alpha);

  qt::Sky_renderer m_sky;

  WGPUDevice        m_device{nullptr};
  WGPUQueue         m_queue{nullptr};
  WGPUTextureFormat m_surface_format{WGPUTextureFormat_Undefined};
  glm::vec4         m_clear_color{0.12f, 0.14f, 0.18f, 1.0f};

  WGPUBuffer    m_uniform_buffer{nullptr};
  WGPUBindGroup m_bind_group{nullptr};
  WGPUBuffer    m_overlay_uniform{nullptr};
  WGPUBindGroup m_overlay_bind{nullptr};

  WGPUBuffer m_vertex_buffer{nullptr};
  WGPUBuffer m_triangle_index_buffer{nullptr};
  WGPUBuffer m_edge_index_buffer{nullptr};
  uint32_t   m_triangle_index_count{0};
  uint32_t   m_edge_index_count{0};

  WGPURenderPipeline m_fill_cull_pipeline{nullptr};   // triangles, back faces culled
  WGPURenderPipeline m_fill_nocull_pipeline{nullptr}; // triangles, both sides drawn
  WGPURenderPipeline m_edge_pipeline{nullptr};        // LineList, green
  WGPURenderPipeline m_overlay_pipeline{nullptr};     // split-plane wireframe, no depth write

  WGPUBuffer m_overlay_vertex{nullptr};
  WGPUBuffer m_overlay_index{nullptr};
  uint32_t   m_overlay_index_count{0};

  WGPUTexture     m_depth_texture{nullptr};
  WGPUTextureView m_depth_view{nullptr};
  uint32_t        m_view_width{0};
  uint32_t        m_view_height{0};

  uint32_t        m_scene_width{0};
  uint32_t        m_scene_height{0};
  WGPUTexture     m_scene_color_texture{nullptr};
  WGPUTextureView m_scene_color_view{nullptr};
  WGPUTexture     m_ssao_texture{nullptr};
  WGPUTextureView m_ssao_view{nullptr};
  WGPUTexture     m_ssao_blur_texture{nullptr};
  WGPUTextureView m_ssao_blur_view{nullptr};

  WGPUBuffer          m_ssao_uniform{nullptr};
  WGPUBindGroupLayout m_ssao_bgl{nullptr};
  WGPUBindGroupLayout m_blur_bgl{nullptr};
  WGPUBindGroupLayout m_composite_bgl{nullptr};
  WGPUBindGroup       m_ssao_bg{nullptr};
  WGPUBindGroup       m_blur_bg{nullptr};
  WGPUBindGroup       m_composite_bg{nullptr};
  WGPUPipelineLayout  m_ssao_layout{nullptr};
  WGPUPipelineLayout  m_blur_layout{nullptr};
  WGPUPipelineLayout  m_composite_layout{nullptr};
  WGPURenderPipeline  m_ssao_pipeline{nullptr};
  WGPURenderPipeline  m_blur_pipeline{nullptr};
  WGPURenderPipeline  m_composite_pipeline{nullptr};
};
