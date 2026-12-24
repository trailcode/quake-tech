#include "bsp_query.h"

#include <geom/plane.h> // lesson 03

#include <cmath>

namespace
{
bool segment_blocked_(const Bsp_tree& tree, int32_t child, const glm::vec3& a, const glm::vec3& b);
void collect_back_to_front_(const Bsp_tree& tree, int32_t child, const glm::vec3& eye, std::vector<uint32_t>& order);
void collect_leaves_back_to_front_(const Bsp_leaf_tree& tree, const Bsp_child& child, const glm::vec3& eye,
                                   std::vector<uint32_t>& order);
Bsp_child find_leaf_child_(const Bsp_leaf_tree& tree, const glm::vec3& point);
bool leaf_segment_blocked_(const Bsp_leaf_tree& tree, const Bsp_child& child, const glm::vec3& a, const glm::vec3& b);
} // namespace

bool classify_point_solid(const Bsp_tree& tree, const glm::vec3& point)
{
  int32_t child = tree.root;
  while (child >= 0)
  {
    const Bsp_node& node  = tree.nodes[static_cast<size_t>(child)];
    const Plane&    plane = tree.planes[static_cast<size_t>(node.plane)];
    // On the plane counts as front, so a point on a wall is in the empty side and never "inside" it.
    child = (classify_point(plane, point) == Side::Back) ? node.back : node.front;
  }
  return child == c_child_solid;
}

bool line_of_sight_clear(const Bsp_tree& tree, const glm::vec3& a, const glm::vec3& b)
{
  return !segment_blocked_(tree, tree.root, a, b);
}

int32_t bsp_find_leaf(const Bsp_leaf_tree& tree, const glm::vec3& point)
{
  const Bsp_child child = find_leaf_child_(tree, point);
  return (child.kind == Bsp_child_kind::leaf) ? static_cast<int32_t>(child.index) : -1;
}

bool classify_point_solid(const Bsp_leaf_tree& tree, const glm::vec3& point)
{
  return find_leaf_child_(tree, point).kind == Bsp_child_kind::solid;
}

bool line_of_sight_clear(const Bsp_leaf_tree& tree, const glm::vec3& a, const glm::vec3& b)
{
  return !leaf_segment_blocked_(tree, tree.root, a, b);
}

void bsp_back_to_front(const Bsp_tree& tree, const glm::vec3& eye, std::vector<uint32_t>& order)
{
  order.clear();
  collect_back_to_front_(tree, tree.root, eye, order);
}

void bsp_leaves_back_to_front(const Bsp_leaf_tree& tree, const glm::vec3& eye, std::vector<uint32_t>& order)
{
  order.clear();
  collect_leaves_back_to_front_(tree, tree.root, eye, order);
}

int32_t bsp_find_path(const Bsp_tree& tree, const glm::vec3& point, std::vector<Bsp_path_step>& path)
{
  path.clear();
  int32_t child = tree.root;
  while (child >= 0)
  {
    const Bsp_node& node  = tree.nodes[static_cast<size_t>(child)];
    const Plane&    plane = tree.planes[static_cast<size_t>(node.plane)];
    const bool      back  = (classify_point(plane, point) == Side::Back);
    path.push_back({child, back});
    child = back ? node.back : node.front;
  }
  return child;
}

namespace
{
bool path_to_terminator_walk_(const Bsp_tree& tree, int32_t node, int32_t parent, bool is_back,
                              std::vector<Bsp_path_step>& stack, std::vector<Bsp_path_step>& path)
{
  if (node == parent)
  {
    path = stack;
    path.push_back({parent, is_back});
    return true;
  }

  if (node < 0)
    return false;

  const Bsp_node& n = tree.nodes[static_cast<size_t>(node)];
  if (n.front >= 0)
  {
    stack.push_back({node, false});
    if (path_to_terminator_walk_(tree, n.front, parent, is_back, stack, path))
      return true;

    stack.pop_back();
  }

  if (n.back >= 0)
  {
    stack.push_back({node, true});
    if (path_to_terminator_walk_(tree, n.back, parent, is_back, stack, path))
      return true;

    stack.pop_back();
  }
  return false;
}
} // namespace

bool bsp_path_to_terminator(const Bsp_tree& tree, int32_t parent, bool is_back, std::vector<Bsp_path_step>& path)
{
  path.clear();
  if (parent < 0 || static_cast<size_t>(parent) >= tree.nodes.size())
    return false;

  const Bsp_node& pnode = tree.nodes[static_cast<size_t>(parent)];
  const int32_t   link  = is_back ? pnode.back : pnode.front;
  if (link >= 0)
    return false;

  if (tree.root == parent)
  {
    path.push_back({parent, is_back});
    return true;
  }

  if (tree.root < 0)
    return false;

  std::vector<Bsp_path_step> stack;
  return path_to_terminator_walk_(tree, tree.root, parent, is_back, stack, path);
}

std::vector<int32_t> bsp_polygon_owners(const Bsp_tree& tree)
{
  std::vector<int32_t> owners(tree.polygons.size(), -1);
  for (size_t n = 0; n < tree.nodes.size(); ++n)
  {
    const Bsp_node& node = tree.nodes[n];
    for (uint32_t k = 0; k < node.polygon_count; ++k)
      owners[node.first_polygon + k] = static_cast<int32_t>(n);
  }
  return owners;
}

std::vector<uint8_t> bsp_subtree_nodes(const Bsp_tree& tree, int32_t node)
{
  std::vector<uint8_t> flags(tree.nodes.size(), 0);
  std::vector<int32_t> stack;
  if (node >= 0)
    stack.push_back(node);
  while (!stack.empty())
  {
    const int32_t n = stack.back();
    stack.pop_back();
    flags[static_cast<size_t>(n)] = 1;
    const Bsp_node& nd            = tree.nodes[static_cast<size_t>(n)];
    if (nd.front >= 0)
      stack.push_back(nd.front);

    if (nd.back >= 0)
      stack.push_back(nd.back);
  }
  return flags;
}

void bsp_nodes_in_view(const Bsp_tree& tree, const glm::mat4& view_proj, const glm::vec3& eye, std::vector<uint8_t>& visible)
{
  visible.assign(tree.nodes.size(), 0);
  for (size_t n = 0; n < tree.nodes.size(); ++n)
  {
    const Bsp_node& node  = tree.nodes[n];
    const Plane&    plane = tree.planes[static_cast<size_t>(node.plane)];
    if (plane.signed_distance(eye) <= c_plane_epsilon)
      continue; // the eye is behind (or on) the plane: this node's polygons face away

    for (uint32_t k = 0; k < node.polygon_count && !visible[n]; ++k)
    {
      // Count, per frustum plane, the vertices outside it. A polygon is culled when all of them are outside one plane.
      uint32_t outside[6] = {0, 0, 0, 0, 0, 0};
      const Convex_polygon& poly = tree.polygons[node.first_polygon + k];
      for (const glm::vec3& v : poly.vertices)
      {
        const glm::vec4 c = view_proj * glm::vec4(v, 1.0f);
        outside[0] += (c.x < -c.w);
        outside[1] += (c.x > c.w);
        outside[2] += (c.y < -c.w);
        outside[3] += (c.y > c.w);
        outside[4] += (c.z < 0.0f); // WebGPU depth range 0..1: the near plane is z = 0
        outside[5] += (c.z > c.w);
      }
      bool culled = false;
      for (uint32_t count : outside)
        culled = culled || (count == poly.vertices.size());
      if (!culled)
        visible[n] = 1;
    }
  }
}

namespace
{
bool segment_blocked_(const Bsp_tree& tree, int32_t child, const glm::vec3& a, const glm::vec3& b)
{
  if (child == c_child_solid)
    return true;

  if (child == c_child_empty)
    return false;

  const Bsp_node& node  = tree.nodes[static_cast<size_t>(child)];
  const Plane&    plane = tree.planes[static_cast<size_t>(node.plane)];
  const float     da    = plane.signed_distance(a);
  const float     db    = plane.signed_distance(b);

  // Both ends on the front side (or touching the plane): the whole segment lives in front.
  if (da >= -c_plane_epsilon && db >= -c_plane_epsilon)
    return segment_blocked_(tree, node.front, a, b);

  if (da <= c_plane_epsilon && db <= c_plane_epsilon)
    return segment_blocked_(tree, node.back, a, b);

  // The segment really crosses the plane: cut it there.
  const float     t   = da / (da - db);
  const glm::vec3 mid = a + t * (b - a);

  for (uint32_t k = 0; k < node.polygon_count; ++k)
  {
    if (polygon_contains_point(tree.polygons[node.first_polygon + k], mid))
      return true;
  }

  if (da > 0.0f)
    return segment_blocked_(tree, node.front, a, mid) || segment_blocked_(tree, node.back, mid, b);

  return segment_blocked_(tree, node.back, a, mid) || segment_blocked_(tree, node.front, mid, b);
}

void collect_leaves_back_to_front_(const Bsp_leaf_tree& tree, const Bsp_child& child, const glm::vec3& eye,
                                   std::vector<uint32_t>& order)
{
  if (child.kind == Bsp_child_kind::solid)
    return;

  if (child.kind == Bsp_child_kind::leaf)
  {
    order.push_back(child.index);
    return;
  }

  const Bsp_leaf_node& node      = tree.nodes[child.index];
  const Plane&         plane     = tree.planes[node.plane];
  const bool           eye_front = plane.signed_distance(eye) >= 0.0f;
  const Bsp_child&     far_side  = eye_front ? node.back : node.front;
  const Bsp_child&     near_side = eye_front ? node.front : node.back;
  collect_leaves_back_to_front_(tree, far_side, eye, order);
  collect_leaves_back_to_front_(tree, near_side, eye, order);
}

void collect_back_to_front_(const Bsp_tree& tree, int32_t child, const glm::vec3& eye, std::vector<uint32_t>& order)
{
  if (child < 0)
    return;

  const Bsp_node& node      = tree.nodes[static_cast<size_t>(child)];
  const Plane&    plane     = tree.planes[static_cast<size_t>(node.plane)];
  const bool      eye_front = plane.signed_distance(eye) >= 0.0f;
  const int32_t   near_side = eye_front ? node.front : node.back;
  const int32_t   far_side  = eye_front ? node.back : node.front;

  collect_back_to_front_(tree, far_side, eye, order);
  for (uint32_t k = 0; k < node.polygon_count; ++k)
    order.push_back(node.first_polygon + k);
  collect_back_to_front_(tree, near_side, eye, order);
}

// Walks to the terminator for `point` with a loop (no recursion), so a deep tree cannot overflow the stack. The
// caller checks the kind before using the index.
Bsp_child find_leaf_child_(const Bsp_leaf_tree& tree, const glm::vec3& point)
{
  Bsp_child child = tree.root;
  while (child.kind == Bsp_child_kind::node)
  {
    const Bsp_leaf_node& node  = tree.nodes[child.index];
    const Plane&         plane = tree.planes[node.plane];
    // On the plane counts as front, like the node tree.
    child = (classify_point(plane, point) == Side::Back) ? node.back : node.front;
  }
  return child;
}

// True if the segment crosses this face inside its boundary. A segment lying in the face's plane, or wholly on
// one side of it, does not cross it.
bool segment_hits_face_(const Convex_polygon& face, const glm::vec3& a, const glm::vec3& b)
{
  const Plane plane        = plane_from_polygon(face);
  const float da           = plane.signed_distance(a);
  const float db           = plane.signed_distance(b);
  const bool  wholly_front = da > c_plane_epsilon && db > c_plane_epsilon;
  const bool  wholly_back  = da < -c_plane_epsilon && db < -c_plane_epsilon;
  const bool  in_plane     = std::fabs(da) <= c_plane_epsilon && std::fabs(db) <= c_plane_epsilon;
  const bool  crosses      = !(wholly_front || wholly_back || in_plane);
  if (crosses)
  {
    // Here da != db, so t is finite; the point is where the segment meets the face's plane.
    const float t = da / (da - db);
    return polygon_contains_point(face, a + t * (b - a));
  }

  return false;
}

bool leaf_segment_blocked_(const Bsp_leaf_tree& tree, const Bsp_child& child, const glm::vec3& a, const glm::vec3& b)
{
  if (child.kind == Bsp_child_kind::solid)
    return true;

  if (child.kind == Bsp_child_kind::leaf)
  {
    // Inside one leaf: the segment is blocked if it crosses one of the leaf's faces (the leaf's walls).
    const Bsp_leaf& leaf = tree.leaves[child.index];
    for (uint32_t k = 0; k < leaf.polygon_count; ++k)
    {
      if (segment_hits_face_(tree.polygons[leaf.first_polygon + k], a, b))
        return true;
    }
    return false;
  }

  const Bsp_leaf_node& node  = tree.nodes[child.index];
  const Plane&         plane = tree.planes[node.plane];
  const float          da    = plane.signed_distance(a);
  const float          db    = plane.signed_distance(b);

  // Both ends on the front side (or touching the plane): the whole segment lives in front.
  if (da >= -c_plane_epsilon && db >= -c_plane_epsilon)
    return leaf_segment_blocked_(tree, node.front, a, b);

  if (da <= c_plane_epsilon && db <= c_plane_epsilon)
    return leaf_segment_blocked_(tree, node.back, a, b);

  // The segment crosses the plane: cut it there and test each half in its own subtree.
  const float     t   = da / (da - db);
  const glm::vec3 mid = a + t * (b - a);
  if (da > 0.0f)
    return leaf_segment_blocked_(tree, node.front, a, mid) || leaf_segment_blocked_(tree, node.back, mid, b);

  return leaf_segment_blocked_(tree, node.back, a, mid) || leaf_segment_blocked_(tree, node.front, mid, b);
}
} // namespace
