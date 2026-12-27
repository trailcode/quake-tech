// Shared viewer input and ImGui panels. Templates stay in viewer_ui.inl.

#include <ui/viewer_ui.h> // lesson 02

#include <GLFW/glfw3.h>

namespace qt
{

namespace ui
{

bool viewer_key_down(GLFWwindow* window, int key) { return glfwGetKey(window, key) == GLFW_PRESS; }

void viewer_release_fpv_on_esc(GLFWwindow* window, bool& mouse_captured, bool& esc_was_down)
{
  // FPV: double-click the view to capture the mouse, Esc releases it. Free mouse uses Google Earth-style orbit.
  const bool esc_down = glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS;
  if (esc_down && !esc_was_down && mouse_captured)
  {
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    mouse_captured = false;
  }
  esc_was_down = esc_down;
}

void viewer_draw_main_menu(const Viewer_menu& menu)
{
  if (!ImGui::BeginMainMenuBar())
    return;

  if (menu.save_world || menu.load_world)
  {
    if (ImGui::BeginMenu("File"))
    {
      if (menu.save_world && ImGui::MenuItem("Save world"))
        menu.save_world();

      if (menu.load_world && ImGui::MenuItem("Load world"))
        menu.load_world();
      ImGui::EndMenu();
    }
  }

  if (ImGui::BeginMenu("View"))
  {
    if (menu.tree_open)
      ImGui::MenuItem("BSP tree", nullptr, menu.tree_open);

    if (menu.tree_options_open)
      ImGui::MenuItem("BSP tree options", nullptr, menu.tree_options_open);

    if (menu.aux_open)
      ImGui::MenuItem("Aux view", nullptr, menu.aux_open);

    if (menu.colors_open)
      ImGui::MenuItem("Annotation colors", nullptr, menu.colors_open);

    if (menu.camera_open)
      ImGui::MenuItem("Camera", nullptr, menu.camera_open);

    if (menu.render_open)
      ImGui::MenuItem("Render", nullptr, menu.render_open);

    if (menu.split_plane_open)
      ImGui::MenuItem("Split plane", nullptr, menu.split_plane_open);

    if (menu.node_bsp_open)
      ImGui::MenuItem("Node BSP", nullptr, menu.node_bsp_open);

    if (menu.leaf_bsp_open)
      ImGui::MenuItem("Leaf BSP", nullptr, menu.leaf_bsp_open);

    if (menu.csg_open)
      ImGui::MenuItem("CSG", nullptr, menu.csg_open);

    if (menu.portals_pvs_open)
      ImGui::MenuItem("Portals & PVS", nullptr, menu.portals_pvs_open);

    if (menu.show_demo)
      ImGui::MenuItem("ImGui Demo", nullptr, menu.show_demo);
    ImGui::EndMenu();
  }
  ImGui::EndMainMenuBar();
}

void viewer_begin_world_window(const ImGuiIO& io, float height)
{
  ImGui::SetNextWindowPos(ImVec2(406.0f, 34.0f), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2(460.0f, height), ImGuiCond_FirstUseEver);
  ImGui::Begin("World");
  ImGui::Text("BSP / PVS worlds: CMake + ImGui + WebGPU + GLM");
  ImGui::Text("Average %.3f ms/frame (%.1f FPS)", 1000.0f / io.Framerate, io.Framerate);
}

} // namespace ui

} // namespace qt
