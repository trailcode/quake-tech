#pragma once

// Leaf-tree skeleton as a node tree for the BSP tree window (lesson 07+).

#include <bsp/compile_node.h>
#include <bsp/leaf_tree.h>

namespace qt
{

namespace view
{

Bsp_tree leaf_skeleton_from_leaf_tree(const Bsp_leaf_tree& leaf);

} // namespace view

} // namespace qt
