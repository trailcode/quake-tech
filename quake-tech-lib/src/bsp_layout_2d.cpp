#include <ui/bsp_layout_2d.h> // lesson 04

#include <algorithm>

namespace qt
{

namespace
{
// Place the subtree at `child` on `row`; returns the x of its root. Recursion depth equals tree depth.
float place_(const Bsp_tree& tree, int32_t child, int32_t parent, bool is_back, uint32_t row, Bsp_layout& out);
} // namespace

Bsp_layout compute_bsp_layout(const Bsp_tree& tree)
{
  Bsp_layout out;
  out.node_pos.assign(tree.nodes.size(), glm::vec2(0.0f));
  place_(tree, tree.root, -1, false, 0, out);
  out.width_slots = static_cast<float>(out.terminators.size());
  return out;
}

namespace
{
float place_(const Bsp_tree& tree, int32_t child, int32_t parent, bool is_back, uint32_t row, Bsp_layout& out)
{
  if (child < 0)
  {
    Bsp_layout_terminator t;
    t.pos     = glm::vec2(static_cast<float>(out.terminators.size()), static_cast<float>(row));
    t.parent  = parent;
    t.is_back = is_back;
    t.solid   = (child == c_child_solid);
    out.terminators.push_back(t);
    out.rows = std::max(out.rows, row + 1);
    return t.pos.x;
  }

  const Bsp_node& node = tree.nodes[static_cast<size_t>(child)];
  const float     xf   = place_(tree, node.front, child, false, row + 1, out);
  const float     xb   = place_(tree, node.back, child, true, row + 1, out);
  out.node_pos[static_cast<size_t>(child)] = glm::vec2(0.5f * (xf + xb), static_cast<float>(row));
  out.rows                                 = std::max(out.rows, row + 1);
  return out.node_pos[static_cast<size_t>(child)].x;
}
} // namespace

} // namespace qt
