#include <view/leaf_skeleton.h>

#include <cstdint>
#include <vector>

namespace qt
{

namespace view
{

Bsp_tree leaf_skeleton_from_leaf_tree(const Bsp_leaf_tree& leaf)
{
  auto as_link = [](Bsp_child child) -> int32_t
  {
    if (child.kind == Bsp_child_kind::node)
      return static_cast<int32_t>(child.index);

    if (child.kind == Bsp_child_kind::solid)
      return c_child_solid;

    return c_child_empty;
  };

  Bsp_tree out;
  out.planes = leaf.planes;
  out.nodes.resize(leaf.nodes.size());
  out.stats.node_count        = leaf.nodes.size();
  out.stats.max_depth         = leaf.stats.max_depth;
  out.stats.solid_terminators = leaf.stats.solid_terminators;
  out.stats.empty_terminators = leaf.leaves.size();
  out.root                    = as_link(leaf.root);

  for (size_t i = 0; i < leaf.nodes.size(); ++i)
  {
    out.nodes[i].plane = static_cast<int32_t>(leaf.nodes[i].plane);
    out.nodes[i].front = as_link(leaf.nodes[i].front);
    out.nodes[i].back  = as_link(leaf.nodes[i].back);
    out.nodes[i].depth = 1;
  }

  if (out.root >= 0)
  {
    std::vector<int32_t> stack;
    stack.push_back(out.root);
    out.nodes[static_cast<size_t>(out.root)].depth = 1;
    while (!stack.empty())
    {
      const int32_t   n    = stack.back();
      stack.pop_back();
      const Bsp_node& node = out.nodes[static_cast<size_t>(n)];
      if (node.front >= 0)
      {
        out.nodes[static_cast<size_t>(node.front)].depth = node.depth + 1;
        stack.push_back(node.front);
      }

      if (node.back >= 0)
      {
        out.nodes[static_cast<size_t>(node.back)].depth = node.depth + 1;
        stack.push_back(node.back);
      }
    }
  }
  return out;
}

} // namespace view

} // namespace qt
