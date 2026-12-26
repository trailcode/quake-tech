#include "renderer.h"

#include <cassert>
#include <cstdio>
#include <cstddef>
#include <iterator>

namespace
{
constexpr WGPUTextureFormat c_depth_format = WGPUTextureFormat_Depth32Float;

// Mirrors `struct Uniforms` in the shader below (all vec4 / mat4, so no padding surprises).
struct Uniforms_gpu
{
  glm::mat4 view_proj;
  glm::vec4 camera_pos_radius;   // xyz camera position (m), w light radius (m)
  glm::vec4 light_color_ambient; // rgb light color * intensity, w ambient
  glm::vec4 params;              // x grid strength (0 = off), y grid spacing (m), z lighting on, w overlay alpha
  glm::vec4 door;                // x dither cell (px), y pattern
};
static_assert(sizeof(Uniforms_gpu) == 128, "Uniforms_gpu must match the WGSL Uniforms layout");

extern const char* c_shader_wgsl;
extern const char* c_bloom_blur_wgsl;
extern const char* c_bloom_comp_wgsl;
WGPUShaderModule   create_shader_module_(WGPUDevice device, const char* code);
WGPUBuffer         create_buffer_(WGPUDevice device, WGPUQueue queue, WGPUBufferUsage usage, const void* data, size_t bytes);
WGPURenderPipeline create_pipeline_(WGPUDevice device, WGPUPipelineLayout layout, WGPUShaderModule shader, const char* fs_entry,
                                    WGPUPrimitiveTopology topology, WGPUCullMode cull, const WGPUVertexBufferLayout& vbl,
                                    WGPUTextureFormat color_format, bool depth_test, bool blend = false, bool additive = false,
                                    const char* vs_entry = "vs_main");
void               release_overlay_(Overlay_buffers& overlay);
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
  m_uniform_buffer[0]           = wgpuDeviceCreateBuffer(m_device, &ubo_desc);
  m_uniform_buffer[1]           = wgpuDeviceCreateBuffer(m_device, &ubo_desc);

  WGPUBindGroupLayoutEntry bgl_entry = {};
  bgl_entry.binding                  = 0;
  bgl_entry.visibility               = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment;
  bgl_entry.buffer.type              = WGPUBufferBindingType_Uniform;
  bgl_entry.buffer.minBindingSize    = sizeof(Uniforms_gpu);

  WGPUBindGroupLayoutDescriptor bgl_desc = {};
  bgl_desc.entryCount                    = 1;
  bgl_desc.entries                       = &bgl_entry;
  WGPUBindGroupLayout bgl                = wgpuDeviceCreateBindGroupLayout(m_device, &bgl_desc);
  m_uniform_bgl                          = bgl;

  for (int i = 0; i < 2; ++i)
  {
    WGPUBindGroupEntry bg_entry = {};
    bg_entry.binding            = 0;
    bg_entry.buffer             = m_uniform_buffer[i];
    bg_entry.offset             = 0;
    bg_entry.size               = sizeof(Uniforms_gpu);

    WGPUBindGroupDescriptor bg_desc = {};
    bg_desc.layout                  = bgl;
    bg_desc.entryCount              = 1;
    bg_desc.entries                 = &bg_entry;
    m_bind_group[i]                 = wgpuDeviceCreateBindGroup(m_device, &bg_desc);
  }

  for (int bank = 0; bank < 2; ++bank)
  {
    for (size_t slot = 0; slot < std::size(m_overlays); ++slot)
    {
      m_overlay_uniform[bank][slot] = wgpuDeviceCreateBuffer(m_device, &ubo_desc);

      WGPUBindGroupEntry overlay_entry = {};
      overlay_entry.binding            = 0;
      overlay_entry.buffer             = m_overlay_uniform[bank][slot];
      overlay_entry.offset             = 0;
      overlay_entry.size               = sizeof(Uniforms_gpu);

      WGPUBindGroupDescriptor overlay_desc = {};
      overlay_desc.layout                  = bgl;
      overlay_desc.entryCount              = 1;
      overlay_desc.entries                 = &overlay_entry;
      m_overlay_bind[bank][slot]           = wgpuDeviceCreateBindGroup(m_device, &overlay_desc);
    }

    m_glow_uniform[bank]         = wgpuDeviceCreateBuffer(m_device, &ubo_desc);
    m_outline_glow_uniform[bank] = wgpuDeviceCreateBuffer(m_device, &ubo_desc);

    WGPUBindGroupEntry glow_entry = {};
    glow_entry.binding            = 0;
    glow_entry.buffer             = m_glow_uniform[bank];
    glow_entry.offset             = 0;
    glow_entry.size               = sizeof(Uniforms_gpu);
    WGPUBindGroupDescriptor glow_desc = {};
    glow_desc.layout                  = bgl;
    glow_desc.entryCount              = 1;
    glow_desc.entries                 = &glow_entry;
    m_glow_bind[bank]                 = wgpuDeviceCreateBindGroup(m_device, &glow_desc);

    WGPUBindGroupEntry outline_glow_entry = {};
    outline_glow_entry.binding            = 0;
    outline_glow_entry.buffer             = m_outline_glow_uniform[bank];
    outline_glow_entry.offset             = 0;
    outline_glow_entry.size               = sizeof(Uniforms_gpu);
    WGPUBindGroupDescriptor outline_glow_desc = {};
    outline_glow_desc.layout                  = bgl;
    outline_glow_desc.entryCount              = 1;
    outline_glow_desc.entries                 = &outline_glow_entry;
    m_outline_glow_bind[bank]                 = wgpuDeviceCreateBindGroup(m_device, &outline_glow_desc);

    m_active_glow_uniform[bank] = wgpuDeviceCreateBuffer(m_device, &ubo_desc);
    WGPUBindGroupEntry active_glow_entry = {};
    active_glow_entry.binding            = 0;
    active_glow_entry.buffer             = m_active_glow_uniform[bank];
    active_glow_entry.offset             = 0;
    active_glow_entry.size               = sizeof(Uniforms_gpu);
    WGPUBindGroupDescriptor active_glow_desc = {};
    active_glow_desc.layout                  = bgl;
    active_glow_desc.entryCount              = 1;
    active_glow_desc.entries                 = &active_glow_entry;
    m_active_glow_bind[bank]                 = wgpuDeviceCreateBindGroup(m_device, &active_glow_desc);
  }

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
                                            WGPUCullMode_Back, vbl, m_surface_format, true);
  m_fill_nocull_pipeline = create_pipeline_(m_device, pipeline_layout, shader, "fs_fill", WGPUPrimitiveTopology_TriangleList,
                                            WGPUCullMode_None, vbl, m_surface_format, true);
  m_edge_pipeline        = create_pipeline_(m_device, pipeline_layout, shader, "fs_edge", WGPUPrimitiveTopology_LineList,
                                            WGPUCullMode_None, vbl, m_surface_format, true);
  // Same fills without any depth test or write: draw order alone decides what is visible (painter's algorithm).
  m_fill_cull_nodepth_pipeline =
      create_pipeline_(m_device, pipeline_layout, shader, "fs_fill", WGPUPrimitiveTopology_TriangleList, WGPUCullMode_Back, vbl,
                       m_surface_format, false);
  m_fill_nocull_nodepth_pipeline =
      create_pipeline_(m_device, pipeline_layout, shader, "fs_fill", WGPUPrimitiveTopology_TriangleList, WGPUCullMode_None, vbl,
                       m_surface_format, false);

  // Translucent overlay: alpha blended, and it does not write depth (the scene behind it stays visible to the next
  // draw). Depth-tested by default; Always for BSP-tree hover so faces show through walls.
  m_overlay_pipeline = create_pipeline_(m_device, pipeline_layout, shader, "fs_overlay", WGPUPrimitiveTopology_TriangleList,
                                        WGPUCullMode_None, vbl, m_surface_format, true, true);
  m_overlay_nodepth_pipeline =
      create_pipeline_(m_device, pipeline_layout, shader, "fs_overlay", WGPUPrimitiveTopology_TriangleList, WGPUCullMode_None,
                       vbl, m_surface_format, false, true);
  // Frustum fill: additive so overlapping faces (front+back, or a cut with a wall) stack as a volume.
  m_overlay_add_pipeline = create_pipeline_(m_device, pipeline_layout, shader, "fs_overlay", WGPUPrimitiveTopology_TriangleList,
                                            WGPUCullMode_None, vbl, m_surface_format, true, true, true);
  m_overlay_add_nodepth_pipeline =
      create_pipeline_(m_device, pipeline_layout, shader, "fs_overlay", WGPUPrimitiveTopology_TriangleList, WGPUCullMode_None,
                       vbl, m_surface_format, false, true, true);
  // Screen door (portals): opaque pixels kept by an alpha-driven dither, depth tested, no blending.
  m_overlay_door_pipeline =
      create_pipeline_(m_device, pipeline_layout, shader, "fs_overlay_door", WGPUPrimitiveTopology_TriangleList,
                       WGPUCullMode_None, vbl, m_surface_format, true);
  // The outline: opaque triangles, drawn after the translucent overlays.
  m_outline_pipeline = create_pipeline_(m_device, pipeline_layout, shader, "fs_outline", WGPUPrimitiveTopology_TriangleList,
                                        WGPUCullMode_None, vbl, m_surface_format, true);
  m_outline_nodepth_pipeline =
      create_pipeline_(m_device, pipeline_layout, shader, "fs_outline", WGPUPrimitiveTopology_TriangleList, WGPUCullMode_None,
                       vbl, m_surface_format, false);
  // Portal wires: screen-space quads, alpha blended so the stroke can fade at the fringe.
  m_wire_pipeline = create_pipeline_(m_device, pipeline_layout, shader, "fs_wire", WGPUPrimitiveTopology_TriangleList,
                                     WGPUCullMode_None, vbl, m_surface_format, true, true, false, "vs_wire");
  m_wire_nodepth_pipeline =
      create_pipeline_(m_device, pipeline_layout, shader, "fs_wire", WGPUPrimitiveTopology_TriangleList, WGPUCullMode_None, vbl,
                       m_surface_format, false, true, false, "vs_wire");

  wgpuPipelineLayoutRelease(pipeline_layout);
  wgpuShaderModuleRelease(shader);

  if (!m_fill_cull_pipeline || !m_fill_nocull_pipeline || !m_edge_pipeline || !m_fill_cull_nodepth_pipeline ||
      !m_fill_nocull_nodepth_pipeline || !m_overlay_pipeline || !m_overlay_nodepth_pipeline || !m_overlay_door_pipeline ||
      !m_overlay_add_pipeline || !m_overlay_add_nodepth_pipeline || !m_outline_pipeline || !m_outline_nodepth_pipeline ||
      !m_wire_pipeline || !m_wire_nodepth_pipeline ||
      !m_uniform_buffer[0] || !m_uniform_buffer[1] || !m_bind_group[0] || !m_bind_group[1])
  {
    error = "Failed to create WebGPU mesh pipeline resources";
    shutdown();
    return false;
  }

  for (int bank = 0; bank < 2; ++bank)
  {
    for (size_t slot = 0; slot < std::size(m_overlays); ++slot)
    {
      if (!m_overlay_uniform[bank][slot] || !m_overlay_bind[bank][slot])
      {
        error = "Failed to create WebGPU overlay uniform buffers";
        shutdown();
        return false;
      }
    }

    if (!m_glow_uniform[bank] || !m_glow_bind[bank] || !m_outline_glow_uniform[bank] || !m_outline_glow_bind[bank])
    {
      error = "Failed to create WebGPU glow uniform buffers";
      shutdown();
      return false;
    }

    if (!m_active_glow_uniform[bank] || !m_active_glow_bind[bank])
    {
      error = "Failed to create WebGPU active glow uniform buffers";
      shutdown();
      return false;
    }
  }

  if (!create_bloom_pipelines_(error))
  {
    shutdown();
    return false;
  }

  return true;
}

void Renderer::shutdown()
{
  m_sky.shutdown();
  release_bloom_targets_();
  release_overlay_(m_glow);

  if (m_bloom_comp_pipeline)
  {
    wgpuRenderPipelineRelease(m_bloom_comp_pipeline);
    m_bloom_comp_pipeline = nullptr;
  }

  if (m_bloom_blur_pipeline)
  {
    wgpuRenderPipelineRelease(m_bloom_blur_pipeline);
    m_bloom_blur_pipeline = nullptr;
  }

  if (m_bloom_comp_layout)
  {
    wgpuPipelineLayoutRelease(m_bloom_comp_layout);
    m_bloom_comp_layout = nullptr;
  }

  if (m_bloom_blur_layout)
  {
    wgpuPipelineLayoutRelease(m_bloom_blur_layout);
    m_bloom_blur_layout = nullptr;
  }

  if (m_bloom_comp_bgl)
  {
    wgpuBindGroupLayoutRelease(m_bloom_comp_bgl);
    m_bloom_comp_bgl = nullptr;
  }

  if (m_bloom_blur_bgl)
  {
    wgpuBindGroupLayoutRelease(m_bloom_blur_bgl);
    m_bloom_blur_bgl = nullptr;
  }

  if (m_bloom_sampler)
  {
    wgpuSamplerRelease(m_bloom_sampler);
    m_bloom_sampler = nullptr;
  }

  for (int bank = 0; bank < 2; ++bank)
  {
    for (int stage = 0; stage < 3; ++stage)
    {
      if (m_bloom_uniform[bank][stage])
      {
        wgpuBufferRelease(m_bloom_uniform[bank][stage]);
        m_bloom_uniform[bank][stage] = nullptr;
      }
    }
  }

  if (m_uniform_bgl)
  {
    wgpuBindGroupLayoutRelease(m_uniform_bgl);
    m_uniform_bgl = nullptr;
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

  for (Overlay_buffers& overlay : m_overlays)
    release_overlay_(overlay);
  if (m_wire_nodepth_pipeline)
  {
    wgpuRenderPipelineRelease(m_wire_nodepth_pipeline);
    m_wire_nodepth_pipeline = nullptr;
  }

  if (m_wire_pipeline)
  {
    wgpuRenderPipelineRelease(m_wire_pipeline);
    m_wire_pipeline = nullptr;
  }

  if (m_outline_nodepth_pipeline)
  {
    wgpuRenderPipelineRelease(m_outline_nodepth_pipeline);
    m_outline_nodepth_pipeline = nullptr;
  }

  if (m_outline_pipeline)
  {
    wgpuRenderPipelineRelease(m_outline_pipeline);
    m_outline_pipeline = nullptr;
  }

  if (m_overlay_add_nodepth_pipeline)
  {
    wgpuRenderPipelineRelease(m_overlay_add_nodepth_pipeline);
    m_overlay_add_nodepth_pipeline = nullptr;
  }

  if (m_overlay_add_pipeline)
  {
    wgpuRenderPipelineRelease(m_overlay_add_pipeline);
    m_overlay_add_pipeline = nullptr;
  }

  if (m_overlay_door_pipeline)
  {
    wgpuRenderPipelineRelease(m_overlay_door_pipeline);
    m_overlay_door_pipeline = nullptr;
  }

  if (m_overlay_nodepth_pipeline)
  {
    wgpuRenderPipelineRelease(m_overlay_nodepth_pipeline);
    m_overlay_nodepth_pipeline = nullptr;
  }

  if (m_overlay_pipeline)
  {
    wgpuRenderPipelineRelease(m_overlay_pipeline);
    m_overlay_pipeline = nullptr;
  }

  if (m_fill_nocull_nodepth_pipeline)
  {
    wgpuRenderPipelineRelease(m_fill_nocull_nodepth_pipeline);
    m_fill_nocull_nodepth_pipeline = nullptr;
  }

  if (m_fill_cull_nodepth_pipeline)
  {
    wgpuRenderPipelineRelease(m_fill_cull_nodepth_pipeline);
    m_fill_cull_nodepth_pipeline = nullptr;
  }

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

  for (int i = 0; i < 2; ++i)
  {
    if (m_bind_group[i])
    {
      wgpuBindGroupRelease(m_bind_group[i]);
      m_bind_group[i] = nullptr;
    }

    if (m_uniform_buffer[i])
    {
      wgpuBufferRelease(m_uniform_buffer[i]);
      m_uniform_buffer[i] = nullptr;
    }

    for (size_t slot = 0; slot < std::size(m_overlays); ++slot)
    {
      if (m_overlay_bind[i][slot])
      {
        wgpuBindGroupRelease(m_overlay_bind[i][slot]);
        m_overlay_bind[i][slot] = nullptr;
      }

      if (m_overlay_uniform[i][slot])
      {
        wgpuBufferRelease(m_overlay_uniform[i][slot]);
        m_overlay_uniform[i][slot] = nullptr;
      }
    }

    if (m_glow_bind[i])
    {
      wgpuBindGroupRelease(m_glow_bind[i]);
      m_glow_bind[i] = nullptr;
    }

    if (m_glow_uniform[i])
    {
      wgpuBufferRelease(m_glow_uniform[i]);
      m_glow_uniform[i] = nullptr;
    }

    if (m_outline_glow_bind[i])
    {
      wgpuBindGroupRelease(m_outline_glow_bind[i]);
      m_outline_glow_bind[i] = nullptr;
    }

    if (m_outline_glow_uniform[i])
    {
      wgpuBufferRelease(m_outline_glow_uniform[i]);
      m_outline_glow_uniform[i] = nullptr;
    }

    if (m_active_glow_bind[i])
    {
      wgpuBindGroupRelease(m_active_glow_bind[i]);
      m_active_glow_bind[i] = nullptr;
    }

    if (m_active_glow_uniform[i])
    {
      wgpuBufferRelease(m_active_glow_uniform[i]);
      m_active_glow_uniform[i] = nullptr;
    }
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

  release_bloom_targets_();

  // Release the old view before the texture it refers to.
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

  if (width == 0 || height == 0)
    return true;

  WGPUTextureDescriptor tex_desc   = {};
  tex_desc.usage                   = WGPUTextureUsage_RenderAttachment;
  tex_desc.dimension               = WGPUTextureDimension_2D;
  tex_desc.size.width              = width;
  tex_desc.size.height             = height;
  tex_desc.size.depthOrArrayLayers = 1;
  tex_desc.format                  = c_depth_format;
  tex_desc.mipLevelCount           = 1;
  tex_desc.sampleCount             = 1;
  m_depth_texture                  = wgpuDeviceCreateTexture(m_device, &tex_desc);
  if (!m_depth_texture)
  {
    error = "Failed to create depth texture";
    return false;
  }

  WGPUTextureViewDescriptor view_desc = {};
  view_desc.format                    = c_depth_format;
  view_desc.dimension                 = WGPUTextureViewDimension_2D;
  view_desc.baseMipLevel              = 0;
  view_desc.mipLevelCount             = 1;
  view_desc.baseArrayLayer            = 0;
  view_desc.arrayLayerCount           = 1;
  view_desc.aspect                    = WGPUTextureAspect_DepthOnly;
  m_depth_view                        = wgpuTextureCreateView(m_depth_texture, &view_desc);
  if (!m_depth_view)
  {
    error = "Failed to create depth texture view";
    return false;
  }

  m_view_width  = width;
  m_view_height = height;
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

void Renderer::draw(WGPURenderPassEncoder pass, const glm::mat4& view_proj, const glm::vec3& camera_pos,
                    const Draw_options& options, const std::vector<qt::Index_range>* fill_ranges, Uniform_bank bank)
{
  if (!pass || !m_vertex_buffer)
    return;

  write_uniforms_(m_uniform_buffer[static_cast<size_t>(bank)], view_proj, camera_pos, options);

  wgpuRenderPassEncoderSetBindGroup(pass, 0, m_bind_group[static_cast<size_t>(bank)], 0, nullptr);
  wgpuRenderPassEncoderSetVertexBuffer(pass, 0, m_vertex_buffer, 0, WGPU_WHOLE_SIZE);

  if (options.edges)
  {
    wgpuRenderPassEncoderSetPipeline(pass, m_edge_pipeline);
    wgpuRenderPassEncoderSetIndexBuffer(pass, m_edge_index_buffer, WGPUIndexFormat_Uint32, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderDrawIndexed(pass, m_edge_index_count, 1, 0, 0, 0);
  }
  else
  {
    WGPURenderPipeline fill = options.back_face_cull ? m_fill_cull_pipeline : m_fill_nocull_pipeline;
    if (!options.depth_test)
      fill = options.back_face_cull ? m_fill_cull_nodepth_pipeline : m_fill_nocull_nodepth_pipeline;
    wgpuRenderPassEncoderSetPipeline(pass, fill);
    wgpuRenderPassEncoderSetIndexBuffer(pass, m_triangle_index_buffer, WGPUIndexFormat_Uint32, 0, WGPU_WHOLE_SIZE);
    if (fill_ranges && !fill_ranges->empty())
    {
      for (const qt::Index_range& range : *fill_ranges)
        wgpuRenderPassEncoderDrawIndexed(pass, range.count, 1, range.first, 0, 0);
    }
    else
      wgpuRenderPassEncoderDrawIndexed(pass, m_triangle_index_count, 1, 0, 0, 0);
  }
}

void Renderer::write_uniforms_(WGPUBuffer buffer, const glm::mat4& view_proj, const glm::vec3& camera_pos,
                               const Draw_options& options, float overlay_alpha, uint32_t view_w, uint32_t view_h,
                               float door_x)
{
  // GLM is column-major; WGSL mat4x4f expects the same layout.
  Uniforms_gpu u;
  u.view_proj           = view_proj;
  u.camera_pos_radius   = glm::vec4(camera_pos, options.light_radius_m);
  u.light_color_ambient = glm::vec4(glm::vec3(options.light_intensity), options.ambient);
  u.params = glm::vec4(options.grid ? 0.35f : 0.0f, options.grid_spacing_m, options.lighting ? 1.0f : 0.0f, overlay_alpha);
  const float vw = static_cast<float>(view_w ? view_w : m_view_width);
  const float vh = static_cast<float>(view_h ? view_h : m_view_height);
  const float cell = door_x >= 0.0f ? door_x : static_cast<float>(m_door.cell_px);
  u.door         = glm::vec4(cell, static_cast<float>(m_door.pattern), vw, vh);
  wgpuQueueWriteBuffer(m_queue, buffer, 0, &u, sizeof(u));
}

void Renderer::set_overlay(Overlay_slot slot, const qt::Mesh& mesh, bool depth_test, float alpha)
{
  assert(m_device && "set_overlay before init");

  Overlay_buffers& overlay = m_overlays[static_cast<size_t>(slot)];
  release_overlay_(overlay);

  if (mesh.vertices.empty() || mesh.triangle_indices.empty())
    return;

  overlay.vertex = create_buffer_(m_device, m_queue, WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst, mesh.vertices.data(),
                                  mesh.vertices.size() * sizeof(qt::Vertex));
  overlay.index  = create_buffer_(m_device, m_queue, WGPUBufferUsage_Index | WGPUBufferUsage_CopyDst,
                                  mesh.triangle_indices.data(), mesh.triangle_indices.size() * sizeof(uint32_t));
  overlay.index_count = static_cast<uint32_t>(mesh.triangle_indices.size());
  overlay.depth_test  = depth_test;
  overlay.alpha       = alpha;
}

void Renderer::draw_overlays(WGPURenderPassEncoder pass, const glm::mat4& view_proj, const glm::vec3& camera_pos,
                             const Draw_options& options, Uniform_bank bank, uint32_t view_w, uint32_t view_h)
{
  if (!pass)
    return;

  wgpuRenderPassEncoderSetBindGroup(pass, 0, m_bind_group[static_cast<size_t>(bank)], 0, nullptr);

  // Slot order is draw order: the translucent slots first, the opaque outline last. Clipped portals are small openings,
  // so they use a stronger alpha than the old oversized sheets; plane and face stay at 0.35.
  for (size_t slot = 0; slot < std::size(m_overlays); ++slot)
  {
    // The main camera sits inside the clip volume and the collision AABB; those slots are Aux only.
    const bool aux_only =
        slot == static_cast<size_t>(Overlay_slot::Hidden_leaves) || slot == static_cast<size_t>(Overlay_slot::Active_portals) ||
        slot == static_cast<size_t>(Overlay_slot::Frustum) || slot == static_cast<size_t>(Overlay_slot::Frustum_edges) ||
        slot == static_cast<size_t>(Overlay_slot::Active_portal_edges) ||
        slot == static_cast<size_t>(Overlay_slot::Hidden_leaf_edges);
    if (!(!aux_only || bank == Uniform_bank::Aux))
      continue;

    const Overlay_buffers& overlay = m_overlays[slot];
    if (overlay.vertex && overlay.index_count > 0)
    {
      float alpha = (slot == static_cast<size_t>(Overlay_slot::Frustum))          ? 0.18f
                    : (slot == static_cast<size_t>(Overlay_slot::Active_portals)) ? m_door.active_alpha
                    : (slot == static_cast<size_t>(Overlay_slot::Portals))        ? m_door.portal_alpha
                    : (slot == static_cast<size_t>(Overlay_slot::Csg))            ? 0.55f
                                                                                  : 0.35f;
      if (overlay.alpha > 0.0f)
        alpha = overlay.alpha;
      float door_x = -1.0f;
      if (slot == static_cast<size_t>(Overlay_slot::Portal_edges))
        door_x = m_portal_wire_px;
      else if (slot == static_cast<size_t>(Overlay_slot::Outline))
        door_x = 3.0f;
      else if (slot == static_cast<size_t>(Overlay_slot::Frustum_edges))
        door_x = 2.0f;
      else if (slot == static_cast<size_t>(Overlay_slot::Hidden_leaf_edges))
        door_x = m_hidden_leaf_wire_px;
      else if (slot == static_cast<size_t>(Overlay_slot::Active_portal_edges))
        door_x = m_active_portal_wire_px;
      write_uniforms_(m_overlay_uniform[static_cast<size_t>(bank)][slot], view_proj, camera_pos, options, alpha, view_w,
                        view_h, door_x);
      wgpuRenderPassEncoderSetBindGroup(pass, 0, m_overlay_bind[static_cast<size_t>(bank)][slot], 0, nullptr);
      WGPURenderPipeline pipeline = m_overlay_pipeline;
      if (slot == static_cast<size_t>(Overlay_slot::Portal_edges) ||
          slot == static_cast<size_t>(Overlay_slot::Outline) ||
          slot == static_cast<size_t>(Overlay_slot::Frustum_edges) ||
          slot == static_cast<size_t>(Overlay_slot::Hidden_leaf_edges) ||
          slot == static_cast<size_t>(Overlay_slot::Active_portal_edges))
        pipeline = overlay.depth_test ? m_wire_pipeline : m_wire_nodepth_pipeline;
      else if (slot == static_cast<size_t>(Overlay_slot::Frustum))
        pipeline = overlay.depth_test ? m_overlay_add_pipeline : m_overlay_add_nodepth_pipeline;
      else if (overlay.depth_test && (slot == static_cast<size_t>(Overlay_slot::Portals) ||
                                      slot == static_cast<size_t>(Overlay_slot::Active_portals)))
        pipeline = m_overlay_door_pipeline;
      else if (!overlay.depth_test)
        pipeline = m_overlay_nodepth_pipeline;
      wgpuRenderPassEncoderSetPipeline(pass, pipeline);
      wgpuRenderPassEncoderSetVertexBuffer(pass, 0, overlay.vertex, 0, WGPU_WHOLE_SIZE);
      wgpuRenderPassEncoderSetIndexBuffer(pass, overlay.index, WGPUIndexFormat_Uint32, 0, WGPU_WHOLE_SIZE);
      wgpuRenderPassEncoderDrawIndexed(pass, overlay.index_count, 1, 0, 0, 0);
    }
  }
}

void Renderer::set_glow(const qt::Mesh& mesh, bool depth_test)
{
  assert(m_device && "set_glow before init");

  release_overlay_(m_glow);
  if (mesh.vertices.empty() || mesh.triangle_indices.empty())
    return;

  m_glow.vertex = create_buffer_(m_device, m_queue, WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst, mesh.vertices.data(),
                                 mesh.vertices.size() * sizeof(qt::Vertex));
  m_glow.index  = create_buffer_(m_device, m_queue, WGPUBufferUsage_Index | WGPUBufferUsage_CopyDst, mesh.triangle_indices.data(),
                                mesh.triangle_indices.size() * sizeof(uint32_t));
  m_glow.index_count = static_cast<uint32_t>(mesh.triangle_indices.size());
  m_glow.depth_test  = depth_test;
}

void Renderer::release_bloom_targets_()
{
  for (int bank = 0; bank < 2; ++bank)
  {
    if (m_bloom_comp_bg[bank])
    {
      wgpuBindGroupRelease(m_bloom_comp_bg[bank]);
      m_bloom_comp_bg[bank] = nullptr;
    }

    if (m_bloom_blur_v[bank])
    {
      wgpuBindGroupRelease(m_bloom_blur_v[bank]);
      m_bloom_blur_v[bank] = nullptr;
    }

    if (m_bloom_blur_h[bank])
    {
      wgpuBindGroupRelease(m_bloom_blur_h[bank]);
      m_bloom_blur_h[bank] = nullptr;
    }

    if (m_bloom_b_view[bank])
    {
      wgpuTextureViewRelease(m_bloom_b_view[bank]);
      m_bloom_b_view[bank] = nullptr;
    }

    if (m_bloom_b_texture[bank])
    {
      wgpuTextureRelease(m_bloom_b_texture[bank]);
      m_bloom_b_texture[bank] = nullptr;
    }

    if (m_bloom_a_view[bank])
    {
      wgpuTextureViewRelease(m_bloom_a_view[bank]);
      m_bloom_a_view[bank] = nullptr;
    }

    if (m_bloom_a_texture[bank])
    {
      wgpuTextureRelease(m_bloom_a_texture[bank]);
      m_bloom_a_texture[bank] = nullptr;
    }

    m_bloom_width[bank]  = 0;
    m_bloom_height[bank] = 0;
  }
}

bool Renderer::ensure_bloom_targets_(Uniform_bank bank, uint32_t width, uint32_t height)
{
  const size_t i = static_cast<size_t>(bank);
  if (m_bloom_a_view[i] && m_bloom_width[i] == width && m_bloom_height[i] == height)
    return true;

  if (m_bloom_comp_bg[i])
  {
    wgpuBindGroupRelease(m_bloom_comp_bg[i]);
    m_bloom_comp_bg[i] = nullptr;
  }

  if (m_bloom_blur_v[i])
  {
    wgpuBindGroupRelease(m_bloom_blur_v[i]);
    m_bloom_blur_v[i] = nullptr;
  }

  if (m_bloom_blur_h[i])
  {
    wgpuBindGroupRelease(m_bloom_blur_h[i]);
    m_bloom_blur_h[i] = nullptr;
  }

  if (m_bloom_b_view[i])
  {
    wgpuTextureViewRelease(m_bloom_b_view[i]);
    m_bloom_b_view[i] = nullptr;
  }

  if (m_bloom_b_texture[i])
  {
    wgpuTextureRelease(m_bloom_b_texture[i]);
    m_bloom_b_texture[i] = nullptr;
  }

  if (m_bloom_a_view[i])
  {
    wgpuTextureViewRelease(m_bloom_a_view[i]);
    m_bloom_a_view[i] = nullptr;
  }

  if (m_bloom_a_texture[i])
  {
    wgpuTextureRelease(m_bloom_a_texture[i]);
    m_bloom_a_texture[i] = nullptr;
  }

  auto make_tex = [&]() -> WGPUTexture
  {
    WGPUTextureDescriptor desc   = {};
    desc.usage                   = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_TextureBinding;
    desc.dimension               = WGPUTextureDimension_2D;
    desc.size.width              = width;
    desc.size.height             = height;
    desc.size.depthOrArrayLayers = 1;
    desc.format                  = m_surface_format;
    desc.mipLevelCount           = 1;
    desc.sampleCount             = 1;
    return wgpuDeviceCreateTexture(m_device, &desc);
  };

  m_bloom_a_texture[i] = make_tex();
  m_bloom_b_texture[i] = make_tex();
  if (!m_bloom_a_texture[i] || !m_bloom_b_texture[i])
    return false;

  m_bloom_a_view[i] = wgpuTextureCreateView(m_bloom_a_texture[i], nullptr);
  m_bloom_b_view[i] = wgpuTextureCreateView(m_bloom_b_texture[i], nullptr);
  if (!m_bloom_a_view[i] || !m_bloom_b_view[i] || !m_bloom_blur_bgl || !m_bloom_comp_bgl || !m_bloom_uniform[i][0] ||
      !m_bloom_uniform[i][1] || !m_bloom_uniform[i][2] || !m_bloom_sampler)
    return false;

  WGPUBindGroupEntry blur_h_entries[3] = {};
  blur_h_entries[0].binding            = 0;
  blur_h_entries[0].textureView        = m_bloom_a_view[i];
  blur_h_entries[1].binding            = 1;
  blur_h_entries[1].sampler            = m_bloom_sampler;
  blur_h_entries[2].binding            = 2;
  blur_h_entries[2].buffer             = m_bloom_uniform[i][0];
  blur_h_entries[2].size               = 32;
  WGPUBindGroupDescriptor blur_h_desc  = {};
  blur_h_desc.layout                   = m_bloom_blur_bgl;
  blur_h_desc.entryCount               = 3;
  blur_h_desc.entries                  = blur_h_entries;
  m_bloom_blur_h[i]                    = wgpuDeviceCreateBindGroup(m_device, &blur_h_desc);

  WGPUBindGroupEntry blur_v_entries[3] = {};
  blur_v_entries[0].binding            = 0;
  blur_v_entries[0].textureView        = m_bloom_b_view[i];
  blur_v_entries[1].binding            = 1;
  blur_v_entries[1].sampler            = m_bloom_sampler;
  blur_v_entries[2].binding            = 2;
  blur_v_entries[2].buffer             = m_bloom_uniform[i][1];
  blur_v_entries[2].size               = 32;
  WGPUBindGroupDescriptor blur_v_desc  = {};
  blur_v_desc.layout                   = m_bloom_blur_bgl;
  blur_v_desc.entryCount               = 3;
  blur_v_desc.entries                  = blur_v_entries;
  m_bloom_blur_v[i]                    = wgpuDeviceCreateBindGroup(m_device, &blur_v_desc);

  WGPUBindGroupEntry comp_entries[3] = {};
  comp_entries[0].binding            = 0;
  comp_entries[0].textureView        = m_bloom_a_view[i];
  comp_entries[1].binding            = 1;
  comp_entries[1].sampler            = m_bloom_sampler;
  comp_entries[2].binding            = 2;
  comp_entries[2].buffer             = m_bloom_uniform[i][2];
  comp_entries[2].size               = 32;
  WGPUBindGroupDescriptor comp_desc  = {};
  comp_desc.layout                   = m_bloom_comp_bgl;
  comp_desc.entryCount               = 3;
  comp_desc.entries                  = comp_entries;
  m_bloom_comp_bg[i]                 = wgpuDeviceCreateBindGroup(m_device, &comp_desc);

  if (!m_bloom_blur_h[i] || !m_bloom_blur_v[i] || !m_bloom_comp_bg[i])
    return false;

  m_bloom_width[i]  = width;
  m_bloom_height[i] = height;
  return true;
}

bool Renderer::create_bloom_pipelines_(std::string& error)
{
  WGPUShaderModule blur_shader = create_shader_module_(m_device, c_bloom_blur_wgsl);
  WGPUShaderModule comp_shader = create_shader_module_(m_device, c_bloom_comp_wgsl);
  if (!blur_shader || !comp_shader)
  {
    if (blur_shader)
      wgpuShaderModuleRelease(blur_shader);

    if (comp_shader)
      wgpuShaderModuleRelease(comp_shader);
    error = "Failed to create bloom WGSL shader module";
    return false;
  }

  WGPUSamplerDescriptor samp = {};
  samp.addressModeU          = WGPUAddressMode_ClampToEdge;
  samp.addressModeV          = WGPUAddressMode_ClampToEdge;
  samp.addressModeW          = WGPUAddressMode_ClampToEdge;
  samp.magFilter             = WGPUFilterMode_Linear;
  samp.minFilter             = WGPUFilterMode_Linear;
  samp.mipmapFilter          = WGPUMipmapFilterMode_Nearest;
  samp.maxAnisotropy         = 1;
  m_bloom_sampler            = wgpuDeviceCreateSampler(m_device, &samp);

  WGPUBufferDescriptor ubo = {};
  ubo.usage                = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
  ubo.size                 = 32;
  for (int bank = 0; bank < 2; ++bank)
  {
    for (int stage = 0; stage < 3; ++stage)
    {
      m_bloom_uniform[bank][stage] = wgpuDeviceCreateBuffer(m_device, &ubo);
    }
  }

  WGPUBindGroupLayoutEntry blur_entries[3] = {};
  blur_entries[0].binding                  = 0;
  blur_entries[0].visibility               = WGPUShaderStage_Fragment;
  blur_entries[0].texture.sampleType       = WGPUTextureSampleType_Float;
  blur_entries[0].texture.viewDimension    = WGPUTextureViewDimension_2D;
  blur_entries[1].binding                  = 1;
  blur_entries[1].visibility               = WGPUShaderStage_Fragment;
  blur_entries[1].sampler.type             = WGPUSamplerBindingType_Filtering;
  blur_entries[2].binding                  = 2;
  blur_entries[2].visibility               = WGPUShaderStage_Fragment;
  blur_entries[2].buffer.type              = WGPUBufferBindingType_Uniform;
  blur_entries[2].buffer.minBindingSize    = 32;
  WGPUBindGroupLayoutDescriptor blur_bgl   = {};
  blur_bgl.entryCount                      = 3;
  blur_bgl.entries                         = blur_entries;
  m_bloom_blur_bgl                         = wgpuDeviceCreateBindGroupLayout(m_device, &blur_bgl);
  m_bloom_comp_bgl                         = wgpuDeviceCreateBindGroupLayout(m_device, &blur_bgl);

  WGPUPipelineLayoutDescriptor blur_pll = {};
  blur_pll.bindGroupLayoutCount         = 1;
  blur_pll.bindGroupLayouts             = &m_bloom_blur_bgl;
  m_bloom_blur_layout                   = wgpuDeviceCreatePipelineLayout(m_device, &blur_pll);
  WGPUPipelineLayoutDescriptor comp_pll = {};
  comp_pll.bindGroupLayoutCount         = 1;
  comp_pll.bindGroupLayouts             = &m_bloom_comp_bgl;
  m_bloom_comp_layout                   = wgpuDeviceCreatePipelineLayout(m_device, &comp_pll);

  auto make_full = [&](WGPUShaderModule shader, const char* fs, bool additive) -> WGPURenderPipeline
  {
    WGPUBlendState blend  = {};
    blend.color.operation = WGPUBlendOperation_Add;
    blend.color.srcFactor = WGPUBlendFactor_One;
    blend.color.dstFactor = WGPUBlendFactor_One;
    blend.alpha.operation = WGPUBlendOperation_Add;
    blend.alpha.srcFactor = WGPUBlendFactor_Zero;
    blend.alpha.dstFactor = WGPUBlendFactor_One;

    WGPUColorTargetState target = {};
    target.format               = m_surface_format;
    target.writeMask            = WGPUColorWriteMask_All;
    if (additive)
      target.blend = &blend;

    WGPUFragmentState fragment = {};
    fragment.module            = shader;
    fragment.entryPoint        = {fs, WGPU_STRLEN};
    fragment.targetCount       = 1;
    fragment.targets           = &target;

    WGPURenderPipelineDescriptor desc = {};
    desc.layout                       = additive ? m_bloom_comp_layout : m_bloom_blur_layout;
    desc.vertex.module                = shader;
    desc.vertex.entryPoint            = {"vs_full", WGPU_STRLEN};
    desc.fragment                     = &fragment;
    desc.primitive.topology           = WGPUPrimitiveTopology_TriangleList;
    desc.primitive.frontFace          = WGPUFrontFace_CCW;
    desc.primitive.cullMode           = WGPUCullMode_None;
    desc.multisample.count            = 1;
    desc.multisample.mask             = ~0u;
    return wgpuDeviceCreateRenderPipeline(m_device, &desc);
  };

  m_bloom_blur_pipeline = make_full(blur_shader, "fs_blur", false);
  m_bloom_comp_pipeline = make_full(comp_shader, "fs_comp", true);
  wgpuShaderModuleRelease(blur_shader);
  wgpuShaderModuleRelease(comp_shader);

  if (!m_bloom_sampler || !m_bloom_blur_pipeline || !m_bloom_comp_pipeline)
  {
    error = "Failed to create bloom pipelines";
    return false;
  }

  for (int bank = 0; bank < 2; ++bank)
  {
    for (int stage = 0; stage < 3; ++stage)
    {
      if (!m_bloom_uniform[bank][stage])
      {
        error = "Failed to create bloom uniform buffers";
        return false;
      }
    }
  }

  return true;
}

void Renderer::apply_bloom(WGPUCommandEncoder encoder, WGPUTextureView dest, WGPUTextureView depth, const glm::mat4& view_proj,
                           const glm::vec3& camera_pos, const Draw_options& options, Uniform_bank bank, uint32_t view_w,
                           uint32_t view_h)
{
  if (!encoder || !dest || !depth || !m_bloom.enabled || m_bloom.intensity <= 0.0f || view_w == 0 || view_h == 0)
    return;

  const Overlay_buffers& outline = m_overlays[static_cast<size_t>(Overlay_slot::Outline)];
  const bool             have_outline = outline.vertex && outline.index_count > 0;
  const bool             have_glow    = m_glow.vertex && m_glow.index_count > 0;
  const Overlay_buffers& active       = m_overlays[static_cast<size_t>(Overlay_slot::Active_portal_edges)];
  const bool             have_active  = bank == Uniform_bank::Aux && active.vertex && active.index_count > 0;
  if (!have_outline && !have_glow && !have_active)
    return;

  if (!ensure_bloom_targets_(bank, view_w, view_h) || !m_bloom_blur_pipeline || !m_bloom_comp_pipeline)
    return;

  const size_t bi = static_cast<size_t>(bank);
  if (have_outline)
    write_uniforms_(m_outline_glow_uniform[bi], view_proj, camera_pos, options, 0.0f, view_w, view_h, 3.0f);

  if (have_glow)
  {
    // Thin portal strokes lose most of their energy in the blur, so the glow source is at least 3 px.
    const float glow_px = m_portal_wire_px > 3.0f ? m_portal_wire_px : 3.0f;
    write_uniforms_(m_glow_uniform[bi], view_proj, camera_pos, options, 0.0f, view_w, view_h, glow_px);
  }

  if (have_active)
  {
    const float active_glow_px = m_active_portal_wire_px > 3.0f ? m_active_portal_wire_px : 3.0f;
    write_uniforms_(m_active_glow_uniform[bi], view_proj, camera_pos, options, 0.0f, view_w, view_h, active_glow_px);
  }

  WGPURenderPassColorAttachment glow_color = {};
  glow_color.view                          = m_bloom_a_view[bi];
  glow_color.depthSlice                    = WGPU_DEPTH_SLICE_UNDEFINED;
  glow_color.loadOp                        = WGPULoadOp_Clear;
  glow_color.storeOp                       = WGPUStoreOp_Store;
  glow_color.clearValue                    = {0.0, 0.0, 0.0, 1.0};

  WGPURenderPassDepthStencilAttachment glow_depth = {};
  glow_depth.view                                 = depth;
  glow_depth.depthLoadOp                          = WGPULoadOp_Load;
  glow_depth.depthStoreOp                         = WGPUStoreOp_Store;
  glow_depth.depthClearValue                      = 1.0f;

  WGPURenderPassDescriptor glow_desc = {};
  glow_desc.colorAttachmentCount     = 1;
  glow_desc.colorAttachments         = &glow_color;
  glow_desc.depthStencilAttachment   = &glow_depth;

  WGPURenderPassEncoder glow_pass = wgpuCommandEncoderBeginRenderPass(encoder, &glow_desc);
  if (have_outline)
  {
    wgpuRenderPassEncoderSetPipeline(glow_pass, m_wire_nodepth_pipeline);
    wgpuRenderPassEncoderSetBindGroup(glow_pass, 0, m_outline_glow_bind[bi], 0, nullptr);
    wgpuRenderPassEncoderSetVertexBuffer(glow_pass, 0, outline.vertex, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderSetIndexBuffer(glow_pass, outline.index, WGPUIndexFormat_Uint32, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderDrawIndexed(glow_pass, outline.index_count, 1, 0, 0, 0);
  }

  if (have_glow)
  {
    wgpuRenderPassEncoderSetPipeline(glow_pass, m_glow.depth_test ? m_wire_pipeline : m_wire_nodepth_pipeline);
    wgpuRenderPassEncoderSetBindGroup(glow_pass, 0, m_glow_bind[bi], 0, nullptr);
    wgpuRenderPassEncoderSetVertexBuffer(glow_pass, 0, m_glow.vertex, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderSetIndexBuffer(glow_pass, m_glow.index, WGPUIndexFormat_Uint32, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderDrawIndexed(glow_pass, m_glow.index_count, 1, 0, 0, 0);
  }

  if (have_active)
  {
    wgpuRenderPassEncoderSetPipeline(glow_pass, active.depth_test ? m_wire_pipeline : m_wire_nodepth_pipeline);
    wgpuRenderPassEncoderSetBindGroup(glow_pass, 0, m_active_glow_bind[bi], 0, nullptr);
    wgpuRenderPassEncoderSetVertexBuffer(glow_pass, 0, active.vertex, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderSetIndexBuffer(glow_pass, active.index, WGPUIndexFormat_Uint32, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderDrawIndexed(glow_pass, active.index_count, 1, 0, 0, 0);
  }

  wgpuRenderPassEncoderEnd(glow_pass);
  wgpuRenderPassEncoderRelease(glow_pass);

  struct Bloom_uniforms_gpu
  {
    glm::vec4 params;
    glm::vec4 dir;
  };
  const float radius = m_bloom.radius_px < 1.0f ? 1.0f : m_bloom.radius_px;

  auto blur_pass = [&](WGPUTextureView target, WGPUBindGroup bind, WGPUBuffer uniform, float dx, float dy)
  {
    Bloom_uniforms_gpu u;
    u.params = glm::vec4(static_cast<float>(view_w), static_cast<float>(view_h), radius, m_bloom.intensity);
    u.dir    = glm::vec4(dx, dy, 0.0f, 0.0f);
    wgpuQueueWriteBuffer(m_queue, uniform, 0, &u, sizeof(u));

    WGPURenderPassColorAttachment color = {};
    color.view                          = target;
    color.depthSlice                    = WGPU_DEPTH_SLICE_UNDEFINED;
    color.loadOp                        = WGPULoadOp_Clear;
    color.storeOp                       = WGPUStoreOp_Store;
    color.clearValue                    = {0.0, 0.0, 0.0, 1.0};
    WGPURenderPassDescriptor desc       = {};
    desc.colorAttachmentCount           = 1;
    desc.colorAttachments               = &color;
    WGPURenderPassEncoder pass          = wgpuCommandEncoderBeginRenderPass(encoder, &desc);
    wgpuRenderPassEncoderSetPipeline(pass, m_bloom_blur_pipeline);
    wgpuRenderPassEncoderSetBindGroup(pass, 0, bind, 0, nullptr);
    wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);
  };

  blur_pass(m_bloom_b_view[bi], m_bloom_blur_h[bi], m_bloom_uniform[bi][0], 1.0f, 0.0f);
  blur_pass(m_bloom_a_view[bi], m_bloom_blur_v[bi], m_bloom_uniform[bi][1], 0.0f, 1.0f);

  Bloom_uniforms_gpu cu;
  cu.params = glm::vec4(static_cast<float>(view_w), static_cast<float>(view_h), radius, m_bloom.intensity);
  cu.dir    = glm::vec4(0.0f);
  wgpuQueueWriteBuffer(m_queue, m_bloom_uniform[bi][2], 0, &cu, sizeof(cu));

  WGPURenderPassColorAttachment comp_color = {};
  comp_color.view                          = dest;
  comp_color.depthSlice                    = WGPU_DEPTH_SLICE_UNDEFINED;
  comp_color.loadOp                        = WGPULoadOp_Load;
  comp_color.storeOp                       = WGPUStoreOp_Store;
  WGPURenderPassDescriptor comp_desc       = {};
  comp_desc.colorAttachmentCount           = 1;
  comp_desc.colorAttachments               = &comp_color;
  WGPURenderPassEncoder comp_pass          = wgpuCommandEncoderBeginRenderPass(encoder, &comp_desc);
  wgpuRenderPassEncoderSetPipeline(comp_pass, m_bloom_comp_pipeline);
  wgpuRenderPassEncoderSetBindGroup(comp_pass, 0, m_bloom_comp_bg[bi], 0, nullptr);
  wgpuRenderPassEncoderDraw(comp_pass, 3, 1, 0, 0);
  wgpuRenderPassEncoderEnd(comp_pass);
  wgpuRenderPassEncoderRelease(comp_pass);
}

namespace
{
const char* c_bloom_blur_wgsl = R"(
struct Bloom {
  params : vec4f, // x width, y height, z radius px, w intensity
  dir : vec4f,    // xy blur direction in texels
};

@group(0) @binding(0) var src : texture_2d<f32>;
@group(0) @binding(1) var samp : sampler;
@group(0) @binding(2) var<uniform> bloom : Bloom;

@vertex
fn vs_full(@builtin(vertex_index) i : u32) -> @builtin(position) vec4f {
  var p = array<vec2f, 3>(vec2f(-1.0, -1.0), vec2f(3.0, -1.0), vec2f(-1.0, 3.0));
  return vec4f(p[i], 0.0, 1.0);
}

@fragment
fn fs_blur(@builtin(position) pos : vec4f) -> @location(0) vec4f {
  let size = max(bloom.params.xy, vec2f(1.0, 1.0));
  let uv = pos.xy / size;
  let step = bloom.dir.xy * bloom.params.z / size;
  var acc = vec3f(0.0);
  var wsum = 0.0;
  for (var i = -8; i <= 8; i++) {
    let t = f32(i) / 8.0;
    let w = exp(-2.4 * t * t);
    acc += textureSample(src, samp, uv + step * t).rgb * w;
    wsum += w;
  }
  return vec4f(acc / wsum, 1.0);
}
)";

const char* c_bloom_comp_wgsl = R"(
struct Bloom {
  params : vec4f, // x width, y height, z radius px, w intensity
  dir : vec4f,
};

@group(0) @binding(0) var src : texture_2d<f32>;
@group(0) @binding(1) var samp : sampler;
@group(0) @binding(2) var<uniform> bloom : Bloom;

@vertex
fn vs_full(@builtin(vertex_index) i : u32) -> @builtin(position) vec4f {
  var p = array<vec2f, 3>(vec2f(-1.0, -1.0), vec2f(3.0, -1.0), vec2f(-1.0, 3.0));
  return vec4f(p[i], 0.0, 1.0);
}

@fragment
fn fs_comp(@builtin(position) pos : vec4f) -> @location(0) vec4f {
  let size = max(bloom.params.xy, vec2f(1.0, 1.0));
  let uv = pos.xy / size;
  let c = textureSample(src, samp, uv).rgb * bloom.params.w;
  return vec4f(c, 0.0);
}
)";

const char* c_shader_wgsl = R"(
struct Uniforms {
  view_proj : mat4x4f,
  camera_pos_radius : vec4f,   // xyz camera position (m), w light radius (m)
  light_color_ambient : vec4f, // rgb light color * intensity, w ambient
  params : vec4f,              // x grid strength, y grid spacing (m), z lighting on, w overlay alpha
  door : vec4f,                // x dither cell (px), y pattern, z viewport width, w viewport height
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
  // Translucent highlight: vertex color, unlit. Alpha comes from uniforms.params.w (set per overlay slot).
  return vec4f(in.color, uniforms.params.w);
}

// Screen door: keep a pixel when the slot alpha beats a 4x4 Bayer threshold, otherwise discard it.
// Kept pixels are opaque, so there is no blending and no sorting.
@fragment
fn fs_overlay_door(in : VertexOutput) -> @location(0) vec4f {
  let cell = max(uniforms.door.x, 1.0);
  let pf = floor(in.position.xy / cell);
  let px = vec2u(u32(pf.x) & 3u, u32(pf.y) & 3u);
  var threshold = 0.0;
  if (uniforms.door.y < 0.5) {
    var bayer = array<f32, 16>(0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0, 3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);
    threshold = (bayer[px.y * 4u + px.x] + 0.5) / 16.0;
  } else if (uniforms.door.y < 1.5) {
    threshold = select(0.75, 0.25, ((px.x + px.y) & 1u) == 0u);
  } else {
    threshold = (f32(px.y) + 0.5) / 4.0;
  }
  if (uniforms.params.w <= threshold) {
    discard;
  }
  return vec4f(in.color, 1.0);
}


struct WireOutput {
  @builtin(position) position : vec4f,
  @location(0) color : vec3f,
  @location(1) across_px : f32,
};

@vertex
fn vs_wire(in : VertexInput, @builtin(vertex_index) vid : u32) -> WireOutput {
  var out : WireOutput;
  let corner = vid % 4u;
  let side = select(-1.0, 1.0, corner == 1u || corner == 3u);
  let viewport = max(uniforms.door.zw, vec2f(1.0, 1.0));
  // Wire slots store the stroke width in uniforms.door.x. Half-extent is half the stroke plus a 1 px fade.
  let stroke = max(uniforms.door.x, 0.5);
  let half = stroke * 0.5;
  let half_px = half + 1.0;

  var clip = uniforms.view_proj * vec4f(in.position, 1.0);
  let clip_other = uniforms.view_proj * vec4f(in.normal, 1.0);
  if (clip.w > 0.0001 && clip_other.w > 0.0001) {
    let ndc = clip.xy / clip.w;
    let ndc_other = clip_other.xy / clip_other.w;
    var dir = (ndc_other - ndc) * viewport;
    let len = length(dir);
    if (len > 0.0001) {
      dir = dir / len;
      let n = vec2f(-dir.y, dir.x);
      // Square caps: push each end outward so neighbouring edges meet at the corner.
      let outward = select(-dir, dir, corner >= 2u);
      let offset_px = n * side * half_px + outward * half_px;
      let offset_ndc = offset_px * 2.0 / viewport;
      clip.x = clip.x + offset_ndc.x * clip.w;
      clip.y = clip.y + offset_ndc.y * clip.w;
    }
  }
  out.position = clip;
  out.color = in.color;
  out.across_px = side * half_px;
  return out;
}

@fragment
fn fs_wire(in : WireOutput) -> @location(0) vec4f {
  let dist = abs(in.across_px);
  let half = max(uniforms.door.x, 0.5) * 0.5;
  let aa = max(fwidth(in.across_px), 0.75);
  let alpha = 1.0 - smoothstep(half - aa, half + aa, dist);
  if (alpha < 0.02) {
    discard;
  }
  return vec4f(in.color, alpha);
}

@fragment
fn fs_outline(in : VertexOutput) -> @location(0) vec4f {
  // Opaque and unlit: the outline keeps its color whatever the light does.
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
                                    WGPUTextureFormat color_format, bool depth_test, bool blend, bool additive,
                                    const char* vs_entry)
{
  // Default overlay: source alpha over the destination. Additive (frustum fill) lets overlapping faces stack.
  WGPUBlendState blend_state  = {};
  blend_state.color.operation = WGPUBlendOperation_Add;
  blend_state.color.srcFactor = WGPUBlendFactor_SrcAlpha;
  blend_state.color.dstFactor = additive ? WGPUBlendFactor_One : WGPUBlendFactor_OneMinusSrcAlpha;
  // Keep framebuffer alpha: Aux is shown with ImGui AddImage, which multiplies by the texture alpha.
  blend_state.alpha.operation = WGPUBlendOperation_Add;
  blend_state.alpha.srcFactor = WGPUBlendFactor_Zero;
  blend_state.alpha.dstFactor = WGPUBlendFactor_One;

  WGPUColorTargetState color_target = {};
  color_target.format               = color_format;
  color_target.writeMask            = WGPUColorWriteMask_All;
  if (blend)
    color_target.blend = &blend_state;

  WGPUFragmentState fragment = {};
  fragment.module            = shader;
  fragment.entryPoint        = {fs_entry, WGPU_STRLEN};
  fragment.targetCount       = 1;
  fragment.targets           = &color_target;

  // With depth_test: Less + depth writes, the nearest surface wins. Without: Always and no writes, so the
  // draw order alone decides what shows (painter's algorithm). Stencil is unused, so its ops are explicit no-ops.
  WGPUStencilFaceState stencil_face = {};
  stencil_face.compare              = WGPUCompareFunction_Always;
  stencil_face.failOp               = WGPUStencilOperation_Keep;
  stencil_face.depthFailOp          = WGPUStencilOperation_Keep;
  stencil_face.passOp               = WGPUStencilOperation_Keep;

  WGPUDepthStencilState depth_state = {};
  depth_state.format                = c_depth_format;
  // Blended surfaces are depth tested but do not write depth: what is behind a translucent plane stays visible.
  depth_state.depthWriteEnabled = (depth_test && !blend) ? WGPUOptionalBool_True : WGPUOptionalBool_False;
  depth_state.depthCompare      = depth_test ? WGPUCompareFunction_Less : WGPUCompareFunction_Always;
  depth_state.stencilFront      = stencil_face;
  depth_state.stencilBack       = stencil_face;
  depth_state.stencilReadMask   = 0xFFFFFFFFu;
  depth_state.stencilWriteMask  = 0xFFFFFFFFu;

  WGPURenderPipelineDescriptor desc = {};
  desc.layout                       = layout;
  desc.vertex.module                = shader;
  desc.vertex.entryPoint            = {vs_entry, WGPU_STRLEN};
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

// Release an overlay's GPU buffers and leave it empty.
void release_overlay_(Overlay_buffers& overlay)
{
  if (overlay.index)
    wgpuBufferRelease(overlay.index);

  if (overlay.vertex)
    wgpuBufferRelease(overlay.vertex);
  overlay = Overlay_buffers{};
}
} // namespace
