#pragma once

// PVS calculator (lessons 08-09). Pure CPU: no WebGPU.
//
// One-way portals, anti-penumbra planes, cheap initial visibility, and recursive portal flow with clipping.
// Results are conservative: a leaf may be marked visible when a true line of sight does not exist, but a truly
// visible leaf must never be omitted.
//
// Master portal vertex lists in Portal_vis::points are immutable for the life of a calculation: clipping works on
// copies only.

#include <portal/portal.h> // lesson 06
#include <pvs/set.h>       // lesson 06

#include <cstdint>
#include <functional>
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
  std::vector<uint8_t>   actual;            // one bit per leaf (clipped recursion result)
  int32_t                might_see_count{0};
  Portal_vis_status      status{Portal_vis_status::Untested};
};

struct Pvs_portals
{
  std::vector<Portal_vis>            portals;
  std::vector<std::vector<uint32_t>> by_leaf; // portals owned by each leaf
};

struct Pvs_progress
{
  size_t portals_done{0};
  size_t portals_total{0};
};

// Return false to cancel the calculation. Called after each root portal finishes.
using Pvs_progress_fn = std::function<bool(const Pvs_progress&)>;

struct Pvs_calc_stats
{
  double seconds{0.0};
  size_t portals_processed{0};
  size_t portals_total{0};
  size_t pvs_bytes_raw{0};
  size_t pvs_bytes_rle{0};
  bool   cancelled{false};
};

struct Pvs_leaf_output
{
  qt::Pvs_set          decoded;     // one bit row per leaf for the renderer
  std::vector<uint8_t> rle;         // concatenated RLE rows (lesson 05 format)
  std::vector<size_t>  rle_offsets; // start index of each leaf's RLE row in `rle` (size leaf_count + 1)
};

// Duplicate each two-sided portal into two one-way records (owner, neighbor, normal into neighbor).
Pvs_portals make_one_way_portals(const qt::Portal_set& set);

// Clip planes of the anti-penumbra of (source, target): source edge x target vertex, kept only when the plane
// cleanly separates the two portals.
std::vector<qt::Plane> build_anti_penumbra(const Portal_vis& source, const Portal_vis& target);

// Keep the part of `points` on the front (keep_front) or back side of `plane`. Mutates `points` in place.
// Returns false when fewer than three points remain.
bool clip_portal_points(std::vector<glm::vec3>& points, const qt::Plane& plane, bool keep_front);

// Clip `points` by every plane in `planes`, keeping the front half-space of each. Returns false when degenerate.
bool clip_to_anti_penumbra(std::vector<glm::vec3>& points, const std::vector<qt::Plane>& planes);

// Fill each portal's `possible` bits. Only rejects; never clears a leaf that could be visible.
void initial_portal_vis(Pvs_portals& portals);

// Recursive visibility for one root portal: writes that portal's `actual` bits. Uses copies of windings only.
void calc_portal_vis(Pvs_portals& portals, size_t source_index);

// Unclipped flood (lesson 08). Kept for comparison tests; `calculate_pvs` uses clipping instead.
void flood_portal_vis_skeleton(Pvs_portals& portals);

// initial_portal_vis, then calc_portal_vis for every portal. Optional progress; cancel stops early.
Pvs_calc_stats calculate_pvs(Pvs_portals& portals, const Pvs_progress_fn& progress = {});

// Union each leaf's portals' actual bits (and the leaf itself) into a Pvs_set for the renderer.
qt::Pvs_set pvs_from_portal_vis(const Pvs_portals& portals, size_t leaf_count);

// Same union, then RLE-encode each row (for size stats and later world files).
Pvs_leaf_output write_leaf_pvs(const Pvs_portals& portals, size_t leaf_count);
