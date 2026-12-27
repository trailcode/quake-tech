#pragma once

// PVS calculator scaffolding (lesson 08). Pure CPU: no WebGPU.
//
// One-way portals, anti-penumbra planes, cheap initial visibility, and a flood that walks the portal graph without
// clipping (lesson 09 adds clipping). Results are conservative: a leaf may be marked visible when a true line of
// sight does not exist, but a truly visible leaf must never be omitted.
//
// Master portal vertex lists in Portal_vis::points are immutable for the life of a calculation: clipping works on
// copies only (lesson 09).

#include <portal/portal.h> // lesson 06
#include <pvs/set.h>       // lesson 06

#include <cstdint>
#include <vector>

enum class Portal_vis_status : uint8_t
{
  Untested,
  Working,
  Done
};

// One directed opening: owned by `owner_leaf`, looking into `neighbor_leaf`. `plane.normal` points into the neighbor.
struct Portal_vis
{
  std::vector<glm::vec3> points; // master vertices; never mutated while calculating
  qt::Plane              plane;
  int32_t                owner_leaf{-1};
  int32_t                neighbor_leaf{-1};
  int32_t                source_portal{-1}; // index into Portal_set::portals this side came from; -1 if unknown
  std::vector<uint8_t>   possible;          // one bit per leaf (cheap filter)
  std::vector<uint8_t>   actual;            // one bit per leaf (flood / later clip result)
  int32_t                might_see_count{0};
  Portal_vis_status      status{Portal_vis_status::Untested};
};

struct Pvs_portals
{
  std::vector<Portal_vis>            portals;
  std::vector<std::vector<uint32_t>> by_leaf; // portals owned by each leaf
};

// Duplicate each two-sided portal into two one-way records (owner, neighbor, normal into neighbor).
Pvs_portals make_one_way_portals(const qt::Portal_set& set);

// Clip planes of the anti-penumbra of (source, target): source edge x target vertex, kept only when the plane
// cleanly separates the two portals.
std::vector<qt::Plane> build_anti_penumbra(const Portal_vis& source, const Portal_vis& target);

// Fill each portal's `possible` bits. Only rejects; never clears a leaf that could be visible.
void initial_portal_vis(Pvs_portals& portals);

// For every portal: flood through the portal graph using `possible` bits, no clipping. Writes `actual`.
void flood_portal_vis_skeleton(Pvs_portals& portals);

// initial_portal_vis then flood_portal_vis_skeleton.
void calculate_pvs(Pvs_portals& portals);

// Union each leaf's portals' actual bits (and the leaf itself) into a Pvs_set for the renderer.
qt::Pvs_set pvs_from_portal_vis(const Pvs_portals& portals, size_t leaf_count);
