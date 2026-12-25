#pragma once

// Procedural space sky: stars, a galactic band, nebula clouds, a ringed planet, a moon, and a sun glow.
// No textures: the fragment shader turns each pixel into a world direction (inverse view-projection) and shades that
// direction. Drawn first in a pass, with no depth write, so the scene covers it.

#include <webgpu/webgpu.h>

#include <glm/glm.hpp>

#include <string>

namespace qt
{

struct Sky_options
{
  bool  enabled         = true;
  float star_brightness = 1.0f; // 0 hides the stars
  float nebula          = 1.0f; // 0 hides the nebula and the galactic glow
  bool  planet          = true; // ringed planet, moon, and sun glow
};

class Sky_renderer
{
 public:
  // Two uniform banks so the main pass and the aux pass can share one submit (see Uniform_bank in renderer.h).
  bool init(WGPUDevice device, WGPUTextureFormat color_format, std::string& error);
  void shutdown();
  bool ready() const { return m_pipeline != nullptr; }

  // Draw into an already begun pass that has a Depth32Float attachment. Does nothing when disabled or not ready.
  void draw(WGPURenderPassEncoder pass, const glm::mat4& view_proj, int bank);

  Sky_options options;

 private:
  WGPUDevice          m_device{nullptr};
  WGPUQueue           m_queue{nullptr};
  WGPUBuffer          m_uniform[2]{nullptr, nullptr};
  WGPUBindGroup       m_bind_group[2]{nullptr, nullptr};
  WGPUBindGroupLayout m_bgl{nullptr};
  WGPUPipelineLayout  m_layout{nullptr};
  WGPURenderPipeline  m_pipeline{nullptr};
};

} // namespace qt
