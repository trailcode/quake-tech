// pvs: BSP / PVS world generation and rendering (Dear ImGui + GLFW + WebGPU + GLM).
// Native: wgpu-native or Dawn. Emscripten: emdawnwebgpu.
// Tutorial 01: scaffold (triangle + ImGui). Platform setup lives in quake-tech-lib (platform/wgpu_app.h).
// Emscripten HiDPI: see third_party/imgui/PATCHES.md (imgui#7519).

#include <platform/wgpu_app.h>

#include "renderer.h"

#include "imgui.h"
#include "imgui_impl_wgpu.h"

#include <cstdio>
#include <string>

#include <GLFW/glfw3.h>
#include <webgpu/webgpu.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#ifdef __EMSCRIPTEN__
#include "emscripten/emscripten_mainloop_stub.h"
#endif

int main(int argc, char** argv)
{
  if (!qt::platform::viewer_startup(argc, argv, "pvs"))
    return 1;

  qt::platform::Viewer_platform& plat = qt::platform::viewer_platform();
  GLFWwindow* const          window = plat.window;

  Renderer    renderer;
  std::string render_error;
  if (!renderer.init(plat.device, plat.surface_config.format, render_error))
  {
    std::fprintf(stderr, "Renderer init failed: %s\n", render_error.c_str());
    qt::platform::viewer_shutdown();
    return 1;
  }

  float     rotation_deg = 0.0f;
  glm::vec4 clear_color(0.12f, 0.14f, 0.18f, 1.0f);
  bool      show_demo   = false;

#ifdef __EMSCRIPTEN__
  EMSCRIPTEN_MAINLOOP_BEGIN
#else
  while (!glfwWindowShouldClose(window))
#endif
  {
    qt::platform::Viewer_swapchain swapchain;
    const qt::platform::Viewer_frame_status frame_status = qt::platform::viewer_frame_begin(swapchain);
    if (frame_status == qt::platform::Viewer_frame_status::Quit)
      break;

    if (frame_status == qt::platform::Viewer_frame_status::Retry)
      continue;

    if (ImGui::BeginMainMenuBar())
    {
      if (ImGui::BeginMenu("View"))
      {
        ImGui::MenuItem("ImGui Demo", nullptr, &show_demo);
        ImGui::EndMenu();
      }
      ImGui::EndMainMenuBar();
    }

    ImGui::Begin("pvs");
    ImGui::Text("BSP / PVS worlds: CMake + ImGui + WebGPU + GLM");
    ImGui::Text("Average %.3f ms/frame (%.1f FPS)", 1000.0f / ImGui::GetIO().Framerate, ImGui::GetIO().Framerate);
    ImGui::SliderFloat("Rotation", &rotation_deg, -180.0f, 180.0f);
    ImGui::ColorEdit3("Clear", &clear_color.x);
    renderer.set_clear_color(clear_color);
    ImGui::End();

    if (show_demo)
      ImGui::ShowDemoWindow(&show_demo);

    ImGui::Render();

    const int               width  = swapchain.width;
    const int               height = swapchain.height;
    const glm::vec4         cc     = renderer.get_clear_color();
    WGPURenderPassColorAttachment color_attachments = {};
    color_attachments.depthSlice                    = WGPU_DEPTH_SLICE_UNDEFINED;
    color_attachments.loadOp                        = WGPULoadOp_Clear;
    color_attachments.storeOp                       = WGPUStoreOp_Store;
    color_attachments.clearValue                    = {cc.r * cc.a, cc.g * cc.a, cc.b * cc.a, cc.a};
    color_attachments.view                          = swapchain.texture_view;

    WGPURenderPassDescriptor render_pass_desc = {};
    render_pass_desc.colorAttachmentCount     = 1;
    render_pass_desc.colorAttachments         = &color_attachments;

    WGPUCommandEncoderDescriptor enc_desc = {};
    WGPUCommandEncoder           encoder  = wgpuDeviceCreateCommandEncoder(plat.device, &enc_desc);
    WGPURenderPassEncoder        pass     = wgpuCommandEncoderBeginRenderPass(encoder, &render_pass_desc);

    const float aspect = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
    glm::mat4   model  = glm::rotate(glm::mat4(1.0f), glm::radians(rotation_deg), glm::vec3(0.0f, 0.0f, 1.0f));
    glm::mat4   view   = glm::mat4(1.0f);
    glm::mat4   proj   = glm::ortho(-aspect, aspect, -1.0f, 1.0f, -1.0f, 1.0f);
    renderer.draw(pass, proj * view * model);

    ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(), pass);
    wgpuRenderPassEncoderEnd(pass);

    WGPUCommandBufferDescriptor cmd_buffer_desc = {};
    WGPUCommandBuffer           cmd_buffer      = wgpuCommandEncoderFinish(encoder, &cmd_buffer_desc);

    wgpuRenderPassEncoderRelease(pass);
    wgpuCommandEncoderRelease(encoder);

    qt::platform::viewer_submit_frame(cmd_buffer);
    qt::platform::viewer_present_frame();
    qt::platform::viewer_release_swapchain(swapchain);
  }
#ifdef __EMSCRIPTEN__
  EMSCRIPTEN_MAINLOOP_END;
#endif

  renderer.shutdown();
  qt::platform::viewer_shutdown();
  return 0;
}