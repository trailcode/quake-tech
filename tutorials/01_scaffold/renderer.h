#pragma once

#include <webgpu/webgpu.h>

#include <glm/glm.hpp>
#include <string>

// Colored triangle drawn with WGSL via WebGPU (native + Emscripten).
class Renderer
{
 public:
  bool init(WGPUDevice device, WGPUTextureFormat surface_format, std::string& error);
  void shutdown();

  void      set_clear_color(const glm::vec4& color) { m_clear_color = color; }
  glm::vec4 get_clear_color() const { return m_clear_color; }

  // Draw the triangle into an already-begun render pass.
  void draw(WGPURenderPassEncoder pass, const glm::mat4& mvp);

 private:
  WGPUDevice         m_device{nullptr};
  WGPUQueue          m_queue{nullptr};
  WGPUBuffer         m_vertex_buffer{nullptr};
  WGPUBuffer         m_uniform_buffer{nullptr};
  WGPUBindGroup      m_bind_group{nullptr};
  WGPURenderPipeline m_pipeline{nullptr};
  WGPUTextureFormat  m_surface_format{WGPUTextureFormat_Undefined};
  glm::vec4          m_clear_color{0.12f, 0.14f, 0.18f, 1.0f};
};
