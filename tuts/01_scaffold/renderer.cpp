#include "renderer.h"

#include <cstring>

namespace
{
extern const char* c_shader_wgsl;
WGPUShaderModule   create_shader_module_(WGPUDevice device, const char* code);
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

  // Interleaved position (xyz) + color (rgb)
  const float vertices[] = {
      // pos               // color
      0.0f, 0.6f, 0.0f, 1.0f, 0.35f, 0.35f, -0.6f, -0.5f, 0.0f, 0.35f, 1.0f, 0.35f, 0.6f, -0.5f, 0.0f, 0.35f, 0.45f, 1.0f,
  };

  WGPUBufferDescriptor vbo_desc = {};
  vbo_desc.usage                = WGPUBufferUsage_Vertex | WGPUBufferUsage_CopyDst;
  vbo_desc.size                 = sizeof(vertices);
  vbo_desc.mappedAtCreation     = false;
  m_vertex_buffer               = wgpuDeviceCreateBuffer(m_device, &vbo_desc);
  wgpuQueueWriteBuffer(m_queue, m_vertex_buffer, 0, vertices, sizeof(vertices));

  WGPUBufferDescriptor ubo_desc = {};
  ubo_desc.usage                = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
  ubo_desc.size                 = sizeof(float) * 16;
  ubo_desc.mappedAtCreation     = false;
  m_uniform_buffer              = wgpuDeviceCreateBuffer(m_device, &ubo_desc);

  WGPUBindGroupLayoutEntry bgl_entry = {};
  bgl_entry.binding                  = 0;
  bgl_entry.visibility               = WGPUShaderStage_Vertex;
  bgl_entry.buffer.type              = WGPUBufferBindingType_Uniform;
  bgl_entry.buffer.minBindingSize    = sizeof(float) * 16;

  WGPUBindGroupLayoutDescriptor bgl_desc = {};
  bgl_desc.entryCount                    = 1;
  bgl_desc.entries                       = &bgl_entry;
  WGPUBindGroupLayout bgl                = wgpuDeviceCreateBindGroupLayout(m_device, &bgl_desc);

  WGPUBindGroupEntry bg_entry = {};
  bg_entry.binding            = 0;
  bg_entry.buffer             = m_uniform_buffer;
  bg_entry.offset             = 0;
  bg_entry.size               = sizeof(float) * 16;

  WGPUBindGroupDescriptor bg_desc = {};
  bg_desc.layout                  = bgl;
  bg_desc.entryCount              = 1;
  bg_desc.entries                 = &bg_entry;
  m_bind_group                    = wgpuDeviceCreateBindGroup(m_device, &bg_desc);

  WGPUPipelineLayoutDescriptor pll_desc = {};
  pll_desc.bindGroupLayoutCount         = 1;
  pll_desc.bindGroupLayouts             = &bgl;
  WGPUPipelineLayout pipeline_layout    = wgpuDeviceCreatePipelineLayout(m_device, &pll_desc);

  WGPUVertexAttribute attrs[2] = {};
  attrs[0].format              = WGPUVertexFormat_Float32x3;
  attrs[0].offset              = 0;
  attrs[0].shaderLocation      = 0;
  attrs[1].format              = WGPUVertexFormat_Float32x3;
  attrs[1].offset              = sizeof(float) * 3;
  attrs[1].shaderLocation      = 1;

  WGPUVertexBufferLayout vbl = {};
  vbl.arrayStride            = sizeof(float) * 6;
  vbl.stepMode               = WGPUVertexStepMode_Vertex;
  vbl.attributeCount         = 2;
  vbl.attributes             = attrs;

  WGPUColorTargetState color_target = {};
  color_target.format               = m_surface_format;
  color_target.writeMask            = WGPUColorWriteMask_All;

  WGPUFragmentState fragment = {};
  fragment.module            = shader;
  fragment.entryPoint        = {"fs_main", WGPU_STRLEN};
  fragment.targetCount       = 1;
  fragment.targets           = &color_target;

  WGPURenderPipelineDescriptor pipeline_desc = {};
  pipeline_desc.layout                       = pipeline_layout;
  pipeline_desc.vertex.module                = shader;
  pipeline_desc.vertex.entryPoint            = {"vs_main", WGPU_STRLEN};
  pipeline_desc.vertex.bufferCount           = 1;
  pipeline_desc.vertex.buffers               = &vbl;
  pipeline_desc.fragment                     = &fragment;
  pipeline_desc.primitive.topology           = WGPUPrimitiveTopology_TriangleList;
  pipeline_desc.primitive.frontFace          = WGPUFrontFace_CCW;
  pipeline_desc.primitive.cullMode           = WGPUCullMode_None;
  pipeline_desc.multisample.count            = 1;
  pipeline_desc.multisample.mask             = ~0u;

  m_pipeline = wgpuDeviceCreateRenderPipeline(m_device, &pipeline_desc);

  wgpuPipelineLayoutRelease(pipeline_layout);
  wgpuBindGroupLayoutRelease(bgl);
  wgpuShaderModuleRelease(shader);

  if (!m_pipeline || !m_vertex_buffer || !m_uniform_buffer || !m_bind_group)
  {
    error = "Failed to create WebGPU triangle pipeline resources";
    shutdown();
    return false;
  }

  return true;
}

void Renderer::shutdown()
{
  if (m_pipeline)
  {
    wgpuRenderPipelineRelease(m_pipeline);
    m_pipeline = nullptr;
  }

  if (m_bind_group)
  {
    wgpuBindGroupRelease(m_bind_group);
    m_bind_group = nullptr;
  }

  if (m_uniform_buffer)
  {
    wgpuBufferRelease(m_uniform_buffer);
    m_uniform_buffer = nullptr;
  }

  if (m_vertex_buffer)
  {
    wgpuBufferRelease(m_vertex_buffer);
    m_vertex_buffer = nullptr;
  }

  if (m_queue)
  {
    wgpuQueueRelease(m_queue);
    m_queue = nullptr;
  }

  m_device = nullptr;
}

void Renderer::draw(WGPURenderPassEncoder pass, const glm::mat4& mvp)
{
  if (!m_pipeline || !pass)
    return;

  // GLM is column-major; WGSL mat4x4f expects the same layout.
  wgpuQueueWriteBuffer(m_queue, m_uniform_buffer, 0, &mvp[0][0], sizeof(float) * 16);

  wgpuRenderPassEncoderSetPipeline(pass, m_pipeline);
  wgpuRenderPassEncoderSetBindGroup(pass, 0, m_bind_group, 0, nullptr);
  wgpuRenderPassEncoderSetVertexBuffer(pass, 0, m_vertex_buffer, 0, sizeof(float) * 6 * 3);
  wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
}

namespace
{
const char* c_shader_wgsl = R"(
struct Uniforms {
  mvp : mat4x4f,
};

@group(0) @binding(0) var<uniform> uniforms : Uniforms;

struct VertexInput {
  @location(0) position : vec3f,
  @location(1) color : vec3f,
};

struct VertexOutput {
  @builtin(position) position : vec4f,
  @location(0) color : vec3f,
};

@vertex
fn vs_main(in : VertexInput) -> VertexOutput {
  var out : VertexOutput;
  out.position = uniforms.mvp * vec4f(in.position, 1.0);
  out.color = in.color;
  return out;
}

@fragment
fn fs_main(in : VertexOutput) -> @location(0) vec4f {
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
} // namespace
