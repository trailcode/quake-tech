#pragma once

// Versioned little-endian compiled-world file (lesson 11). Pure CPU: no WebGPU.
//
// Layout (all integers little-endian):
//   magic u32 = 'PVSW' (bytes P V S W), version u32 = 1
//   node_count, plane_count, leaf_count, polygon_count u32
//   root kind u32, root index u32
//   stats: polygons_in, polygons_out, split_count, solid_terminators, max_depth u32
//   planes: plane_count * (normal xyz f32, distance f32)
//   nodes:  node_count * (plane u32, front_kind u32, front_index u32, back_kind u32, back_index u32)
//   leaves: leaf_count * (first_polygon u32, polygon_count u32, bounds_min xyz f32, bounds_max xyz f32, pvs_row u32)
//   polygons: for each, color xyz f32, used u32, vertex_count u32, then vertex_count * xyz f32
//   rle_offsets: (leaf_count + 1) u32, then concatenated per-leaf RLE PVS rows (lesson 06 codec)
//
// Load never asserts on file bytes: it returns false and an error string for truncated, huge, or inconsistent data.

#include <bsp/leaf_tree.h> // lesson 06
#include <pvs/set.h>       // lesson 07

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace qt
{

constexpr uint32_t c_world_file_magic   = 0x57535650u; // 'PVSW' little-endian
constexpr uint32_t c_world_file_version = 1;

struct Compiled_world
{
  Bsp_leaf_tree tree;
  Pvs_set       pvs;
};

// Encode `world` into `bytes`. False only when the in-memory tree is internally inconsistent (counts disagree).
bool save_world(const Compiled_world& world, std::vector<uint8_t>& bytes, std::string& error);

bool load_world(const uint8_t* data, size_t size, Compiled_world& world, std::string& error);

bool save_world_file(const std::string& path, const Compiled_world& world, std::string& error);
bool load_world_file(const std::string& path, Compiled_world& world, std::string& error);

} // namespace qt
