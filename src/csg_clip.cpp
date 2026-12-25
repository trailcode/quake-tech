#include "csg_clip.h"

#include <geom/plane.h>

#include <algorithm>
#include <vector>

namespace
{
constexpr float c_min_area = 1.0e-6f;

bool usable_(const qt::Convex_polygon& poly) { return poly.vertices.size() >= 3 && poly.area() >= c_min_area; }

bool keep_on_plane_(qt::Csg_op op, bool from_a, const qt::Convex_polygon& poly, const qt::Plane& brush_plane)
{
  const glm::vec3 n = poly.normal();
  if (glm::dot(n, brush_plane.normal) > 0.0f)
    return qt::csg_keep_coplanar_same_facing(op, from_a);
  else
    return qt::csg_keep_coplanar_opposite_facing(op, from_a);
}

void emit_leaf_(bool solid_leaf, bool keep_inside, const qt::Convex_polygon& poly, std::vector<qt::Convex_polygon>& out)
{
  if (!usable_(poly))
    return;
  else if (solid_leaf == keep_inside)
    out.push_back(poly);
}

// Inward edge planes of a convex face (CCW from the front): cross(face_normal, edge).
std::vector<qt::Plane> face_edge_planes_(const qt::Convex_polygon& face)
{
  std::vector<qt::Plane> planes;
  if (face.vertices.size() < 3)
    return planes;

  const glm::vec3 fn = face.normal();
  const size_t    n  = face.vertices.size();
  planes.reserve(n);
  for (size_t i = 0; i < n; ++i)
  {
    const glm::vec3& a    = face.vertices[i];
    const glm::vec3& b    = face.vertices[(i + 1) % n];
    const glm::vec3  edge = b - a;
    const float      elen = glm::length(edge);
    if (elen < qt::c_plane_epsilon)
      continue;
    else
    {
      // Inward in the face plane: left of each CCW edge when the face normal points toward the viewer
      // is cross(edge, normal). cross(normal, edge) is the opposite direction for these windings.
      const glm::vec3 inward = glm::cross(edge / elen, fn);
      if (glm::length(inward) < qt::c_plane_epsilon)
        continue;
      else
        planes.push_back(qt::plane_from_point_normal(a, inward));
    }
  }
  return planes;
}

std::vector<qt::Convex_polygon> clip_inside_planes_(const qt::Convex_polygon& poly, const std::vector<qt::Plane>& planes)
{
  std::vector<qt::Convex_polygon> cur;
  cur.push_back(poly);
  for (const qt::Plane& plane : planes)
  {
    std::vector<qt::Convex_polygon> next;
    next.reserve(cur.size() * 2);
    for (const qt::Convex_polygon& piece : cur)
    {
      if (!usable_(piece))
        continue;
      else
      {
        const qt::Polygon_class cls = qt::classify_polygon(plane, piece);
        if (cls == qt::Polygon_class::Spanning)
          next.push_back(qt::split_polygon(plane, piece).back);
        else if (cls == qt::Polygon_class::Back || cls == qt::Polygon_class::On)
          next.push_back(piece);
      }
    }
    cur.swap(next);
    if (cur.empty())
      break;
  }
  return cur;
}

void clip_outside_planes_rec_(const qt::Convex_polygon& poly, const std::vector<qt::Plane>& planes, size_t index,
                              std::vector<qt::Convex_polygon>& out)
{
  if (!usable_(poly))
    return;
  else if (index >= planes.size())
    return; // inside every edge: on the face interior
  else
  {
    const qt::Plane&        plane = planes[index];
    const qt::Polygon_class cls   = qt::classify_polygon(plane, poly);
    if (cls == qt::Polygon_class::Front)
      out.push_back(poly);
    else if (cls == qt::Polygon_class::On)
      // On the edge: not strictly outside the face; keep testing remaining edges.
      clip_outside_planes_rec_(poly, planes, index + 1, out);
    else if (cls == qt::Polygon_class::Back)
      clip_outside_planes_rec_(poly, planes, index + 1, out);
    else
    {
      const qt::Polygon_split split = qt::split_polygon(plane, poly);
      if (usable_(split.front))
        out.push_back(split.front);
      clip_outside_planes_rec_(split.back, planes, index + 1, out);
    }
  }
}

std::vector<qt::Convex_polygon> clip_outside_planes_(const qt::Convex_polygon& poly, const std::vector<qt::Plane>& planes)
{
  std::vector<qt::Convex_polygon> out;
  clip_outside_planes_rec_(poly, planes, 0, out);
  return out;
}

void clip_rec_(const qt::Convex_polygon& poly, const qt::Bsp_tree& tree, int32_t node, bool keep_inside, qt::Csg_op op, bool from_a,
               std::vector<qt::Convex_polygon>& out);

// Gather the faces stored in nodes below `node` whose plane `poly` lies on. Follows only the branches `poly`
// reaches, so the walk stays short.
void collect_coplanar_faces_(const qt::Bsp_tree& tree, int32_t node, const qt::Convex_polygon& poly,
                             std::vector<const qt::Convex_polygon*>& out)
{
  if (node < 0)
    return;
  else
  {
    const qt::Bsp_node&     bsp_node = tree.nodes[static_cast<size_t>(node)];
    const qt::Plane&        plane    = tree.planes[static_cast<size_t>(bsp_node.plane)];
    const qt::Polygon_class cls      = qt::classify_polygon(plane, poly);
    if (cls == qt::Polygon_class::On)
    {
      for (uint32_t i = 0; i < bsp_node.polygon_count; ++i)
        out.push_back(&tree.polygons[bsp_node.first_polygon + i]);
    }
    else if (cls == qt::Polygon_class::Front)
      collect_coplanar_faces_(tree, bsp_node.front, poly, out);
    else if (cls == qt::Polygon_class::Back)
      collect_coplanar_faces_(tree, bsp_node.back, poly, out);
    else
    {
      collect_coplanar_faces_(tree, bsp_node.front, poly, out);
      collect_coplanar_faces_(tree, bsp_node.back, poly, out);
    }
  }
}

// Coplanar with a node: only the overlap with that node's face polygons uses coplanar policy.
// The rest of the polygon (on the plane but outside those faces) is not on this boundary; the plane is not a
// surface there, so the front and back subtrees agree and the front subtree classifies it.
void handle_coplanar_(const qt::Convex_polygon& poly, const qt::Bsp_tree& tree, const qt::Bsp_node& bsp_node, const qt::Plane& plane,
                      bool keep_inside, qt::Csg_op op, bool from_a, std::vector<qt::Convex_polygon>& out)
{
  std::vector<qt::Convex_polygon> remainder;
  remainder.push_back(poly);

  // Faces on this plane that face the other way were pushed behind the node at compile time. A polygon
  // outside this node's own faces can still lie on one of them, so test those too.
  std::vector<const qt::Convex_polygon*> faces;
  for (uint32_t i = 0; i < bsp_node.polygon_count; ++i)
    faces.push_back(&tree.polygons[bsp_node.first_polygon + i]);
  collect_coplanar_faces_(tree, bsp_node.back, poly, faces);

  for (const qt::Convex_polygon* face_ptr : faces)
  {
    const qt::Convex_polygon&       face  = *face_ptr;
    const qt::Plane                 face_plane{face.normal(), 0.0f};
    const std::vector<qt::Plane>    edges = face_edge_planes_(face);
    std::vector<qt::Convex_polygon> next_remainder;
    next_remainder.reserve(remainder.size());
    for (const qt::Convex_polygon& piece : remainder)
    {
      if (!usable_(piece))
        continue;
      else
      {
        const std::vector<qt::Convex_polygon> overlap = clip_inside_planes_(piece, edges);
        for (const qt::Convex_polygon& bit : overlap)
        {
          if (usable_(bit) && keep_on_plane_(op, from_a, bit, face_plane))
            out.push_back(bit);
        }
        const std::vector<qt::Convex_polygon> outside = clip_outside_planes_(piece, edges);
        for (const qt::Convex_polygon& bit : outside)
        {
          if (usable_(bit))
            next_remainder.push_back(bit);
        }
      }
    }
    remainder.swap(next_remainder);
  }

  // On the plane but outside every node face: classify in the front subtree.
  for (const qt::Convex_polygon& bit : remainder)
  {
    if (usable_(bit))
      clip_rec_(bit, tree, bsp_node.front, keep_inside, op, from_a, out);
  }
}

void clip_rec_(const qt::Convex_polygon& poly, const qt::Bsp_tree& tree, int32_t node, bool keep_inside, qt::Csg_op op, bool from_a,
               std::vector<qt::Convex_polygon>& out)
{
  if (!usable_(poly))
    return;
  else if (node == qt::c_child_solid)
    emit_leaf_(true, keep_inside, poly, out);
  else if (node == qt::c_child_empty)
    emit_leaf_(false, keep_inside, poly, out);
  else if (node < 0)
    return;
  else
  {
    const qt::Bsp_node&     bsp_node = tree.nodes[static_cast<size_t>(node)];
    const qt::Plane&        plane    = tree.planes[static_cast<size_t>(bsp_node.plane)];
    const qt::Polygon_class cls      = qt::classify_polygon(plane, poly);
    if (cls == qt::Polygon_class::On)
      handle_coplanar_(poly, tree, bsp_node, plane, keep_inside, op, from_a, out);
    else if (cls == qt::Polygon_class::Front)
      clip_rec_(poly, tree, bsp_node.front, keep_inside, op, from_a, out);
    else if (cls == qt::Polygon_class::Back)
      clip_rec_(poly, tree, bsp_node.back, keep_inside, op, from_a, out);
    else
    {
      const qt::Polygon_split split = qt::split_polygon(plane, poly);
      clip_rec_(split.front, tree, bsp_node.front, keep_inside, op, from_a, out);
      clip_rec_(split.back, tree, bsp_node.back, keep_inside, op, from_a, out);
    }
  }
}

qt::Convex_polygon flip_poly_(qt::Convex_polygon poly)
{
  std::reverse(poly.vertices.begin(), poly.vertices.end());
  return poly;
}

void push_frags_(std::vector<Csg_fragment>& out, Csg_brush_id source, bool flipped, const std::vector<qt::Convex_polygon>& polys,
                 const std::vector<Csg_face_attr>* attrs, size_t face_index)
{
  for (const qt::Convex_polygon& poly : polys)
  {
    if (!usable_(poly))
      continue;
    else
    {
      Csg_fragment frag;
      frag.source = source;
      frag.face   = -1;
      if (attrs != nullptr && face_index < attrs->size())
        frag.face = (*attrs)[face_index].face_id;
      frag.flipped = flipped;
      frag.polygon = flipped ? flip_poly_(poly) : poly;
      out.push_back(frag);
    }
  }
}

void clip_brush_faces_(std::vector<Csg_fragment>& out, qt::Csg_op op, Csg_brush_id source, bool keep_inside, bool flip,
                       const Csg_brush& faces_brush, const Csg_brush& other)
{
  const bool from_a = source == Csg_brush_id::A;
  if (!csg_bounds_overlap(faces_brush.bounds_min, faces_brush.bounds_max, other.bounds_min, other.bounds_max))
  {
    // No AABB overlap: every face is outside the other brush.
    if (keep_inside)
      return;
    else
    {
      for (size_t i = 0; i < faces_brush.faces.size(); ++i)
      {
        std::vector<qt::Convex_polygon> one;
        if (usable_(faces_brush.faces[i]))
          one.push_back(faces_brush.faces[i]);
        push_frags_(out, source, flip, one, &faces_brush.face_attr, i);
      }
      return;
    }
  }

  for (size_t i = 0; i < faces_brush.faces.size(); ++i)
  {
    std::vector<qt::Convex_polygon> pieces;
    csg_clip_poly_to_tree(faces_brush.faces[i], other.tree, other.tree.root, keep_inside, op, from_a, pieces);
    push_frags_(out, source, flip, pieces, &faces_brush.face_attr, i);
  }
}
} // namespace

std::vector<qt::Convex_polygon> csg_invert_polys(const std::vector<qt::Convex_polygon>& polys)
{
  std::vector<qt::Convex_polygon> out;
  out.reserve(polys.size());
  for (const qt::Convex_polygon& poly : polys)
    out.push_back(flip_poly_(poly));
  return out;
}

void csg_clip_poly_to_tree(const qt::Convex_polygon& poly, const qt::Bsp_tree& tree, int32_t node, bool keep_inside, qt::Csg_op op,
                           bool from_a, std::vector<qt::Convex_polygon>& out)
{
  clip_rec_(poly, tree, node, keep_inside, op, from_a, out);
}

void csg_clip_polys_to_tree(std::vector<qt::Convex_polygon>& polys, std::vector<uint8_t>& deleted, const qt::Bsp_tree& tree,
                            bool keep_inside, qt::Csg_op op, bool from_a)
{
  if (deleted.size() < polys.size())
    deleted.resize(polys.size(), 0);

  const size_t count = polys.size();
  for (size_t i = 0; i < count; ++i)
  {
    if (deleted[i] != 0)
      continue;
    else
    {
      deleted[i] = 1;
      std::vector<qt::Convex_polygon> pieces;
      csg_clip_poly_to_tree(polys[i], tree, tree.root, keep_inside, op, from_a, pieces);
      for (qt::Convex_polygon& piece : pieces)
      {
        if (!usable_(piece))
          continue;
        else
        {
          polys.push_back(std::move(piece));
          deleted.push_back(0);
        }
      }
    }
  }
}

std::vector<Csg_fragment> csg_clip(qt::Csg_op op, const Csg_brush& a, const Csg_brush& b)
{
  std::vector<Csg_fragment> out;
  if (op == qt::Csg_op::Union)
  {
    clip_brush_faces_(out, op, Csg_brush_id::A, false, false, a, b);
    clip_brush_faces_(out, op, Csg_brush_id::B, false, false, b, a);
  }
  else if (op == qt::Csg_op::Intersection)
  {
    clip_brush_faces_(out, op, Csg_brush_id::A, true, false, a, b);
    clip_brush_faces_(out, op, Csg_brush_id::B, true, false, b, a);
  }
  else
  {
    clip_brush_faces_(out, op, Csg_brush_id::A, false, false, a, b);
    clip_brush_faces_(out, op, Csg_brush_id::B, true, true, b, a);
  }
  return out;
}
