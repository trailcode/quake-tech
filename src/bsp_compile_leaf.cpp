#include "bsp_compile_leaf.h"

#include <bsp/compile_node.h> // score_splitter: the same score as lesson 04
#include <geom/plane.h>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <unordered_map>
#include <utility>

namespace
{
// Same guard as the node compiler: a BSP over n polygons cannot be deeper than n nodes, so this only trips on a bug.
constexpr uint32_t c_max_depth = 4096;

// Polygons on the splitter plane with a normal within this dot product of the plane normal face the same way.
constexpr float c_same_facing_dot = 0.0f;

// Slack for the convexity check: a leaf vertex may sit this far behind a leaf plane (float rounding in the cuts).
constexpr float c_validate_epsilon = 1e-3f;

struct Build_context
{
  const Bsp_leaf_options& options;
  qt::Bsp_leaf_tree&          tree;
};

bool     has_unused_(const std::vector<qt::Convex_polygon>& polygons);
uint32_t build_node_(Build_context& ctx, std::vector<qt::Convex_polygon> polygons, uint32_t depth);
uint32_t make_leaf_(Build_context& ctx, std::vector<qt::Convex_polygon> polygons);
bool     child_ok_(const qt::Bsp_leaf_tree& tree, const qt::Bsp_child& child);
} // namespace

size_t choose_leaf_splitter(const std::vector<qt::Convex_polygon>& polygons, float balance_weight)
{
  std::vector<qt::Plane> planes;
  planes.reserve(polygons.size());
  for (const qt::Convex_polygon& polygon : polygons)
    planes.push_back(qt::plane_from_polygon(polygon));

  // Greedy, one level of lookahead, as in lesson 04, but a used polygon is not a candidate.
  // Unused polygons on one plane (same facing) score identically and the first wins ties, so score only
  // the first of each distinct plane. Axis-aligned CSG worlds have far more faces than planes.
  std::vector<uint8_t>                             duplicate(polygons.size(), 0);
  std::unordered_map<int64_t, std::vector<size_t>> reps;
  for (size_t i = 0; i < polygons.size(); ++i)
  {
    if (polygons[i].used_as_splitter)
      continue;

    const qt::Plane&  pl  = planes[i];
    const int64_t key = (static_cast<int64_t>(std::lround(pl.normal.x * 64.0f)) * 131 +
                         static_cast<int64_t>(std::lround(pl.normal.y * 64.0f))) * 131 +
                        static_cast<int64_t>(std::lround(pl.normal.z * 64.0f));
    std::vector<size_t>& bucket = reps[key];
    for (size_t r : bucket)
    {
      if (glm::dot(planes[r].normal, pl.normal) > 1.0f - 1.0e-6f && std::abs(planes[r].distance - pl.distance) < 1.0e-5f)
        duplicate[i] = 1;
    }
    if (duplicate[i] == 0)
      bucket.push_back(i);
  }

  size_t best       = polygons.size();
  float  best_score = std::numeric_limits<float>::max();
  for (size_t i = 0; i < polygons.size(); ++i)
  {
    if (!(!polygons[i].used_as_splitter && duplicate[i] == 0))
      continue;

    size_t splits = 0, front = 0, back = 0;
    for (size_t j = 0; j < polygons.size(); ++j)
    {
      switch (qt::classify_polygon(planes[i], polygons[j]))
      {
      case qt::Polygon_class::Front:
        ++front;
        break;

      case qt::Polygon_class::Back:
        ++back;
        break;

      case qt::Polygon_class::Spanning:
        ++splits;
        ++front;
        ++back;
        break;

      case qt::Polygon_class::On:
        // Same facing stays in front; opposite facing goes behind (the same rule the compiler applies).
        if (glm::dot(planes[j].normal, planes[i].normal) <= c_same_facing_dot)
          ++back;
        break;
      }
    }
    const float score = qt::score_splitter(splits, front, back, balance_weight);
    if (score < best_score)
    {
      best_score = score;
      best       = i;
    }
  }
  return best;
}

qt::Bsp_leaf_tree compile_bsp_leaf(const std::vector<qt::Convex_polygon>& polygons, const Bsp_leaf_options& options)
{
  qt::Bsp_leaf_tree tree;
  tree.stats.polygons_in = polygons.size();

  // The used flag is compiler state: start every polygon unused, whatever the caller passed in.
  std::vector<qt::Convex_polygon> work = polygons;
  for (qt::Convex_polygon& polygon : work)
    polygon.used_as_splitter = false;

  Build_context ctx{options, tree};
  if (work.empty())
    tree.root = qt::bsp_child_leaf(make_leaf_(ctx, {}));
  else
    tree.root = qt::bsp_child_node(build_node_(ctx, std::move(work), 1));

  tree.stats.node_count   = tree.nodes.size();
  tree.stats.leaf_count   = tree.leaves.size();
  tree.stats.polygons_out = tree.polygons.size();
  return tree;
}

bool validate_bsp_leaf(const qt::Bsp_leaf_tree& tree, std::string& error)
{
  const size_t node_count = tree.nodes.size();
  const size_t leaf_count = tree.leaves.size();

  if (!child_ok_(tree, tree.root))
  {
    error = "root index out of range";
    return false;
  }

  for (size_t i = 0; i < node_count; ++i)
  {
    if (tree.nodes[i].plane >= tree.planes.size())
    {
      error = "node " + std::to_string(i) + " has a plane index out of range";
      return false;
    }
  }

  // Walk from the root. Every node and leaf must be reached exactly once. Leaves may only hang off a node's front.
  std::vector<int>       node_visits(node_count, 0);
  std::vector<int>       leaf_visits(leaf_count, 0);
  std::vector<qt::Bsp_child> stack{tree.root};
  while (!stack.empty())
  {
    const qt::Bsp_child child = stack.back();
    stack.pop_back();
    switch (child.kind)
    {
    case qt::Bsp_child_kind::solid:
      break;
    case qt::Bsp_child_kind::leaf:
    {
      if (++leaf_visits[child.index] > 1)
      {
        error = "leaf " + std::to_string(child.index) + " is reachable more than once";
        return false;
      }
      break;
    }

    case qt::Bsp_child_kind::node:
    {
      if (++node_visits[child.index] > 1)
      {
        error = "node " + std::to_string(child.index) + " is reachable more than once";
        return false;
      }
      const qt::Bsp_leaf_node& node = tree.nodes[child.index];
      if (!child_ok_(tree, node.front) || !child_ok_(tree, node.back))
      {
        error = "node " + std::to_string(child.index) + " has a child index out of range";
        return false;
      }
      if (node.back.kind == qt::Bsp_child_kind::leaf)
      {
        error = "node " + std::to_string(child.index) + " has a leaf behind it (leaves hang off fronts only)";
        return false;
      }
      stack.push_back(node.front);
      stack.push_back(node.back);
      break;
    }
    }
  }
  for (size_t i = 0; i < node_count; ++i)
  {
    if (node_visits[i] == 0)
    {
      error = "node " + std::to_string(i) + " is not reachable from the root";
      return false;
    }
  }
  for (size_t i = 0; i < leaf_count; ++i)
  {
    if (leaf_visits[i] == 0)
    {
      error = "leaf " + std::to_string(i) + " is not reachable from the root";
      return false;
    }
  }

  // Polygon ranges: each polygon belongs to exactly one leaf, every leaf polygon is used, and every leaf is convex.
  std::vector<int> owners(tree.polygons.size(), 0);
  for (size_t i = 0; i < leaf_count; ++i)
  {
    const qt::Bsp_leaf& leaf = tree.leaves[i];
    if (static_cast<size_t>(leaf.first_polygon) + leaf.polygon_count > tree.polygons.size())
    {
      error = "leaf " + std::to_string(i) + " polygon range is out of bounds";
      return false;
    }

    if (leaf.polygon_count == 0 && !tree.polygons.empty())
    {
      error = "leaf " + std::to_string(i) + " has no polygons";
      return false;
    }

    for (uint32_t k = 0; k < leaf.polygon_count; ++k)
    {
      const size_t pi = leaf.first_polygon + k;
      ++owners[pi];
      if (!tree.polygons[pi].used_as_splitter)
      {
        error = "polygon " + std::to_string(pi) + " in leaf " + std::to_string(i) + " is not marked used";
        return false;
      }
    }
  }
  for (size_t i = 0; i < owners.size(); ++i)
  {
    if (owners[i] != 1)
    {
      error = "polygon " + std::to_string(i) + " is owned by " + std::to_string(owners[i]) + " leaves";
      return false;
    }
  }

  // Convexity: a leaf lies in front of each of its polygons, so every leaf vertex is in front of or on each one.
  for (size_t i = 0; i < leaf_count; ++i)
  {
    const qt::Bsp_leaf& leaf = tree.leaves[i];
    for (uint32_t a = 0; a < leaf.polygon_count; ++a)
    {
      const qt::Plane face = qt::plane_from_polygon(tree.polygons[leaf.first_polygon + a]);
      for (uint32_t b = 0; b < leaf.polygon_count; ++b)
      {
        for (const glm::vec3& v : tree.polygons[leaf.first_polygon + b].vertices)
        {
          if (face.signed_distance(v) < -c_validate_epsilon)
          {
            error = "leaf " + std::to_string(i) + " is not convex (polygon " + std::to_string(leaf.first_polygon + b) +
                    " lies behind polygon " + std::to_string(leaf.first_polygon + a) + ")";
            return false;
          }
        }
      }
    }
  }

  if (tree.stats.node_count != node_count || tree.stats.leaf_count != leaf_count ||
      tree.stats.polygons_out != tree.polygons.size())
  {
    error = "stats disagree with the arrays";
    return false;
  }

  return true;
}

namespace
{
bool has_unused_(const std::vector<qt::Convex_polygon>& polygons)
{
  for (const qt::Convex_polygon& polygon : polygons)
  {
    if (!polygon.used_as_splitter)
      return true;
  }
  return false;
}

// Splits `polygons` (at least one unused) with the best unused splitter and returns the node index.
uint32_t build_node_(Build_context& ctx, std::vector<qt::Convex_polygon> polygons, uint32_t depth)
{
  assert(has_unused_(polygons) && "a region with nothing unused is a leaf or solid, not a node");
  assert(depth <= c_max_depth && "runaway BSP recursion: a splitter is not removing polygons");

  qt::Bsp_leaf_tree& tree = ctx.tree;

  const size_t pick = choose_leaf_splitter(polygons, ctx.options.balance_weight);
  assert(pick < polygons.size());
  const qt::Plane plane = qt::plane_from_polygon(polygons[pick]);
  // Mark before partitioning, so the copies that land in the front list carry the flag. The splitter is used, and so
  // is every polygon on its plane facing the same way: those lie in this node's front list as faces, and a node of
  // their own would only repeat this plane.
  for (qt::Convex_polygon& polygon : polygons)
  {
    if (qt::classify_polygon(plane, polygon) == qt::Polygon_class::On && glm::dot(polygon.normal(), plane.normal) > c_same_facing_dot)
      polygon.used_as_splitter = true;
  }
  assert(polygons[pick].used_as_splitter);
  qt::Polygon_partition parts = qt::partition_polygons(plane, polygons);
  tree.stats.split_count += parts.split_count;
  tree.stats.max_depth = std::max(tree.stats.max_depth, depth);

  // Reserve the slot first so the node precedes its children in the array (pre-order).
  const uint32_t index = static_cast<uint32_t>(tree.nodes.size());
  tree.nodes.emplace_back();
  tree.planes.push_back(plane);

  qt::Bsp_leaf_node node;
  node.plane = static_cast<uint32_t>(tree.planes.size() - 1);

  // Coplanar polygons: same facing as the splitter goes in front, opposite facing goes behind.
  for (qt::Convex_polygon& polygon : parts.on)
  {
    if (glm::dot(polygon.normal(), plane.normal) > c_same_facing_dot)
      parts.front.push_back(std::move(polygon));
    else
      parts.back.push_back(std::move(polygon));
  }

  // Nothing unused in front: the front is a leaf. Nothing unused behind: the back is solid. Otherwise recurse.
  if (has_unused_(parts.front))
    node.front = qt::bsp_child_node(build_node_(ctx, std::move(parts.front), depth + 1));
  else
    node.front = qt::bsp_child_leaf(make_leaf_(ctx, std::move(parts.front)));

  if (has_unused_(parts.back))
    node.back = qt::bsp_child_node(build_node_(ctx, std::move(parts.back), depth + 1));
  else
  {
    node.back = qt::bsp_child_solid();
    ++tree.stats.solid_terminators;
  }

  tree.nodes[index] = node;
  return index;
}

// Stores a leaf whose polygons are all used, grouped in tree.polygons, and returns the leaf index.
uint32_t make_leaf_(Build_context& ctx, std::vector<qt::Convex_polygon> polygons)
{
  qt::Bsp_leaf_tree& tree = ctx.tree;

  qt::Bsp_leaf leaf;
  leaf.first_polygon = static_cast<uint32_t>(tree.polygons.size());
  leaf.polygon_count = static_cast<uint32_t>(polygons.size());
  for (qt::Convex_polygon& polygon : polygons)
  {
    assert(polygon.used_as_splitter && "a leaf holds only used polygons: an unused one still needs a split");
    tree.polygons.push_back(std::move(polygon));
  }
  qt::bsp_leaf_set_bounds(leaf, tree.polygons);
  tree.leaves.push_back(leaf);
  return static_cast<uint32_t>(tree.leaves.size() - 1);
}

bool child_ok_(const qt::Bsp_leaf_tree& tree, const qt::Bsp_child& child)
{
  switch (child.kind)
  {
  case qt::Bsp_child_kind::solid:
    return true;
  case qt::Bsp_child_kind::node:
    return child.index < tree.nodes.size();
  case qt::Bsp_child_kind::leaf:
    return child.index < tree.leaves.size();
  }
  return false;
}
} // namespace
