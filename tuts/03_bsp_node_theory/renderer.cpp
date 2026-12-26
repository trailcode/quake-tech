#include "renderer.h"

#include <glm/gtc/matrix_inverse.hpp>

#include <cassert>
#include <cstdio>
#include <cstddef>

namespace
{
constexpr WGPUTextureFormat c_depth_format = WGPUTextureFormat_Depth32Float;

constexpr WGPUTextureFormat c_ssao_format = WGPUTextureFormat_R8Unorm;

struct Ssao_uniforms_gpu
{
  glm::mat4 view_proj;
  glm::mat4 inv_view_proj;
  glm::vec4 camera_pos; // xyz eye (m)
  glm::vec4 params;     // x width, y height, z radius (m), w bias (m)
  glm::vec4 extra;      // x ssao on, y strength, z player aabb on
  glm::vec4 aabb_lo;    // xyz standing player box min (m)
  glm::vec4 aabb_hi;    // xyz standing player box max (m)
};
static_assert(sizeof(Ssao_uniforms_gpu) == 208, "Ssao_uniforms_gpu must match the WGSL SsaoUniforms layout");

// Mirrors `struct Uniforms` in the shader below (all vec4 / mat4, so no padding surprises).
struct Uniforms_gpu
{
  glm::mat4 view_proj;
  glm::vec4 camera_pos_radius;   // xyz camera position (m), w light radius (m)
  glm::vec4 light_color_ambient; // rgb light color * intensity, w ambient
  glm::vec4 params;              // x grid strength (0 = off), y grid spacing (m), z lighting on (0 or 1), w overlay alpha
};
static_assert(sizeof(Uniforms_gpu) == 112, "Uniforms_gpu must match the WGSL Uniforms layout");

extern const char* c_shader_wgsl;
extern const char* c_ssao_wgsl;
extern const char* c_blur_wgsl;
extern const char* c_composite_wgsl;
WGPUShaderModule   create_shader_module_(WGPUDevice device, const char* code);
WGPURenderPipeline create_fullscreen_pipeline_(WGPUDevice device, WGPUPipelineLayout layout, WGPUShaderModule shader,
                                               const char* fs_entry, WGPUTextureFormat color_format);
WGPUBuffer         create_buffer_(WGPUDevice device, WGPUQueue queue, WGPUBufferUsage usage, const void* data, size_t bytes);
WGPURenderPipeline create_pipeline_(WGPUDevice device, WGPUPipelineLayout layout, WGPUShaderModule shader, const char* fs_entry,
                                    WGPUPrimitiveTopology topology, WGPUCullMode cull, const WGPUVertexBufferLayout& vbl,
                                    WGPUTextureFormat color_format, bool overlay = false);
} // namespace

bool Renderer::init(WGPUDevice device, WGPUTextureFormat surface_format, std::string& error)
{
  if (!device)
  {
    error = "WGPUDevice is null";
    return false;
  }

  m_device         = device;
  m_queue          = wgpuDeviceGetQueue(m_device);
  m_surface_format = surface_format;

  WGPUShaderModule shader = create_shader_module_(m_device, c_shader_wgsl);
  if (!shader)
  {
    error = "Failed to create WGSL shader module";
    return false;
  }

  WGPUBufferDescriptor ubo_desc = {};
  ubo_desc.usage                = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
  ubo_desc.size                 = sizeof(Uniforms_gpu);
  ubo_desc.mappedAtCreation     = false;
  m_uniform_buffer              = wgpuDeviceCreateBuffer(m_device, &ubo_desc);
  m_overlay_uniform             = wgpuDeviceCreateBuffer(m_device, &ubo_desc);

  WGPUBindGroupLayoutEntry bgl_entry = {};
  bgl_entry.binding                  = 0;
  bgl_entry.visibility               = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment;
  bgl_entry.buffer.type              = WGPUBufferBindingType_Uniform;
  bgl_entry.buffer.minBindingSize    = sizeof(Uniforms_gpu);

  WGPUBindGroupLayoutDescriptor bgl_desc = {};
  bgl_desc.entryCount                    = 1;
  bgl_desc.entries                       = &bgl_entry;
  WGPUBindGroupLayout bgl                = wgpuDeviceCreateBindGroupLayout(m_device, &bgl_desc);

  WGPUBindGroupEntry bg_entry = {};
  bg_entry.binding            = 0;
  bg_entry.buffer             = m_uniform_buffer;
  bg_entry.offset             = 0;
  bg_entry.size               = sizeof(Uniforms_gpu);

  WGPUBindGroupDescriptor bg_desc = {};
  bg_desc.layout                  = bgl;
  bg_desc.entryCount              = 1;
  bg_desc.entries                 = &bg_entry;
  m_bind_group                    = wgpuDeviceCreateBindGroup(m_device, &bg_desc);

  WGPUBindGroupEntry overlay_entry = {};
  overlay_entry.binding            = 0;
  overlay_entry.buffer             = m_overlay_uniform;
  overlay_entry.offset             = 0;
  overlay_entry.size               = sizeof(Uniforms_gpu);

  WGPUBindGroupDescriptor overlay_desc = {};
  overlay_desc.layout                  = bgl;
  overlay_desc.entryCount              = 1;
  overlay_desc.entries                 = &overlay_entry;
  m_overlay_bind                       = wgpuDeviceCreateBindGroup(m_device, &overlay_desc);

  WGPUPipelineLayoutDescriptor pll_desc = {};
  pll_desc.bindGroupLayoutCount         = 1;
  pll_desc.bindGroupLayouts             = &bgl;
  WGPUPipelineLayout pipeline_layout    = wgpuDeviceCreatePipelineLayout(m_device, &pll_desc);

  // Vertex layout matches Vertex in geom_polygon.h: position, color, normal (36 bytes).
  WGPUVertexAttribute attrs[3] = {};
  attrs[0].format              = WGPUVertexFormat_Float32x3;
  attrs[0].offset              = offsetof(qt::Vertex, position);
  attrs[0].shaderLocation      = 0;
  attrs[1].format              = WGPUVertexFormat_Float32x3;
  attrs[1].offset              = offsetof(qt::Vertex, color);
  attrs[1].shaderLocation      = 1;
  attrs[2].format              = WGPUVertexFormat_Float32x3;
  attrs[2].offset              = offsetof(qt::Vertex, normal);
  attrs[2].shaderLocation      = 2;

  WGPUVertexBufferLayout vbl = {};
  vbl.arrayStride            = sizeof(qt::Vertex);
  vbl.stepMode               = WGPUVertexStepMode_Vertex;
  vbl.attributeCount         = 3;
  vbl.attributes             = attrs;

  m_fill_cull_pipeline   = create_pipeline_(m_device, pipeline_layout, shader, "fs_fill", WGPUPrimitiveTopology_TriangleList,
                                            WGPUCullMode_Back, vbl, m_surface_format);
  m_fill_nocull_pipeline = create_pipeline_(m_device, pipeline_layout, shader, "fs_fill", WGPUPrimitiveTopology_TriangleList,
                                            WGPUCullMode_None, vbl, m_surface_format);
  m_edge_pipeline        = create_pipeline_(m_device, pipeline_layout, shader, "fs_edge", WGPUPrimitiveTopology_LineList,
                                            WGPUCullMode_None, vbl, m_surface_format);
  m_overlay_pipeline     = create_pipeline_(m_device, pipeline_layout, shader, "fs_overlay", WGPUPrimitiveTopology_LineList,
                                            WGPUCullMode_None, vbl, m_surface_format, true);

  wgpuPipelineLayoutRelease(pipeline_layout);
  wgpuBindGroupLayoutRelease(bgl);
  wgpuShaderModuleRelease(shader);

  if (!m_fill_cull_pipeline || !m_fill_nocull_pipeline || !m_edge_pipeline || !m_overlay_pipeline || !m_uniform_buffer ||
      !m_bind_group || !m_overlay_uniform || !m_overlay_bind)
  {
    error = "Failed to create WebGPU mesh pipeline resources";
    shutdown();
    return false;
  }

  if (!create_ssao_pipelines_(error))
  {
    shutdown();
    return false;
  }

  return true;
}

void Renderer::shutdown()
{
  m_sky.shutdown();
  release_scene_targets_();

  if (m_composite_pipeline)
  {
    wgpuRenderPipelineRelease(m_composite_pipeline);
    m_composite_pipeline = nullptr;
  }

  if (m_blur_pipeline)
  {
    wgpuRenderPipelineRelease(m_blur_pipeline);
    m_blur_pipeline = nullptr;
  }

  if (m_ssao_pipeline)
  {
    wgpuRenderPipelineRelease(m_ssao_pipeline);
    m_ssao_pipeline = nullptr;
  }

  if (m_composite_layout)
  {
    wgpuPipelineLayoutRelease(m_composite_layout);
    m_composite_layout = nullptr;
  }

  if (m_blur_layout)
  {
    wgpuPipelineLayoutRelease(m_blur_layout);
    m_blur_layout = nullptr;
  }

  if (m_ssao_layout)
  {
    wgpuPipelineLayoutRelease(m_ssao_layout);
    m_ssao_layout = nullptr;
  }

  if (m_composite_bgl)
  {
    wgpuBindGroupLayoutRelease(m_composite_bgl);
    m_composite_bgl = nullptr;
  }

  if (m_blur_bgl)
  {
    wgpuBindGroupLayoutRelease(m_blur_bgl);
    m_blur_bgl = nullptr;
  }

  if (m_ssao_bgl)
  {
    wgpuBindGroupLayoutRelease(m_ssao_bgl);
    m_ssao_bgl = nullptr;
  }

  if (m_ssao_uniform)
  {
    wgpuBufferRelease(m_ssao_uniform);
    m_ssao_uniform = nullptr;
  }

  if (m_overlay_index)
  {
    wgpuBufferRelease(m_overlay_index);
    m_overlay_index = nullptr;
  }

  if (m_overlay_vertex)
  {
    wgpuBufferRelease(m_overlay_vertex);
    m_overlay_vertex = nullptr;
  }
  m_overlay_index_count = 0;

  if (m_overlay_pipeline)
  {
    wgpuRenderPipelineRelease(m_overlay_pipeline);
    m_overlay_pipeline = nullptr;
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

  if (m_edge_index_buffer)
  {
    wgpuBufferRelease(m_edge_index_buffer);
    m_edge_index_buffer = nullptr;
  }

  if (m_triangle_index_buffer)
  {
    wgpuBufferRelease(m_triangle_index_buffer);
    m_triangle_index_buffer = nullptr;
  }

  if (m_vertex_buffer)
  {
    wgpuBufferRelease(m_vertex_buffer);
    m_vertex_buffer = nullptr;
  }
  m_triangle_index_count = 0;
  m_edge_index_count     = 0;

  if (m_edge_pipeline)
  {
    wgpuRenderPipelineRelease(m_edge_pipeline);
    m_edge_pipeline = nullptr;
  }

  if (m_fill_nocull_pipeline)
  {
    wgpuRenderPipelineRelease(m_fill_nocull_pipeline);
    m_fill_nocull_pipeline = nullptr;
  }

  if (m_fill_cull_pipeline)
  {
    wgpuRenderPipelineRelease(m_fill_cull_pipeline);
    m_fill_cull_pipeline = nullptr;
  }

  if (m_overlay_bind)
  {
    wgpuBindGroupRelease(m_overlay_bind);
    m_overlay_bind = nullptr;
  }

  if (m_bind_group)
  {
    wgpuBindGroupRelease(m_bind_group);
    m_bind_group = nullptr;
  }

  if (m_overlay_uniform)
  {
    wgpuBufferRelease(m_overlay_uniform);
    m_overlay_uniform = nullptr;
  }

  if (m_uniform_buffer)
  {
    wgpuBufferRelease(m_uniform_buffer);
    m_uniform_buffer = nullptr;
  }

  if (m_queue)
  {
    wgpuQueueRelease(m_queue);
    m_queue = nullptr;
  }

  m_device = nullptr;
}

bool Renderer::resize_depth(uint32_t width, uint32_t height, std::string& error)
{
  assert(m_device && "resize_depth before init");

  release_scene_targets_();

  if (width == 0 || height == 0)
    return true;

  auto make_tex = [&](WGPUTextureFormat format, WGPUTextureUsage usage, const char* fail) -> WGPUTexture
  {
    WGPUTextureDescriptor tex_desc   = {};
    tex_desc.usage                   = usage;
    tex_desc.dimension               = WGPUTextureDimension_2D;
    tex_desc.size.width              = width;
    tex_desc.size.height             = height;
    tex_desc.size.depthOrArrayLayers = 1;
    tex_desc.format                  = format;
    tex_desc.mipLevelCount           = 1;
    tex_desc.sampleCount             = 1;
    WGPUTexture tex                  = wgpuDeviceCreateTexture(m_device, &tex_desc);
    if (!tex)
      error = fail;
    return tex;
  };

  auto make_view = [&](WGPUTexture tex, WGPUTextureFormat format, WGPUTextureAspect aspect, const char* fail) -> WGPUTextureView
  {
    WGPUTextureViewDescriptor view_desc = {};
    view_desc.format                    = format;
    view_desc.dimension                 = WGPUTextureViewDimension_2D;
    view_desc.baseMipLevel              = 0;
    view_desc.mipLevelCount             = 1;
    view_desc.baseArrayLayer            = 0;
    view_desc.arrayLayerCount           = 1;
    view_desc.aspect                    = aspect;
    WGPUTextureView view                = wgpuTextureCreateView(tex, &view_desc);
    if (!view)
      error = fail;
    return view;
  };

  m_depth_texture = make_tex(c_depth_format, WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding,
                             "Failed to create depth texture");
  if (!m_depth_texture)
    return false;

  m_depth_view = make_view(m_depth_texture, c_depth_format, WGPUTextureAspect_DepthOnly, "Failed to create depth texture view");
  if (!m_depth_view)
  {
    release_scene_targets_();
    return false;
  }

  m_scene_color_texture = make_tex(m_surface_format, WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding,
                                   "Failed to create scene color texture");
  if (!m_scene_color_texture)
  {
    release_scene_targets_();
    return false;
  }

  m_scene_color_view =
      make_view(m_scene_color_texture, m_surface_format, WGPUTextureAspect_All, "Failed to create scene color view");
  if (!m_scene_color_view)
  {
    release_scene_targets_();
    return false;
  }

  m_ssao_texture = make_tex(c_ssao_format, WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding,
                            "Failed to create SSAO texture");
  if (!m_ssao_texture)
  {
    release_scene_targets_();
    return false;
  }

  m_ssao_view = make_view(m_ssao_texture, c_ssao_format, WGPUTextureAspect_All, "Failed to create SSAO view");
  if (!m_ssao_view)
  {
    release_scene_targets_();
    return false;
  }

  m_ssao_blur_texture = make_tex(c_ssao_format, WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding,
                                 "Failed to create SSAO blur texture");
  if (!m_ssao_blur_texture)
  {
    release_scene_targets_();
    return false;
  }

  m_ssao_blur_view = make_view(m_ssao_blur_texture, c_ssao_format, WGPUTextureAspect_All, "Failed to create SSAO blur view");
  if (!m_ssao_blur_view)
  {
    release_scene_targets_();
    return false;
  }

  m_scene_width  = width;
  m_scene_height = height;
  m_view_width   = width;
  m_view_height  = height;
  if (!rebuild_ssao_bind_groups_(error))
  {
    release_scene_targets_();
    return false;
  }

  return true;
}

void Renderer::draw_sky(WGPURenderPassEncoder pass, const glm::mat4& view_proj, int bank)
{
  // Created on first use so lessons do not need an init hook.
  if (!m_sky.ready() && m_device)
  {
    std::string error;
    m_sky.init(m_device, m_surface_format, error);
    if (!m_sky.ready())
    {
      std::fprintf(stderr, "Sky disabled: %s\n", error.c_str());
      m_sky.options.enabled = false;
    }
  }
  m_sky.draw(pass, view_proj, bank);
}

void Renderer::set_mesh(const qt::Mesh& mesh)
{
  assert(m_device && "set_mesh before init");

  if (m_edge_index_buffer)
    wgpuBufferRelease(m_edge_index_buffer);

  if (m_triangle_index_buffer)
    wgpuBufferRelease(m_triangle_index_buffer);

  if (m_vertex_buffer)
    wgpuBufferRelease(m_vertex_buffer);
  m_edge_index_buffer     = nullptr;
  m_triangle_index_buffer = nullptr;
  m_vertex_buffer         = nullptr;
  m_triangle_index_count  = 0;
  m_edge_index_count      = 0;

  if (mesh.vertices.empty() || mesh.triangle_indices.empty())
    return;

  m_vertex_buffer = create_buffer_(m_device, m_queue, WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst, mesh.vertices.data(),
                                   mesh.vertices.size() * sizeof(qt::Vertex));
  m_triangle_index_buffer = create_buffer_(m_device, m_queue, WGPUBufferUsage_Index | WGPUBufferUsage_CopyDst,
                                           mesh.triangle_indices.data(), mesh.triangle_indices.size() * sizeof(uint32_t));
  m_edge_index_buffer     = create_buffer_(m_device, m_queue, WGPUBufferUsage_Index | WGPUBufferUsage_CopyDst,
                                           mesh.edge_indices.data(), mesh.edge_indices.size() * sizeof(uint32_t));

  m_triangle_index_count = static_cast<uint32_t>(mesh.triangle_indices.size());
  m_edge_index_count     = static_cast<uint32_t>(mesh.edge_indices.size());
}

void Renderer::write_uniforms_(WGPUBuffer buffer, const glm::mat4& view_proj, const glm::vec3& camera_pos,
                               const Draw_options& options, float overlay_alpha)
{
  // GLM is column-major; WGSL mat4x4f expects the same layout.
  Uniforms_gpu u;
  u.view_proj           = view_proj;
  u.camera_pos_radius   = glm::vec4(camera_pos, options.light_radius_m);
  u.light_color_ambient = glm::vec4(glm::vec3(options.light_intensity), options.ambient);
  u.params = glm::vec4(options.grid ? 0.35f : 0.0f, options.grid_spacing_m, options.lighting ? 1.0f : 0.0f, overlay_alpha);
  wgpuQueueWriteBuffer(m_queue, buffer, 0, &u, sizeof(u));
}

void Renderer::draw(WGPURenderPassEncoder pass, const glm::mat4& view_proj, const glm::vec3& camera_pos,
                    const Draw_options& options)
{
  if (!pass || !m_vertex_buffer)
    return;

  write_uniforms_(m_uniform_buffer, view_proj, camera_pos, options, 0.0f);

  wgpuRenderPassEncoderSetBindGroup(pass, 0, m_bind_group, 0, nullptr);
  wgpuRenderPassEncoderSetVertexBuffer(pass, 0, m_vertex_buffer, 0, WGPU_WHOLE_SIZE);

  if (options.edges)
  {
    wgpuRenderPassEncoderSetPipeline(pass, m_edge_pipeline);
    wgpuRenderPassEncoderSetIndexBuffer(pass, m_edge_index_buffer, WGPUIndexFormat_Uint32, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderDrawIndexed(pass, m_edge_index_count, 1, 0, 0, 0);
  }
  else
  {
    wgpuRenderPassEncoderSetPipeline(pass, options.back_face_cull ? m_fill_cull_pipeline : m_fill_nocull_pipeline);
    wgpuRenderPassEncoderSetIndexBuffer(pass, m_triangle_index_buffer, WGPUIndexFormat_Uint32, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderDrawIndexed(pass, m_triangle_index_count, 1, 0, 0, 0);
  }
}

void Renderer::set_overlay_mesh(const qt::Mesh& mesh)
{
  assert(m_device && "set_overlay_mesh before init");

  if (m_overlay_index)
    wgpuBufferRelease(m_overlay_index);

  if (m_overlay_vertex)
    wgpuBufferRelease(m_overlay_vertex);
  m_overlay_index       = nullptr;
  m_overlay_vertex      = nullptr;
  m_overlay_index_count = 0;

  if (mesh.vertices.empty() || mesh.edge_indices.empty())
    return;

  m_overlay_vertex = create_buffer_(m_device, m_queue, WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst, mesh.vertices.data(),
                                    mesh.vertices.size() * sizeof(qt::Vertex));
  m_overlay_index  = create_buffer_(m_device, m_queue, WGPUBufferUsage_Index | WGPUBufferUsage_CopyDst, mesh.edge_indices.data(),
                                    mesh.edge_indices.size() * sizeof(uint32_t));
  m_overlay_index_count = static_cast<uint32_t>(mesh.edge_indices.size());
}

void Renderer::draw_overlay(WGPURenderPassEncoder pass, const glm::mat4& view_proj, const glm::vec3& camera_pos,
                            const Draw_options& options)
{
  if (!pass || !m_overlay_vertex || m_overlay_index_count == 0)
    return;

  write_uniforms_(m_overlay_uniform, view_proj, camera_pos, options, 1.0f);
  wgpuRenderPassEncoderSetBindGroup(pass, 0, m_overlay_bind, 0, nullptr);
  wgpuRenderPassEncoderSetPipeline(pass, m_overlay_pipeline);
  wgpuRenderPassEncoderSetVertexBuffer(pass, 0, m_overlay_vertex, 0, WGPU_WHOLE_SIZE);
  wgpuRenderPassEncoderSetIndexBuffer(pass, m_overlay_index, WGPUIndexFormat_Uint32, 0, WGPU_WHOLE_SIZE);
  wgpuRenderPassEncoderDrawIndexed(pass, m_overlay_index_count, 1, 0, 0, 0);
}

namespace
{
const char* c_shader_wgsl = R"(
struct Uniforms {
  view_proj : mat4x4f,
  camera_pos_radius : vec4f,   // xyz camera position (m), w light radius (m)
  light_color_ambient : vec4f, // rgb light color * intensity, w ambient
  params : vec4f,              // x grid strength, y grid spacing (m), z lighting on, w overlay alpha
};

@group(0) @binding(0) var<uniform> uniforms : Uniforms;

struct VertexInput {
  @location(0) position : vec3f,
  @location(1) color : vec3f,
  @location(2) normal : vec3f,
};

struct VertexOutput {
  @builtin(position) position : vec4f,
  @location(0) color : vec3f,
  @location(1) world_pos : vec3f,
  @location(2) normal : vec3f,
};

@vertex
fn vs_main(in : VertexInput) -> VertexOutput {
  var out : VertexOutput;
  out.position = uniforms.view_proj * vec4f(in.position, 1.0);
  out.color = in.color;
  out.world_pos = in.position; // the mesh is already in world space
  out.normal = in.normal;
  return out;
}

// Anti-aliased grid lines on a surface: 1 on a line, 0 between lines. The two axes
// perpendicular to the dominant normal axis give the surface coordinates.
fn grid_line(world_pos : vec3f, n : vec3f, spacing : f32) -> f32 {
  let a = abs(n);
  var uv = world_pos.xy;
  if (a.x >= a.y && a.x >= a.z) {
    uv = world_pos.yz;
  } else if (a.y >= a.z) {
    uv = world_pos.xz;
  }
  let p = uv / spacing;
  let w = max(fwidth(p), vec2f(0.0001));
  let g = abs(fract(p - 0.5) - 0.5) / w;
  return 1.0 - min(min(g.x, g.y), 1.0);
}

@fragment
fn fs_fill(in : VertexOutput, @builtin(front_facing) front : bool) -> @location(0) vec4f {
  // A back face (back-face culling off) is lit as the side we are looking at.
  var n = normalize(in.normal);
  if (!front) {
    n = -n;
  }

  var base = in.color;
  base = base * (1.0 - uniforms.params.x * grid_line(in.world_pos, n, uniforms.params.y));

  if (uniforms.params.z < 0.5) {
    return vec4f(base, 1.0);
  }

  // Headlamp: Lambert diffuse from a point light at the camera, with a smooth falloff to the radius.
  let to_light = uniforms.camera_pos_radius.xyz - in.world_pos;
  let dist = max(length(to_light), 0.0001);
  let ndotl = max(dot(n, to_light / dist), 0.0);
  let falloff = clamp(1.0 - dist / uniforms.camera_pos_radius.w, 0.0, 1.0);
  let light = uniforms.light_color_ambient.rgb * ndotl * falloff * falloff;
  return vec4f(base * (uniforms.light_color_ambient.w + light), 1.0);
}

@fragment
fn fs_edge(in : VertexOutput) -> @location(0) vec4f {
  return vec4f(0.0, 0.0, 0.0, 1.0);
}

@fragment
fn fs_overlay(in : VertexOutput) -> @location(0) vec4f {
  // Unfilled split-plane wireframe: vertex color, unlit.
  return vec4f(in.color, 1.0);
}
)";

WGPUShaderModule create_shader_module_(WGPUDevice device, const char* code)
{
  WGPUShaderSourceWGSL wgsl = {};
  wgsl.chain.sType          = WGPUSType_ShaderSourceWGSL;
  wgsl.code                 = {code, WGPU_STRLEN};

  WGPUShaderModuleDescriptor desc = {};
  desc.nextInChain                = &wgsl.chain;
  return wgpuDeviceCreateShaderModule(device, &desc);
}

WGPUBuffer create_buffer_(WGPUDevice device, WGPUQueue queue, WGPUBufferUsage usage, const void* data, size_t bytes)
{
  WGPUBufferDescriptor desc = {};
  desc.usage                = usage;
  desc.size                 = bytes;
  desc.mappedAtCreation     = false;
  WGPUBuffer buffer         = wgpuDeviceCreateBuffer(device, &desc);
  if (buffer)
    wgpuQueueWriteBuffer(queue, buffer, 0, data, bytes);
  return buffer;
}

WGPURenderPipeline create_pipeline_(WGPUDevice device, WGPUPipelineLayout layout, WGPUShaderModule shader, const char* fs_entry,
                                    WGPUPrimitiveTopology topology, WGPUCullMode cull, const WGPUVertexBufferLayout& vbl,
                                    WGPUTextureFormat color_format, bool overlay)
{
  WGPUColorTargetState color_target = {};
  color_target.format               = color_format;
  color_target.writeMask            = WGPUColorWriteMask_All;

  WGPUFragmentState fragment = {};
  fragment.module            = shader;
  fragment.entryPoint        = {fs_entry, WGPU_STRLEN};
  fragment.targetCount       = 1;
  fragment.targets           = &color_target;

  // Less + depth writes: the nearest surface wins. Stencil is unused, so its ops are explicit no-ops.
  WGPUStencilFaceState stencil_face = {};
  stencil_face.compare              = WGPUCompareFunction_Always;
  stencil_face.failOp               = WGPUStencilOperation_Keep;
  stencil_face.depthFailOp          = WGPUStencilOperation_Keep;
  stencil_face.passOp               = WGPUStencilOperation_Keep;

  WGPUDepthStencilState depth_state = {};
  depth_state.format                = c_depth_format;
  // The overlay does not write depth, and it draws with Always so the plane shows through walls.
  depth_state.depthWriteEnabled     = overlay ? WGPUOptionalBool_False : WGPUOptionalBool_True;
  depth_state.depthCompare          = overlay ? WGPUCompareFunction_Always : WGPUCompareFunction_Less;
  depth_state.stencilFront          = stencil_face;
  depth_state.stencilBack           = stencil_face;
  depth_state.stencilReadMask       = 0xFFFFFFFFu;
  depth_state.stencilWriteMask      = 0xFFFFFFFFu;

  WGPURenderPipelineDescriptor desc = {};
  desc.layout                       = layout;
  desc.vertex.module                = shader;
  desc.vertex.entryPoint            = {"vs_main", WGPU_STRLEN};
  desc.vertex.bufferCount           = 1;
  desc.vertex.buffers               = &vbl;
  desc.fragment                     = &fragment;
  desc.primitive.topology           = topology;
  desc.primitive.frontFace          = WGPUFrontFace_CCW;
  desc.primitive.cullMode           = cull;
  desc.depthStencil                 = &depth_state;
  desc.multisample.count            = 1;
  desc.multisample.mask             = ~0u;

  return wgpuDeviceCreateRenderPipeline(device, &desc);
}
} // namespace

void Renderer::release_scene_targets_()
{
  if (m_composite_bg)
  {
    wgpuBindGroupRelease(m_composite_bg);
    m_composite_bg = nullptr;
  }

  if (m_blur_bg)
  {
    wgpuBindGroupRelease(m_blur_bg);
    m_blur_bg = nullptr;
  }

  if (m_ssao_bg)
  {
    wgpuBindGroupRelease(m_ssao_bg);
    m_ssao_bg = nullptr;
  }

  if (m_ssao_blur_view)
  {
    wgpuTextureViewRelease(m_ssao_blur_view);
    m_ssao_blur_view = nullptr;
  }

  if (m_ssao_blur_texture)
  {
    wgpuTextureRelease(m_ssao_blur_texture);
    m_ssao_blur_texture = nullptr;
  }

  if (m_ssao_view)
  {
    wgpuTextureViewRelease(m_ssao_view);
    m_ssao_view = nullptr;
  }

  if (m_ssao_texture)
  {
    wgpuTextureRelease(m_ssao_texture);
    m_ssao_texture = nullptr;
  }

  if (m_scene_color_view)
  {
    wgpuTextureViewRelease(m_scene_color_view);
    m_scene_color_view = nullptr;
  }

  if (m_scene_color_texture)
  {
    wgpuTextureRelease(m_scene_color_texture);
    m_scene_color_texture = nullptr;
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
  m_scene_width  = 0;
  m_scene_height = 0;
}

bool Renderer::create_ssao_pipelines_(std::string& error)
{
  WGPUShaderModule ssao_shader = create_shader_module_(m_device, c_ssao_wgsl);
  WGPUShaderModule blur_shader = create_shader_module_(m_device, c_blur_wgsl);
  WGPUShaderModule comp_shader = create_shader_module_(m_device, c_composite_wgsl);
  if (!ssao_shader || !blur_shader || !comp_shader)
  {
    if (ssao_shader)
      wgpuShaderModuleRelease(ssao_shader);

    if (blur_shader)
      wgpuShaderModuleRelease(blur_shader);

    if (comp_shader)
      wgpuShaderModuleRelease(comp_shader);
    error = "Failed to create SSAO WGSL shader module";
    return false;
  }

  WGPUBufferDescriptor ubo_desc = {};
  ubo_desc.usage                = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
  ubo_desc.size                 = sizeof(Ssao_uniforms_gpu);
  ubo_desc.mappedAtCreation     = false;
  m_ssao_uniform                = wgpuDeviceCreateBuffer(m_device, &ubo_desc);

  WGPUBindGroupLayoutEntry ssao_entries[2]    = {};
  ssao_entries[0].binding                     = 0;
  ssao_entries[0].visibility                  = WGPUShaderStage_Fragment;
  ssao_entries[0].texture.sampleType          = WGPUTextureSampleType_Depth;
  ssao_entries[0].texture.viewDimension       = WGPUTextureViewDimension_2D;
  ssao_entries[0].texture.multisampled        = false;
  ssao_entries[1].binding                     = 1;
  ssao_entries[1].visibility                  = WGPUShaderStage_Fragment;
  ssao_entries[1].buffer.type                 = WGPUBufferBindingType_Uniform;
  ssao_entries[1].buffer.minBindingSize       = sizeof(Ssao_uniforms_gpu);
  WGPUBindGroupLayoutDescriptor ssao_bgl_desc = {};
  ssao_bgl_desc.entryCount                    = 2;
  ssao_bgl_desc.entries                       = ssao_entries;
  m_ssao_bgl                                  = wgpuDeviceCreateBindGroupLayout(m_device, &ssao_bgl_desc);

  WGPUBindGroupLayoutEntry blur_entries[2]    = {};
  blur_entries[0].binding                     = 0;
  blur_entries[0].visibility                  = WGPUShaderStage_Fragment;
  blur_entries[0].texture.sampleType          = WGPUTextureSampleType_UnfilterableFloat;
  blur_entries[0].texture.viewDimension       = WGPUTextureViewDimension_2D;
  blur_entries[0].texture.multisampled        = false;
  blur_entries[1].binding                     = 1;
  blur_entries[1].visibility                  = WGPUShaderStage_Fragment;
  blur_entries[1].buffer.type                 = WGPUBufferBindingType_Uniform;
  blur_entries[1].buffer.minBindingSize       = sizeof(Ssao_uniforms_gpu);
  WGPUBindGroupLayoutDescriptor blur_bgl_desc = {};
  blur_bgl_desc.entryCount                    = 2;
  blur_bgl_desc.entries                       = blur_entries;
  m_blur_bgl                                  = wgpuDeviceCreateBindGroupLayout(m_device, &blur_bgl_desc);

  WGPUBindGroupLayoutEntry comp_entries[3]    = {};
  comp_entries[0].binding                     = 0;
  comp_entries[0].visibility                  = WGPUShaderStage_Fragment;
  comp_entries[0].texture.sampleType          = WGPUTextureSampleType_UnfilterableFloat;
  comp_entries[0].texture.viewDimension       = WGPUTextureViewDimension_2D;
  comp_entries[0].texture.multisampled        = false;
  comp_entries[1].binding                     = 1;
  comp_entries[1].visibility                  = WGPUShaderStage_Fragment;
  comp_entries[1].texture.sampleType          = WGPUTextureSampleType_UnfilterableFloat;
  comp_entries[1].texture.viewDimension       = WGPUTextureViewDimension_2D;
  comp_entries[1].texture.multisampled        = false;
  comp_entries[2].binding                     = 2;
  comp_entries[2].visibility                  = WGPUShaderStage_Fragment;
  comp_entries[2].buffer.type                 = WGPUBufferBindingType_Uniform;
  comp_entries[2].buffer.minBindingSize       = sizeof(Ssao_uniforms_gpu);
  WGPUBindGroupLayoutDescriptor comp_bgl_desc = {};
  comp_bgl_desc.entryCount                    = 3;
  comp_bgl_desc.entries                       = comp_entries;
  m_composite_bgl                             = wgpuDeviceCreateBindGroupLayout(m_device, &comp_bgl_desc);

  WGPUPipelineLayoutDescriptor ssao_pll = {};
  ssao_pll.bindGroupLayoutCount         = 1;
  ssao_pll.bindGroupLayouts             = &m_ssao_bgl;
  m_ssao_layout                         = wgpuDeviceCreatePipelineLayout(m_device, &ssao_pll);
  WGPUPipelineLayoutDescriptor blur_pll = {};
  blur_pll.bindGroupLayoutCount         = 1;
  blur_pll.bindGroupLayouts             = &m_blur_bgl;
  m_blur_layout                         = wgpuDeviceCreatePipelineLayout(m_device, &blur_pll);
  WGPUPipelineLayoutDescriptor comp_pll = {};
  comp_pll.bindGroupLayoutCount         = 1;
  comp_pll.bindGroupLayouts             = &m_composite_bgl;
  m_composite_layout                    = wgpuDeviceCreatePipelineLayout(m_device, &comp_pll);

  m_ssao_pipeline = create_fullscreen_pipeline_(m_device, m_ssao_layout, ssao_shader, "fs_ssao", c_ssao_format);
  m_blur_pipeline = create_fullscreen_pipeline_(m_device, m_blur_layout, blur_shader, "fs_blur", c_ssao_format);
  m_composite_pipeline =
      create_fullscreen_pipeline_(m_device, m_composite_layout, comp_shader, "fs_composite", m_surface_format);
  wgpuShaderModuleRelease(ssao_shader);
  wgpuShaderModuleRelease(blur_shader);
  wgpuShaderModuleRelease(comp_shader);

  if (!m_ssao_uniform || !m_ssao_bgl || !m_blur_bgl || !m_composite_bgl || !m_ssao_layout || !m_blur_layout ||
      !m_composite_layout || !m_ssao_pipeline || !m_blur_pipeline || !m_composite_pipeline)
  {
    error = "Failed to create SSAO pipeline resources";
    return false;
  }

  return true;
}

bool Renderer::rebuild_ssao_bind_groups_(std::string& error)
{
  if (m_composite_bg)
  {
    wgpuBindGroupRelease(m_composite_bg);
    m_composite_bg = nullptr;
  }

  if (m_blur_bg)
  {
    wgpuBindGroupRelease(m_blur_bg);
    m_blur_bg = nullptr;
  }

  if (m_ssao_bg)
  {
    wgpuBindGroupRelease(m_ssao_bg);
    m_ssao_bg = nullptr;
  }

  WGPUBindGroupEntry ssao_bg_entries[2] = {};
  ssao_bg_entries[0].binding            = 0;
  ssao_bg_entries[0].textureView        = m_depth_view;
  ssao_bg_entries[1].binding            = 1;
  ssao_bg_entries[1].buffer             = m_ssao_uniform;
  ssao_bg_entries[1].offset             = 0;
  ssao_bg_entries[1].size               = sizeof(Ssao_uniforms_gpu);
  WGPUBindGroupDescriptor ssao_bg_desc  = {};
  ssao_bg_desc.layout                   = m_ssao_bgl;
  ssao_bg_desc.entryCount               = 2;
  ssao_bg_desc.entries                  = ssao_bg_entries;
  m_ssao_bg                             = wgpuDeviceCreateBindGroup(m_device, &ssao_bg_desc);

  WGPUBindGroupEntry blur_bg_entries[2] = {};
  blur_bg_entries[0].binding            = 0;
  blur_bg_entries[0].textureView        = m_ssao_view;
  blur_bg_entries[1].binding            = 1;
  blur_bg_entries[1].buffer             = m_ssao_uniform;
  blur_bg_entries[1].offset             = 0;
  blur_bg_entries[1].size               = sizeof(Ssao_uniforms_gpu);
  WGPUBindGroupDescriptor blur_bg_desc  = {};
  blur_bg_desc.layout                   = m_blur_bgl;
  blur_bg_desc.entryCount               = 2;
  blur_bg_desc.entries                  = blur_bg_entries;
  m_blur_bg                             = wgpuDeviceCreateBindGroup(m_device, &blur_bg_desc);

  WGPUBindGroupEntry comp_bg_entries[3] = {};
  comp_bg_entries[0].binding            = 0;
  comp_bg_entries[0].textureView        = m_scene_color_view;
  comp_bg_entries[1].binding            = 1;
  comp_bg_entries[1].textureView        = m_ssao_blur_view;
  comp_bg_entries[2].binding            = 2;
  comp_bg_entries[2].buffer             = m_ssao_uniform;
  comp_bg_entries[2].offset             = 0;
  comp_bg_entries[2].size               = sizeof(Ssao_uniforms_gpu);
  WGPUBindGroupDescriptor comp_bg_desc  = {};
  comp_bg_desc.layout                   = m_composite_bgl;
  comp_bg_desc.entryCount               = 3;
  comp_bg_desc.entries                  = comp_bg_entries;
  m_composite_bg                        = wgpuDeviceCreateBindGroup(m_device, &comp_bg_desc);

  if (!m_ssao_bg || !m_blur_bg || !m_composite_bg)
  {
    error = "Failed to create SSAO bind groups";
    return false;
  }

  return true;
}

void Renderer::write_ssao_uniforms_(const glm::mat4& view_proj, const glm::vec3& camera_pos, const Ssao_options& ssao)
{
  Ssao_uniforms_gpu u;
  u.view_proj     = view_proj;
  u.inv_view_proj = glm::inverse(view_proj);
  u.camera_pos    = glm::vec4(camera_pos, 0.0f);
  u.params = glm::vec4(static_cast<float>(m_scene_width), static_cast<float>(m_scene_height), ssao.radius_m, ssao.bias_m);
  u.extra   = glm::vec4(ssao.enabled ? 1.0f : 0.0f, ssao.strength, ssao.player_aabb ? 1.0f : 0.0f, 0.0f);
  u.aabb_lo = glm::vec4(ssao.aabb_lo, 0.0f);
  u.aabb_hi = glm::vec4(ssao.aabb_hi, 0.0f);
  wgpuQueueWriteBuffer(m_queue, m_ssao_uniform, 0, &u, sizeof(u));
}

void Renderer::resolve_scene(WGPUCommandEncoder encoder, WGPUTextureView dest, const glm::mat4& view_proj,
                             const glm::vec3& camera_pos, const Ssao_options& ssao)
{
  if (!encoder || !dest || !m_scene_color_view || !m_composite_pipeline)
    return;

  write_ssao_uniforms_(view_proj, camera_pos, ssao);

  auto begin_color = [&](WGPUTextureView view, WGPULoadOp load) -> WGPURenderPassEncoder
  {
    WGPURenderPassColorAttachment color = {};
    color.depthSlice                    = WGPU_DEPTH_SLICE_UNDEFINED;
    color.loadOp                        = load;
    color.storeOp                       = WGPUStoreOp_Store;
    color.clearValue                    = {1.0, 1.0, 1.0, 1.0};
    color.view                          = view;
    WGPURenderPassDescriptor desc       = {};
    desc.colorAttachmentCount           = 1;
    desc.colorAttachments               = &color;
    return wgpuCommandEncoderBeginRenderPass(encoder, &desc);
  };

  if (ssao.enabled)
  {
    if (m_ssao_bg && m_blur_bg)
    {
      WGPURenderPassEncoder ssao_pass = begin_color(m_ssao_view, WGPULoadOp_Clear);
      if (ssao_pass)
      {
        wgpuRenderPassEncoderSetPipeline(ssao_pass, m_ssao_pipeline);
        wgpuRenderPassEncoderSetBindGroup(ssao_pass, 0, m_ssao_bg, 0, nullptr);
        wgpuRenderPassEncoderDraw(ssao_pass, 3, 1, 0, 0);
        wgpuRenderPassEncoderEnd(ssao_pass);
        wgpuRenderPassEncoderRelease(ssao_pass);
      }

      WGPURenderPassEncoder blur_pass = begin_color(m_ssao_blur_view, WGPULoadOp_Clear);
      if (blur_pass)
      {
        wgpuRenderPassEncoderSetPipeline(blur_pass, m_blur_pipeline);
        wgpuRenderPassEncoderSetBindGroup(blur_pass, 0, m_blur_bg, 0, nullptr);
        wgpuRenderPassEncoderDraw(blur_pass, 3, 1, 0, 0);
        wgpuRenderPassEncoderEnd(blur_pass);
        wgpuRenderPassEncoderRelease(blur_pass);
      }
    }
  }

  if (!m_composite_bg)
    return;

  WGPURenderPassEncoder composite_pass = begin_color(dest, WGPULoadOp_Clear);
  if (!composite_pass)
    return;

  wgpuRenderPassEncoderSetPipeline(composite_pass, m_composite_pipeline);
  wgpuRenderPassEncoderSetBindGroup(composite_pass, 0, m_composite_bg, 0, nullptr);
  wgpuRenderPassEncoderDraw(composite_pass, 3, 1, 0, 0);
  wgpuRenderPassEncoderEnd(composite_pass);
  wgpuRenderPassEncoderRelease(composite_pass);
}


namespace
{
const char* c_ssao_wgsl = R"(
struct SsaoUniforms {
  view_proj : mat4x4f,
  inv_view_proj : mat4x4f,
  camera_pos : vec4f,
  params : vec4f, // x width, y height, z radius (m), w bias (m)
  extra : vec4f,  // x ssao on, y strength, z player aabb on
  aabb_lo : vec4f,
  aabb_hi : vec4f,
};

@group(0) @binding(0) var depth_tex : texture_depth_2d;
@group(0) @binding(1) var<uniform> ssao_u : SsaoUniforms;

@vertex
fn vs_full(@builtin(vertex_index) i : u32) -> @builtin(position) vec4f {
  var p = array<vec2f, 3>(vec2f(-1.0, -1.0), vec2f(3.0, -1.0), vec2f(-1.0, 3.0));
  return vec4f(p[i], 0.0, 1.0);
}

fn load_depth(pix : vec2i) -> f32 {
  let dim = vec2i(i32(ssao_u.params.x), i32(ssao_u.params.y));
  let c = clamp(pix, vec2i(0), dim - vec2i(1));
  return textureLoad(depth_tex, c, 0);
}

fn world_from_depth(pix : vec2i, depth : f32) -> vec3f {
  let uv = (vec2f(pix) + vec2f(0.5)) / vec2f(ssao_u.params.x, ssao_u.params.y);
  let ndc = vec4f(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, depth, 1.0);
  let h = ssao_u.inv_view_proj * ndc;
  return h.xyz / h.w;
}

fn hash12(p : vec2f) -> f32 {
  return fract(sin(dot(p, vec2f(127.1, 311.7))) * 43758.5453);
}

@fragment
fn fs_ssao(@builtin(position) frag : vec4f) -> @location(0) vec4f {
  let pix = vec2i(frag.xy);
  let depth = load_depth(pix);
  if (depth >= 0.9999) {
    return vec4f(1.0, 1.0, 1.0, 1.0);
  }

  let origin = world_from_depth(pix, depth);
  let px = world_from_depth(pix + vec2i(1, 0), load_depth(pix + vec2i(1, 0)));
  let py = world_from_depth(pix + vec2i(0, 1), load_depth(pix + vec2i(0, 1)));
  var n = normalize(cross(px - origin, py - origin));
  if (dot(n, ssao_u.camera_pos.xyz - origin) < 0.0) {
    n = -n;
  }

  let rnd = hash12(frag.xy) * 6.2831853;
  let rxy = vec2f(cos(rnd), sin(rnd));
  var t = vec3f(rxy, 0.0) - n * dot(vec3f(rxy, 0.0), n);
  if (dot(t, t) < 0.0001) {
    t = vec3f(1.0, 0.0, 0.0) - n * n.x;
  }
  t = normalize(t);
  let b = cross(n, t);

  var kernel = array<vec3f, 16>(
    vec3f(0.0498, -0.0447, 0.0500), vec3f(0.0146, 0.0165, 0.0022),
    vec3f(-0.0406, -0.0194, 0.0319), vec3f(0.0130, -0.0440, 0.0578),
    vec3f(0.0550, 0.0300, 0.0700), vec3f(-0.0200, 0.0600, 0.0400),
    vec3f(0.0100, -0.0800, 0.0900), vec3f(-0.0700, -0.0500, 0.0800),
    vec3f(0.0800, 0.0100, 0.1200), vec3f(-0.0300, 0.0900, 0.1100),
    vec3f(0.0400, 0.0500, 0.1400), vec3f(-0.0900, 0.0200, 0.1300),
    vec3f(0.0200, -0.0200, 0.1600), vec3f(-0.0500, -0.0800, 0.1500),
    vec3f(0.0700, -0.0600, 0.1700), vec3f(-0.0100, 0.0700, 0.1800)
  );

  var occ = 0.0;
  let radius = ssao_u.params.z;
  let bias = ssao_u.params.w;
  for (var i = 0; i < 16; i++) {
    let k = kernel[i];
    let sample_pos = origin + (t * k.x + b * k.y + n * k.z) * radius * (0.15 + 0.85 * f32(i) / 15.0);
    var blocked = false;
    var dist = 0.0;
    let clip = ssao_u.view_proj * vec4f(sample_pos, 1.0);
    if (clip.w > 0.0001) {
      let suv = clip.xy / clip.w;
      let uv = vec2f(suv.x * 0.5 + 0.5, 1.0 - (suv.y * 0.5 + 0.5));
      if (uv.x >= 0.0 && uv.x <= 1.0 && uv.y >= 0.0 && uv.y <= 1.0) {
        let spix = vec2i(uv * vec2f(ssao_u.params.x, ssao_u.params.y));
        let sd = load_depth(spix);
        if (sd < 0.9999) {
          let hit = world_from_depth(spix, sd);
          let delta = hit - origin;
          dist = length(delta);
          if (dist < radius && dot(delta, n) > bias) {
            blocked = true;
          }
        }
      }
    }
    if (!blocked && ssao_u.extra.z > 0.5) {
      if (all(sample_pos >= ssao_u.aabb_lo.xyz) && all(sample_pos <= ssao_u.aabb_hi.xyz)) {
        dist = length(sample_pos - origin);
        if (dist < radius && dist > bias) {
          blocked = true;
        }
      }
    }
    if (blocked) {
      occ += 1.0 - dist / radius;
    }
  }

  let ao = clamp(1.0 - occ / 16.0, 0.0, 1.0);
  return vec4f(ao, ao, ao, 1.0);
}
)";

const char* c_blur_wgsl = R"(
struct SsaoUniforms {
  view_proj : mat4x4f,
  inv_view_proj : mat4x4f,
  camera_pos : vec4f,
  params : vec4f,
  extra : vec4f,
  aabb_lo : vec4f,
  aabb_hi : vec4f,
};

@group(0) @binding(0) var blur_tex : texture_2d<f32>;
@group(0) @binding(1) var<uniform> ssao_u : SsaoUniforms;

@vertex
fn vs_full(@builtin(vertex_index) i : u32) -> @builtin(position) vec4f {
  var p = array<vec2f, 3>(vec2f(-1.0, -1.0), vec2f(3.0, -1.0), vec2f(-1.0, 3.0));
  return vec4f(p[i], 0.0, 1.0);
}

@fragment
fn fs_blur(@builtin(position) frag : vec4f) -> @location(0) vec4f {
  let pix = vec2i(frag.xy);
  let dim = vec2i(i32(ssao_u.params.x), i32(ssao_u.params.y));
  var sum = 0.0;
  for (var y = -2; y <= 1; y++) {
    for (var x = -2; x <= 1; x++) {
      let c = clamp(pix + vec2i(x, y), vec2i(0), dim - vec2i(1));
      sum += textureLoad(blur_tex, c, 0).r;
    }
  }
  let ao = sum / 16.0;
  return vec4f(ao, ao, ao, 1.0);
}
)";

const char* c_composite_wgsl = R"(
struct SsaoUniforms {
  view_proj : mat4x4f,
  inv_view_proj : mat4x4f,
  camera_pos : vec4f,
  params : vec4f,
  extra : vec4f,
  aabb_lo : vec4f,
  aabb_hi : vec4f,
};

@group(0) @binding(0) var scene_tex : texture_2d<f32>;
@group(0) @binding(1) var ao_tex : texture_2d<f32>;
@group(0) @binding(2) var<uniform> comp_u : SsaoUniforms;

@vertex
fn vs_full(@builtin(vertex_index) i : u32) -> @builtin(position) vec4f {
  var p = array<vec2f, 3>(vec2f(-1.0, -1.0), vec2f(3.0, -1.0), vec2f(-1.0, 3.0));
  return vec4f(p[i], 0.0, 1.0);
}

@fragment
fn fs_composite(@builtin(position) frag : vec4f) -> @location(0) vec4f {
  let pix = vec2i(frag.xy);
  let color = textureLoad(scene_tex, pix, 0);
  if (comp_u.extra.x < 0.5) {
    return vec4f(color.rgb, 1.0);
  }
  let ao = textureLoad(ao_tex, pix, 0).r;
  let shade = mix(1.0, ao, comp_u.extra.y);
  return vec4f(color.rgb * shade, 1.0);
}
)";

WGPURenderPipeline create_fullscreen_pipeline_(WGPUDevice device, WGPUPipelineLayout layout, WGPUShaderModule shader,
                                               const char* fs_entry, WGPUTextureFormat color_format)
{
  WGPUColorTargetState color_target = {};
  color_target.format               = color_format;
  color_target.writeMask            = WGPUColorWriteMask_All;

  WGPUFragmentState fragment = {};
  fragment.module            = shader;
  fragment.entryPoint        = {fs_entry, WGPU_STRLEN};
  fragment.targetCount       = 1;
  fragment.targets           = &color_target;

  WGPURenderPipelineDescriptor desc = {};
  desc.layout                       = layout;
  desc.vertex.module                = shader;
  desc.vertex.entryPoint            = {"vs_full", WGPU_STRLEN};
  desc.vertex.bufferCount           = 0;
  desc.fragment                     = &fragment;
  desc.primitive.topology           = WGPUPrimitiveTopology_TriangleList;
  desc.primitive.frontFace          = WGPUFrontFace_CCW;
  desc.primitive.cullMode           = WGPUCullMode_None;
  desc.multisample.count            = 1;
  desc.multisample.mask             = ~0u;
  return wgpuDeviceCreateRenderPipeline(device, &desc);
}
} // namespace
