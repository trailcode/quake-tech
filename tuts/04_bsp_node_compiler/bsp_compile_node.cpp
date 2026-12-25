#include "bsp_compile_node.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <unordered_map>
#include <utility>

namespace
{
// A BSP over n polygons cannot be deeper than n nodes (each node consumes at least one polygon), so this
// only trips on a bug. Tutorials stay far below it; the cap exists to fail loudly instead of overflowing a
// small WASM stack.
constexpr uint32_t c_max_depth = 4096;

// Polygons on the splitter plane with a normal within this dot product of the plane normal face the same way.
constexpr float c_same_facing_dot = 0.0f;

struct Build_context
{
  const Bsp_options& options;
  Bsp_tree&          tree;
};

size_t  choose_splitter_(const std::vector<qt::Convex_polygon>& polygons, float balance_weight);
int32_t build_node_(Build_context& ctx, std::vector<qt::Convex_polygon> polygons, uint32_t depth);
} // namespace

float score_splitter(size_t splits, size_t front, size_t back, float balance_weight)
{
  const size_t imbalance = (front > back) ? (front - back) : (back - front);
  return static_cast<float>(splits) + balance_weight * static_cast<float>(imbalance);
}

Bsp_tree compile_bsp_node(const std::vector<qt::Convex_polygon>& polygons, const Bsp_options& options)
{
  Bsp_tree tree;
  tree.stats.polygons_in = polygons.size();
  if (polygons.empty())
    return tree;

  Build_context ctx{options, tree};
  tree.root = build_node_(ctx, polygons, 1);

  tree.stats.node_count   = tree.nodes.size();
  tree.stats.polygons_out = tree.polygons.size();
  return tree;
}

bool validate_bsp(const Bsp_tree& tree, std::string& error)
{
  const int32_t node_count = static_cast<int32_t>(tree.nodes.size());
  auto          child_ok   = [&](int32_t c) { return c == c_child_solid || c == c_child_empty || (c >= 0 && c < node_count); };

  if (!child_ok(tree.root))
  {
    error = "root index out of range";
    return false;
  }

  // Walk from the root; every node must be reached exactly once (a tree, not a DAG, with no orphans).
  std::vector<int> visits(tree.nodes.size(), 0);
  std::vector<int32_t> stack;
  if (tree.root >= 0)
    stack.push_back(tree.root);
  while (!stack.empty())
  {
    const int32_t index = stack.back();
    stack.pop_back();
    if (++visits[static_cast<size_t>(index)] > 1)
    {
      error = "node " + std::to_string(index) + " is reachable more than once";
      return false;
    }

    const Bsp_node& node = tree.nodes[static_cast<size_t>(index)];
    if (!child_ok(node.front) || !child_ok(node.back))
    {
      error = "node " + std::to_string(index) + " has a child index out of range";
      return false;
    }

    if (node.front >= 0)
      stack.push_back(node.front);

    if (node.back >= 0)
      stack.push_back(node.back);
  }
  for (size_t i = 0; i < visits.size(); ++i)
  {
    if (visits[i] == 0)
    {
      error = "node " + std::to_string(i) + " is not reachable from the root";
      return false;
    }
  }

  // Polygon ranges: each polygon belongs to exactly one node, lies on that node's plane, and faces its way.
  std::vector<int> owners(tree.polygons.size(), 0);
  for (size_t i = 0; i < tree.nodes.size(); ++i)
  {
    const Bsp_node& node = tree.nodes[i];
    if (node.plane < 0 || static_cast<size_t>(node.plane) >= tree.planes.size())
    {
      error = "node " + std::to_string(i) + " has a plane index out of range";
      return false;
    }

    if (node.polygon_count == 0)
    {
      error = "node " + std::to_string(i) + " has no polygons";
      return false;
    }

    if (static_cast<size_t>(node.first_polygon) + node.polygon_count > tree.polygons.size())
    {
      error = "node " + std::to_string(i) + " polygon range is out of bounds";
      return false;
    }

    const qt::Plane& plane = tree.planes[static_cast<size_t>(node.plane)];
    for (uint32_t k = 0; k < node.polygon_count; ++k)
    {
      const size_t            pi      = node.first_polygon + k;
      const qt::Convex_polygon&   polygon = tree.polygons[pi];
      ++owners[pi];
      for (const glm::vec3& v : polygon.vertices)
      {
        if (std::fabs(plane.signed_distance(v)) > 1e-3f)
        {
          error = "polygon " + std::to_string(pi) + " does not lie on its node plane";
          return false;
        }
      }
      if (glm::dot(polygon.normal(), plane.normal) <= c_same_facing_dot)
      {
        error = "polygon " + std::to_string(pi) + " faces away from its node plane";
        return false;
      }
    }
  }
  for (size_t i = 0; i < owners.size(); ++i)
  {
    if (owners[i] != 1)
    {
      error = "polygon " + std::to_string(i) + " is owned by " + std::to_string(owners[i]) + " nodes";
      return false;
    }
  }

  if (tree.stats.node_count != tree.nodes.size() || tree.stats.polygons_out != tree.polygons.size())
  {
    error = "stats disagree with the arrays";
    return false;
  }

  return true;
}

namespace
{
// Greedy, one level of lookahead: try every polygon's plane, keep the lowest score. Only classifies; nothing is cut.
size_t choose_splitter_(const std::vector<qt::Convex_polygon>& polygons, float balance_weight)
{
  std::vector<qt::Plane> planes;
  planes.reserve(polygons.size());
  for (const qt::Convex_polygon& polygon : polygons)
    planes.push_back(qt::plane_from_polygon(polygon));

  // Polygons on one plane (same facing) score identically, and the first one wins ties, so only the
  // first polygon of each distinct plane needs scoring. Axis-aligned CSG worlds have thousands of faces
  // on a few hundred planes, which turns the quadratic scan into a near-linear one.
  std::vector<uint8_t>                             duplicate(polygons.size(), 0);
  std::unordered_map<int64_t, std::vector<size_t>> reps;
  for (size_t i = 0; i < polygons.size(); ++i)
  {
    const qt::Plane& pl = planes[i];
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

  size_t best       = 0;
  float  best_score = std::numeric_limits<float>::max();
  for (size_t i = 0; i < polygons.size(); ++i)
  {
    if (duplicate[i] != 0)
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
        // Same facing stays in the node; opposite facing goes behind it.
        if (glm::dot(planes[j].normal, planes[i].normal) <= c_same_facing_dot)
          ++back;
        break;
      }
    }
    const float score = score_splitter(splits, front, back, balance_weight);
    if (score < best_score)
    {
      best_score = score;
      best       = i;
    }
  }
  return best;
}

int32_t build_node_(Build_context& ctx, std::vector<qt::Convex_polygon> polygons, uint32_t depth)
{
  assert(!polygons.empty());
  assert(depth <= c_max_depth && "runaway BSP recursion: a splitter is not removing polygons");

  Bsp_tree& tree = ctx.tree;

  const size_t pick  = choose_splitter_(polygons, ctx.options.balance_weight);
  const qt::Plane  plane = qt::plane_from_polygon(polygons[pick]);
  qt::Polygon_partition parts = qt::partition_polygons(plane, polygons);
  tree.stats.split_count += parts.split_count;

  // Reserve the slot first so the node precedes its children in the array (pre-order).
  const int32_t index = static_cast<int32_t>(tree.nodes.size());
  tree.nodes.emplace_back();
  tree.planes.push_back(plane);

  Bsp_node node;
  node.plane         = static_cast<int32_t>(tree.planes.size() - 1);
  node.depth         = depth;
  node.first_polygon = static_cast<uint32_t>(tree.polygons.size());
  for (qt::Convex_polygon& polygon : parts.on)
  {
    if (glm::dot(polygon.normal(), plane.normal) > c_same_facing_dot)
      tree.polygons.push_back(std::move(polygon));
    else
      parts.back.push_back(std::move(polygon));
  }
  node.polygon_count = static_cast<uint32_t>(tree.polygons.size()) - node.first_polygon;
  assert(node.polygon_count > 0 && "the splitter must be on its own plane");

  tree.stats.max_depth = std::max(tree.stats.max_depth, depth);

  // Nothing left in front: open space. Nothing left behind: solid. Otherwise recurse.
  if (parts.front.empty())
  {
    node.front = c_child_empty;
    ++tree.stats.empty_terminators;
  }
  else
    node.front = build_node_(ctx, std::move(parts.front), depth + 1);

  if (parts.back.empty())
  {
    node.back = c_child_solid;
    ++tree.stats.solid_terminators;
  }
  else
    node.back = build_node_(ctx, std::move(parts.back), depth + 1);

  tree.nodes[static_cast<size_t>(index)] = node;
  return index;
}
} // namespace
