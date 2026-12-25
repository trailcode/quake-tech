#include "csg_clip_convex.h"

#include <geom/plane.h> // lesson 03

#include <algorithm>
#include <vector>

namespace
{
constexpr float c_min_area = 1.0e-6f;

std::vector<qt::Plane> outward_planes_(const std::vector<qt::Convex_polygon>& faces)
{
  std::vector<qt::Plane> planes;
  planes.reserve(faces.size());
  for (const qt::Convex_polygon& face : faces)
  {
    if (face.vertices.size() < 3)
      continue;
    else
      planes.push_back(qt::plane_from_polygon(face));
  }
  return planes;
}

qt::Convex_polygon flip_poly_(qt::Convex_polygon poly)
{
  std::reverse(poly.vertices.begin(), poly.vertices.end());
  return poly;
}

bool keep_on_plane_(qt::Csg_op op, bool from_a, const qt::Convex_polygon& poly, const qt::Plane& brush_plane)
{
  const glm::vec3 n = poly.normal();
  if (glm::dot(n, brush_plane.normal) > 0.0f)
    return qt::csg_keep_coplanar_same_facing(op, from_a);
  else
    return qt::csg_keep_coplanar_opposite_facing(op, from_a);
}

// Inside a convex brush = behind every outward plane.
std::vector<qt::Convex_polygon> clip_inside_(const qt::Convex_polygon& poly, const std::vector<qt::Plane>& planes)
{
  std::vector<qt::Convex_polygon> cur;
  cur.push_back(poly);
  for (const qt::Plane& plane : planes)
  {
    std::vector<qt::Convex_polygon> next;
    next.reserve(cur.size() * 2);
    for (const qt::Convex_polygon& piece : cur)
    {
      if (piece.vertices.size() < 3 || piece.area() < c_min_area)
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

// Outside = in front of at least one outward plane. Walk planes; emit the front piece, recurse on the back.
void clip_outside_rec_(const qt::Convex_polygon& poly, const std::vector<qt::Plane>& planes, size_t index,
                       std::vector<qt::Convex_polygon>& out)
{
  if (poly.vertices.size() < 3 || poly.area() < c_min_area)
    return;
  else if (index >= planes.size())
    return; // behind every plane: inside the brush
  else
  {
    const qt::Plane&          plane = planes[index];
    const qt::Polygon_class   cls   = qt::classify_polygon(plane, poly);
    if (cls == qt::Polygon_class::Front)
      out.push_back(poly);
    else if (cls == qt::Polygon_class::On)
      out.push_back(poly);
    else if (cls == qt::Polygon_class::Back)
      clip_outside_rec_(poly, planes, index + 1, out);
    else
    {
      const qt::Polygon_split split = qt::split_polygon(plane, poly);
      if (split.front.vertices.size() >= 3 && split.front.area() >= c_min_area)
        out.push_back(split.front);
      clip_outside_rec_(split.back, planes, index + 1, out);
    }
  }
}

std::vector<qt::Convex_polygon> clip_outside_(const qt::Convex_polygon& poly, const std::vector<qt::Plane>& planes)
{
  std::vector<qt::Convex_polygon> out;
  clip_outside_rec_(poly, planes, 0, out);
  return out;
}

std::vector<qt::Convex_polygon> filter_coplanar_(qt::Csg_op op, bool from_a, const std::vector<qt::Convex_polygon>& pieces,
                                             const std::vector<qt::Plane>& other_planes)
{
  std::vector<qt::Convex_polygon> kept;
  kept.reserve(pieces.size());
  for (const qt::Convex_polygon& poly : pieces)
  {
    bool drop = false;
    for (const qt::Plane& plane : other_planes)
    {
      if (qt::classify_polygon(plane, poly) != qt::Polygon_class::On)
        continue;
      else if (!keep_on_plane_(op, from_a, poly, plane))
      {
        drop = true;
        break;
      }
    }
    if (!drop)
      kept.push_back(poly);
  }
  return kept;
}

void push_frags_(std::vector<Csg_fragment>& out, Csg_brush_id source, bool flipped, const std::vector<qt::Convex_polygon>& polys)
{
  for (const qt::Convex_polygon& poly : polys)
  {
    if (poly.vertices.size() < 3 || poly.area() < c_min_area)
      continue;
    else
    {
      Csg_fragment frag;
      frag.source  = source;
      frag.face    = -1;
      frag.flipped = flipped;
      frag.polygon = flipped ? flip_poly_(poly) : poly;
      out.push_back(frag);
    }
  }
}

void clip_brush_(std::vector<Csg_fragment>& out, qt::Csg_op op, Csg_brush_id source, bool keep_outside, bool flip,
                 const std::vector<qt::Convex_polygon>& faces, const std::vector<qt::Plane>& other_planes)
{
  const bool from_a = source == Csg_brush_id::A;
  for (const qt::Convex_polygon& face : faces)
  {
    std::vector<qt::Convex_polygon> pieces;
    if (keep_outside)
      pieces = clip_outside_(face, other_planes);
    else
      pieces = clip_inside_(face, other_planes);
    pieces = filter_coplanar_(op, from_a, pieces, other_planes);
    push_frags_(out, source, flip, pieces);
  }
}
} // namespace

std::vector<Csg_fragment> csg_clip_convex(qt::Csg_op op, const std::vector<qt::Convex_polygon>& faces_a,
                                          const std::vector<qt::Convex_polygon>& faces_b)
{
  const std::vector<qt::Plane>  planes_a = outward_planes_(faces_a);
  const std::vector<qt::Plane>  planes_b = outward_planes_(faces_b);
  std::vector<Csg_fragment> out;

  if (op == qt::Csg_op::Union)
  {
    clip_brush_(out, op, Csg_brush_id::A, true, false, faces_a, planes_b);
    clip_brush_(out, op, Csg_brush_id::B, true, false, faces_b, planes_a);
  }
  else if (op == qt::Csg_op::Intersection)
  {
    clip_brush_(out, op, Csg_brush_id::A, false, false, faces_a, planes_b);
    clip_brush_(out, op, Csg_brush_id::B, false, false, faces_b, planes_a);
  }
  else
  {
    clip_brush_(out, op, Csg_brush_id::A, true, false, faces_a, planes_b);
    clip_brush_(out, op, Csg_brush_id::B, false, true, faces_b, planes_a);
  }
  return out;
}
