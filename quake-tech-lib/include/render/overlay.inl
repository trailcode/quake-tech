// Template implementations for render/overlay.h (included only from that header).

#include <algorithm>

// Lesson 04 keeps a local Bsp_tree type; later lessons use qt::Bsp_tree. Same node layout either way.
template <typename Tree, typename PathStep>
qt::Mesh solid_cell_overlay_mesh(const Tree& tree, const std::vector<PathStep>& path, const qt::Aabb& box,
                                 const glm::vec3& color, float lift_m)
{
  if (path.empty())
    return qt::Mesh{};

  // Region = front of each keep-plane. Back steps flip the node plane; the AABB adds six inward faces.
  std::vector<qt::Plane> keep;
  keep.reserve(path.size() + 6);
  for (const PathStep& step : path)
  {
    const auto&       node  = tree.nodes[static_cast<size_t>(step.node)];
    const qt::Plane& plane = tree.planes[static_cast<size_t>(node.plane)];
    keep.push_back(step.went_back ? qt::flip_plane(plane) : plane);
  }
  for (int axis = 0; axis < 3; ++axis)
  {
    glm::vec3 e(0.0f);
    e[axis] = 1.0f;
    keep.push_back(qt::Plane{e, box.lo[axis]});
    keep.push_back(qt::Plane{-e, -box.hi[axis]});
  }

  qt::Mesh out;
  for (size_t i = 0; i < keep.size(); ++i)
  {
    qt::Convex_poly face = overlay_detail::plane_quad_(keep[i], box);
    face.color           = color;
    bool ok              = true;
    for (size_t j = 0; j < keep.size() && ok; ++j)
    {
      if (j == i)
        continue;

      ok = overlay_detail::clip_to_front_(keep[j], face);
    }
    if (!ok || face.vertices.size() < 3 || face.area() < 1e-6f)
      continue;

    // Clip can flip winding; the face must agree with the keep-plane normal.
    if (glm::dot(face.normal(), keep[i].normal) < 0.0f)
      std::reverse(face.vertices.begin(), face.vertices.end());
    overlay_detail::append_mesh_(out, face_overlay_mesh(face, lift_m, color));
  }
  return out;
}