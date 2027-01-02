#pragma once

#include <webgpu/webgpu.h>

#include <geom/mesh.h>  // lesson 02
#include <render/sky.h> // lesson 02

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

// What to draw for the current mesh.
struct Draw_options
{
  bool back_face_cull = true;  // fill mode only
  bool edges          = false; // true: draw the edge list as lines instead of filled triangles
  bool depth_test     = true;  // false: no depth test or write; polygon order alone decides (painter's algorithm)

  // Headlamp: a point light at the camera, evaluated per pixel (no tessellation needed, no shadows).
  bool  lighting        = true;
  float light_radius_m  = 12.0f; // brightness falls to zero at this distance
  float light_intensity = 1.2f;
  float ambient         = 0.2f; // floor so surfaces outside the light are not black

  // Procedural grid in world space (no textures or UVs): darkens thin lines every grid_spacing_m.
  bool  grid           = true;
  float grid_spacing_m = 1.0f;
};

// Where an overlay mesh goes (see Renderer::set_overlay). The enum order is the draw order.
enum class Overlay_slot
{
  Hidden_leaves,       // translucent fill of leaves the main camera is not drawing; Aux pass only; drawn first
  Portals,             // translucent: all initial portals (lesson 07)
  Active_portals,      // translucent fill of portals of currently drawn leaves; Aux pass only
  Plane,               // translucent: the hovered node's splitting plane
  Face,                // translucent: the face under the mouse
  Outline,             // screen-space edges of that face
  Portal_edges,        // screen-space portal wires, drawn in the main and Aux passes
  Frustum,             // translucent fill of the main camera clip volume; Aux pass only
  Frustum_edges,       // screen-space edges of that volume and the camera AABB; Aux pass only
  Active_portal_edges, // screen-space active-portal edges; Aux pass only
  Hidden_leaf_edges,   // screen-space hidden-leaf outlines; Aux pass only
  Csg,                 // lesson 12: translucent fixture result of union / intersection / difference
};

// Separate uniform buffers so the main surface pass and the aux-view pass can share one submit
// (QueueWriteBuffer is applied before the command buffer runs, so one UBO would clobber the other).
enum class Uniform_bank
{
  Scene = 0,
  Aux   = 1,
};

// GPU buffers of one overlay mesh.
struct Overlay_buffers
{
  WGPUBuffer vertex{nullptr};
  WGPUBuffer index{nullptr};
  uint32_t   index_count{0};
  bool       depth_test{true}; // false: Always compare (BSP-tree hover shows through walls)
  float      alpha{0.0f};      // 0: use the slot default; otherwise overlay alpha
};

// Screen-door controls for the Portals and Active_portals overlays (fs_overlay_door).
struct Door_options
{
  float portal_alpha = 0.45f; // share of pixels kept for the Portals slot
  float active_alpha = 0.40f; // same for Active_portals
  int   cell_px      = 1;     // dither cell size in screen pixels
  int   pattern      = 0;     // 0 Bayer 4x4, 1 checker, 2 bars
};

// Highlight glow: draw the source wires, blur, then add the bloom onto the scene.
struct Bloom_options
{
  bool  enabled   = true;
  float intensity = 1.15f;
  float radius_px = 8.0f;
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

  // Same SSAO composite for the Aux pane. src_color / src_depth are the Aux pass targets; dest is the Aux display
  // texture ImGui samples. camera_pos is the Aux camera. Call after the Aux pass has ended.
  void resolve_aux_scene(WGPUCommandEncoder encoder, WGPUTextureView dest, WGPUTextureView src_color, WGPUTextureView src_depth,
                         const glm::mat4& view_proj, const glm::vec3& camera_pos, const Ssao_options& ssao, uint32_t width,
                         uint32_t height);

  // Upload vertex and index buffers, replacing any previous mesh. An empty mesh draws nothing.
  void     set_mesh(const qt::Mesh& mesh);
  uint32_t triangle_index_count() const { return m_triangle_index_count; }
  uint32_t edge_index_count() const { return m_edge_index_count; }

  void set_clear_color(const glm::vec4& color) { m_clear_color = color; }

  // Space sky backdrop. Call first in a pass, before draw(). bank 0 is the main pass, 1 the aux pass.
  qt::Sky_options& sky_options() { return m_sky.options; }
  void             draw_sky(WGPURenderPassEncoder pass, const glm::mat4& view_proj, int bank = 0);

  // Screen-door look for portal overlays.
  Door_options& door_options() { return m_door; }
  void          set_portal_wire_px(float px) { m_portal_wire_px = px > 0.25f ? px : 0.25f; }
  void          set_hidden_leaf_wire_px(float px) { m_hidden_leaf_wire_px = px > 0.25f ? px : 0.25f; }
  void          set_active_portal_wire_px(float px) { m_active_portal_wire_px = px > 0.25f ? px : 0.25f; }
  glm::vec4     get_clear_color() const { return m_clear_color; }

  // Draw the current mesh into an already-begun render pass that has a Depth32Float attachment.
  // view_proj is the full camera transform; GLM is column-major, matching WGSL mat4x4f.
  // camera_pos (world, meters) is where the headlamp sits.
  // fill_ranges (optional, filled triangles only): one draw call per range, in index order (lesson 06 draws one
  // range per leaf). Null or empty draws the whole triangle list in one call.
  void draw(WGPURenderPassEncoder pass, const glm::mat4& view_proj, const glm::vec3& camera_pos, const Draw_options& options,
            const std::vector<qt::Index_range>* fill_ranges = nullptr, Uniform_bank bank = Uniform_bank::Scene);

  // Fill nearest-surface depth for SSAO. Painter's-order draws leave depth at the far plane, so call this before the
  // scene pass when SSAO is on and depth_test is off, then load that depth in the scene pass.
  void write_ssao_depth(WGPUCommandEncoder encoder, const glm::mat4& view_proj, const glm::vec3& camera_pos,
                        const Draw_options& options, const std::vector<qt::Index_range>* fill_ranges = nullptr,
                        Uniform_bank bank = Uniform_bank::Scene);

  // Overlays (lesson 04): small meshes drawn over the scene, triangles only. Each slot holds one mesh; an empty mesh
  // clears the slot. Plane and Face are alpha blended (no depth write); Frustum is additive so overlapping faces
  // stack; Outline and Frustum_edges are opaque and unlit. Lesson 12 Csg is translucent fixture fill, drawn last.
  // depth_test false draws with Always (BSP-tree hover faces/planes show through walls). Call draw_overlays after
  // draw in the same pass, with the same view_proj,
  // camera_pos, options, and Uniform_bank: overlays use per-slot uniform buffers so each slot
  // keeps its own alpha. Queue writes apply before the pass runs.
  // alpha 0 keeps the slot default. Hidden_leaves passes the Aux pane alpha.
  void set_overlay(Overlay_slot slot, const qt::Mesh& mesh, bool depth_test = true, float alpha = 0.0f);
  void draw_overlays(WGPURenderPassEncoder pass, const glm::mat4& view_proj, const glm::vec3& camera_pos,
                     const Draw_options& options, Uniform_bank bank = Uniform_bank::Scene, uint32_t view_w = 0,
                     uint32_t view_h = 0);

  // Highlighted portal wires for the bloom source. Face outlines bloom from the Outline slot.
  void           set_glow(const qt::Mesh& mesh, bool depth_test = true);
  Bloom_options& bloom_options() { return m_bloom; }
  // After the scene or Aux pass: blur the highlight wires and add the glow onto `dest`.
  void apply_bloom(WGPUCommandEncoder encoder, WGPUTextureView dest, WGPUTextureView depth, const glm::mat4& view_proj,
                   const glm::vec3& camera_pos, const Draw_options& options, Uniform_bank bank, uint32_t view_w,
                   uint32_t view_h);

private:
  void release_scene_targets_();
  bool create_ssao_pipelines_(std::string& error);
  void release_ssao_bank_(Uniform_bank bank);
  bool ensure_ssao_bank_(Uniform_bank bank, uint32_t width, uint32_t height, WGPUTextureView depth_view,
                         WGPUTextureView color_view, std::string& error);
  bool rebuild_ssao_bind_groups_(Uniform_bank bank, WGPUTextureView depth_view, WGPUTextureView color_view, std::string& error);
  void write_ssao_uniforms_(Uniform_bank bank, const glm::mat4& view_proj, const glm::vec3& camera_pos,
                            const Ssao_options& ssao, uint32_t width, uint32_t height);
  void resolve_ssao_(WGPUCommandEncoder encoder, WGPUTextureView dest, Uniform_bank bank, const glm::mat4& view_proj,
                     const glm::vec3& camera_pos, const Ssao_options& ssao, uint32_t width, uint32_t height);
  // overlay_alpha goes in uniforms.params.w for fs_overlay (scene draw leaves it 0).
  void write_uniforms_(WGPUBuffer buffer, const glm::mat4& view_proj, const glm::vec3& camera_pos, const Draw_options& options,
                       float overlay_alpha = 0.0f, uint32_t view_w = 0, uint32_t view_h = 0, float door_x = -1.0f);
  void release_bloom_targets_();
  bool ensure_bloom_targets_(Uniform_bank bank, uint32_t width, uint32_t height);
  bool create_bloom_pipelines_(std::string& error);

  qt::Sky_renderer m_sky;
  Door_options     m_door;
  float            m_portal_wire_px{2.0f};
  float            m_hidden_leaf_wire_px{2.0f};
  float            m_active_portal_wire_px{2.5f};

  WGPUDevice        m_device{nullptr};
  WGPUQueue         m_queue{nullptr};
  WGPUTextureFormat m_surface_format{WGPUTextureFormat_Undefined};
  glm::vec4         m_clear_color{0.12f, 0.14f, 0.18f, 1.0f};

  WGPUBuffer    m_uniform_buffer[2]{nullptr, nullptr};
  WGPUBindGroup m_bind_group[2]{nullptr, nullptr};
  // Per-slot UBOs: QueueWriteBuffer applies before submit, so overlay alpha cannot share the scene bank.
  WGPUBuffer    m_overlay_uniform[2][12]{};
  WGPUBindGroup m_overlay_bind[2][12]{};

  WGPUBuffer m_vertex_buffer{nullptr};
  WGPUBuffer m_triangle_index_buffer{nullptr};
  WGPUBuffer m_edge_index_buffer{nullptr};
  uint32_t   m_triangle_index_count{0};
  uint32_t   m_edge_index_count{0};

  WGPURenderPipeline m_fill_cull_pipeline{nullptr};         // triangles, back faces culled
  WGPURenderPipeline m_fill_nocull_pipeline{nullptr};       // triangles, both sides drawn
  WGPURenderPipeline m_edge_pipeline{nullptr};              // LineList, green
  WGPURenderPipeline m_fill_cull_nodepth_pipeline{nullptr}; // as above, no depth test or write
  WGPURenderPipeline m_fill_nocull_nodepth_pipeline{nullptr};

  Overlay_buffers    m_overlays[12];                      // one per Overlay_slot
  WGPURenderPipeline m_overlay_pipeline{nullptr};         // triangles, alpha blended, depth tested, no depth write
  WGPURenderPipeline m_overlay_nodepth_pipeline{nullptr}; // same blend, depth Always
  WGPURenderPipeline m_overlay_door_pipeline{nullptr};    // screen door: opaque dithered pixels, depth tested
  WGPURenderPipeline m_overlay_add_pipeline{nullptr};     // additive blend, depth tested (frustum fill)
  WGPURenderPipeline m_overlay_add_nodepth_pipeline{nullptr};
  WGPURenderPipeline m_outline_pipeline{nullptr};         // triangles, opaque, depth tested
  WGPURenderPipeline m_outline_nodepth_pipeline{nullptr}; // opaque, depth Always
  WGPURenderPipeline m_wire_pipeline{nullptr};            // screen-space portal wires, depth tested
  WGPURenderPipeline m_wire_nodepth_pipeline{nullptr};    // same wires, depth Always

  WGPUTexture     m_depth_texture{nullptr};
  WGPUTextureView m_depth_view{nullptr};
  uint32_t        m_view_width{0};
  uint32_t        m_view_height{0};

  Bloom_options       m_bloom;
  Overlay_buffers     m_glow;
  WGPUBuffer          m_glow_uniform[2]{nullptr, nullptr};
  WGPUBindGroup       m_glow_bind[2]{nullptr, nullptr};
  WGPUBuffer          m_outline_glow_uniform[2]{nullptr, nullptr};
  WGPUBindGroup       m_outline_glow_bind[2]{nullptr, nullptr};
  WGPUBuffer          m_active_glow_uniform[2]{nullptr, nullptr};
  WGPUBindGroup       m_active_glow_bind[2]{nullptr, nullptr};
  WGPUBindGroupLayout m_uniform_bgl{nullptr};

  uint32_t        m_bloom_width[2]{0, 0};
  uint32_t        m_bloom_height[2]{0, 0};
  WGPUTexture     m_bloom_a_texture[2]{nullptr, nullptr};
  WGPUTextureView m_bloom_a_view[2]{nullptr, nullptr};
  WGPUTexture     m_bloom_b_texture[2]{nullptr, nullptr};
  WGPUTextureView m_bloom_b_view[2]{nullptr, nullptr};
  // Per bank and stage: QueueWriteBuffer applies before submit, so blur H/V and composite cannot share one UBO.
  WGPUBuffer          m_bloom_uniform[2][3]{};
  WGPUBindGroupLayout m_bloom_blur_bgl{nullptr};
  WGPUBindGroupLayout m_bloom_comp_bgl{nullptr};
  WGPUBindGroup       m_bloom_blur_h[2]{nullptr, nullptr};
  WGPUBindGroup       m_bloom_blur_v[2]{nullptr, nullptr};
  WGPUBindGroup       m_bloom_comp_bg[2]{nullptr, nullptr};
  WGPUPipelineLayout  m_bloom_blur_layout{nullptr};
  WGPUPipelineLayout  m_bloom_comp_layout{nullptr};
  WGPURenderPipeline  m_bloom_blur_pipeline{nullptr};
  WGPURenderPipeline  m_bloom_comp_pipeline{nullptr};
  WGPUSampler         m_bloom_sampler{nullptr};

  uint32_t        m_scene_width{0};
  uint32_t        m_scene_height{0};
  WGPUTexture     m_scene_color_texture{nullptr};
  WGPUTextureView m_scene_color_view{nullptr};
  // Per bank: Scene and Aux resolve in one submit, and the Aux pane size usually differs from the swapchain.
  uint32_t        m_ssao_width[2]{0, 0};
  uint32_t        m_ssao_height[2]{0, 0};
  WGPUTexture     m_ssao_texture[2]{nullptr, nullptr};
  WGPUTextureView m_ssao_view[2]{nullptr, nullptr};
  WGPUTexture     m_ssao_blur_texture[2]{nullptr, nullptr};
  WGPUTextureView m_ssao_blur_view[2]{nullptr, nullptr};
  WGPUTextureView m_ssao_src_depth[2]{nullptr, nullptr};
  WGPUTextureView m_ssao_src_color[2]{nullptr, nullptr};

  WGPUBuffer          m_ssao_uniform[2]{nullptr, nullptr};
  WGPUBindGroupLayout m_ssao_bgl{nullptr};
  WGPUBindGroupLayout m_blur_bgl{nullptr};
  WGPUBindGroupLayout m_composite_bgl{nullptr};
  WGPUBindGroup       m_ssao_bg[2]{nullptr, nullptr};
  WGPUBindGroup       m_blur_bg[2]{nullptr, nullptr};
  WGPUBindGroup       m_composite_bg[2]{nullptr, nullptr};
  WGPUPipelineLayout  m_ssao_layout{nullptr};
  WGPUPipelineLayout  m_blur_layout{nullptr};
  WGPUPipelineLayout  m_composite_layout{nullptr};
  WGPURenderPipeline  m_ssao_pipeline{nullptr};
  WGPURenderPipeline  m_blur_pipeline{nullptr};
  WGPURenderPipeline  m_composite_pipeline{nullptr};
};
