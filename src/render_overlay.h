#pragma once

// Highlight geometry the viewer draws over the scene (lesson 04): a node's splitting plane, and the face under the
// mouse (a translucent fill plus an outline). Pure CPU: no WebGPU, so the tests run natively. The renderer draws
// these meshes as overlays (see Renderer::set_overlay).

#include <bsp/compile_node.h>
#include <bsp/query.h>
#include <cull/frustum.h>
#include <geom/aabb.h> // lesson 03
#include <geom/plane.h>
#include <geom/mesh.h>
#include <portal/portal.h>

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <vector>

// Axis-aligned box around every polygon vertex. `polygons` must not be empty.
qt::Aabb polygon_bounds(const std::vector<qt::Convex_polygon>& polygons);

// A node's splitting plane as one convex polygon, clipped to `box` (the hover highlight draws it). When lift_m is
// non-zero, the mesh is two copies moved +/- lift_m along the plane normal so either side clears coplanar walls.
// Returns an empty mesh when the plane misses the box. Triangles only (no edge list).
qt::Mesh plane_overlay_mesh(const qt::Plane& plane, const qt::Aabb& box, const glm::vec3& color, float lift_m);

// Copies of `polygon` for a translucent overlay: one unmoved copy when lift_m is 0, otherwise two copies moved
// +/- lift_m along unit_normal so either side clears coplanar geometry. Color is taken from `polygon.color`.
std::vector<qt::Convex_polygon> overlay_lifted_polygons(const qt::Convex_polygon& polygon, const glm::vec3& unit_normal, float lift_m);

// The polygon as a fill, moved `lift_m` along its normal so it does not fight the wall for depth. Triangles only.
// An empty mesh for a polygon with fewer than three vertices.
qt::Mesh face_overlay_mesh(const qt::Convex_polygon& polygon, float lift_m, const glm::vec3& color);

// The polygon's edges as a band `width_m` wide, drawn just inside each edge (so the outline never leaves the face),
// moved `lift_m` along the normal. The width is capped at a quarter of the polygon's inradius so a small face keeps
// some fill. Triangles only: the GPU's line primitive is one pixel wide, too thin to stand out.
qt::Mesh face_outline_mesh(const qt::Convex_polygon& polygon, float width_m, float lift_m, const glm::vec3& color);

// Portal edges for the screen-space wire shader. Each edge is four vertices, in order:
// end A side -1, end A side +1, end B side -1, end B side +1. `position` is that end, `normal` is
// the other end, and `color` is the wire RGB. The shader reads the side from the vertex index.
qt::Mesh portal_wire_mesh(const qt::Convex_polygon& polygon, float lift_m, const glm::vec3& color);

// Outline along the outer boundary of several coplanar polygons (shared internal edges are skipped). Used when a BSP
// node owns more than one face on its splitting plane so per-face insets do not leave gaps along interior seams.
qt::Mesh region_outline_mesh(const std::vector<qt::Convex_polygon>& polygons, float width_m, float lift_m, const glm::vec3& color);

// An outline width that looks about the same on screen at any distance: proportional to `distance_m`, within limits.
float outline_width_m(float distance_m);

// World-space width that reads as about `pixels` on screen at `distance_m` (default one pixel per face).
float hairline_width_m(float distance_m, float pixels = 1.0f);

// Convex solid cell for a terminator path from bsp_path_to_terminator: the intersection of the half-spaces along
// `path` (front or back of each node plane) clipped to `box`. Each bounding plane contributes one translucent face.
// Empty mesh when the cell vanishes or `path` is empty.
qt::Mesh solid_cell_overlay_mesh(const qt::Bsp_tree& tree, const std::vector<qt::Bsp_path_step>& path, const qt::Aabb& box,
                             const glm::vec3& color, float lift_m);

// Axis-aligned box as six translucent faces. Empty when any half-extent is not positive.
qt::Mesh aabb_overlay_mesh(const qt::Aabb& box, const glm::vec3& color);

// Edge bands of that box. Empty when any half-extent or `width_m` is not positive.
qt::Mesh aabb_outline_mesh(const qt::Aabb& box, const glm::vec3& color, float width_m);

// Main-camera clip volume as six faces. `view_proj` is the same matrix the scene uses (WebGPU 0..1 depth).
// Empty when the matrix is not invertible.
qt::Mesh frustum_overlay_mesh(const glm::mat4& view_proj, const glm::vec3& color);

// Opaque edge bands of that volume. `viewer_pos` sets per-face width so the lines stay about two pixels
// from that eye (the Aux camera). Empty when the matrix is not invertible.
qt::Mesh frustum_outline_mesh(const glm::mat4& view_proj, const glm::vec3& color, const glm::vec3& viewer_pos);

// Portals whose `leaf_a` or `leaf_b` is marked in `drawn_leaf`. Empty when none match. Lift clears coplanar walls.
// If `frustum` is non-null, portals that meet the view cone use `color`; others use `miss_color`.
qt::Mesh active_portal_overlay_mesh(const std::vector<qt::Portal>& portals, const std::vector<uint8_t>& drawn_leaf,
                                const glm::vec3& color, float lift_m,
                                const std::array<qt::Plane, qt::c_frustum_plane_count>* frustum    = nullptr,
                                const glm::vec3&                                miss_color = glm::vec3(1.0f, 0.55f, 0.15f));

// Opaque hairline edges of those same portals. `edge_pixels` is the on-screen width from `viewer_pos`.
// Same `frustum` / `miss_color` split as the fill.
qt::Mesh active_portal_outline_mesh(const std::vector<qt::Portal>& portals, const std::vector<uint8_t>& drawn_leaf,
                                const glm::vec3& color, float lift_m, const glm::vec3& viewer_pos, float edge_pixels,
                                const std::array<qt::Plane, qt::c_frustum_plane_count>* frustum    = nullptr,
                                const glm::vec3&                                miss_color = glm::vec3(1.0f, 0.55f, 0.15f));

// Opaque hairline edges of hidden-leaf polygons. `edge_pixels` is the on-screen width from `viewer_pos`.
qt::Mesh hidden_leaf_outline_mesh(const std::vector<qt::Convex_polygon>& polygons, const glm::vec3& viewer_pos, float edge_pixels,
                              const glm::vec3& color, float lift_m);
