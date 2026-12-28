#include "bsp_compile_leaf.h"
#include <portal/ops.h> // lesson 07
#include "pvs_calc.h"
#include <render/overlay.h>
#include <world/io.h>   // lesson 11
#include <world/test.h> // lesson 02

#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

namespace
{
qt::Compiled_world compile_hub_()
{
  qt::Convex_polys   world = qt::build_four_room_hub_world();
  qt::Compiled_world out;
  out.tree                       = compile_bsp_leaf(world);
  const qt::Aabb       world_box = polygon_bounds(world);
  const qt::Portal_set set       = qt::build_portals(out.tree, world_box);
  Pvs_portals          portals   = make_one_way_portals(set);
  calculate_pvs(portals);
  const Pvs_leaf_output leaf_out = write_leaf_pvs(portals, out.tree.leaves.size());
  out.pvs                        = leaf_out.decoded;
  for (size_t i = 0; i < out.tree.leaves.size(); ++i)
    out.tree.leaves[i].pvs_row = static_cast<uint32_t>(i);
  return out;
}

void expect_equal_(const qt::Compiled_world& a, const qt::Compiled_world& b)
{
  EXPECT_EQ(a.tree.nodes.size(), b.tree.nodes.size());
  EXPECT_EQ(a.tree.planes.size(), b.tree.planes.size());
  EXPECT_EQ(a.tree.leaves.size(), b.tree.leaves.size());
  EXPECT_EQ(a.tree.polygons.size(), b.tree.polygons.size());
  EXPECT_EQ(static_cast<uint32_t>(a.tree.root.kind), static_cast<uint32_t>(b.tree.root.kind));
  EXPECT_EQ(a.tree.root.index, b.tree.root.index);
  ASSERT_EQ(a.pvs.leaf_count, b.pvs.leaf_count);
  ASSERT_EQ(a.pvs.bits.size(), b.pvs.bits.size());
  EXPECT_EQ(a.pvs.bits, b.pvs.bits);
  for (size_t i = 0; i < a.tree.leaves.size(); ++i)
  {
    EXPECT_EQ(a.tree.leaves[i].first_polygon, b.tree.leaves[i].first_polygon);
    EXPECT_EQ(a.tree.leaves[i].polygon_count, b.tree.leaves[i].polygon_count);
    EXPECT_EQ(a.tree.leaves[i].pvs_row, b.tree.leaves[i].pvs_row);
    EXPECT_EQ(a.tree.leaves[i].bounds.lo, b.tree.leaves[i].bounds.lo);
    EXPECT_EQ(a.tree.leaves[i].bounds.hi, b.tree.leaves[i].bounds.hi);
  }
  for (size_t i = 0; i < a.tree.polygons.size(); ++i)
  {
    EXPECT_EQ(a.tree.polygons[i].vertices.size(), b.tree.polygons[i].vertices.size());
    EXPECT_EQ(a.tree.polygons[i].vertices, b.tree.polygons[i].vertices);
  }
}
} // namespace

TEST(WorldIo, RoundTripFourRoomHub)
{
  const qt::Compiled_world src = compile_hub_();
  std::vector<uint8_t>     bytes;
  std::string              error;
  ASSERT_TRUE(qt::save_world(src, bytes, error)) << error;
  ASSERT_FALSE(bytes.empty());

  qt::Compiled_world loaded;
  ASSERT_TRUE(qt::load_world(bytes.data(), bytes.size(), loaded, error)) << error;
  expect_equal_(src, loaded);

#ifdef PVS_TUTORIAL_DIR
  const std::filesystem::path dir = std::filesystem::path(PVS_TUTORIAL_DIR) / "data";
  std::error_code             ec;
  std::filesystem::create_directories(dir, ec);
  const std::string path = (dir / "test_world.pvsb").string();
  ASSERT_TRUE(qt::save_world_file(path, src, error)) << error;
  qt::Compiled_world from_file;
  ASSERT_TRUE(qt::load_world_file(path, from_file, error)) << error;
  expect_equal_(src, from_file);
#endif
}

TEST(WorldIo, RejectsTruncatedFile)
{
  const qt::Compiled_world src = compile_hub_();
  std::vector<uint8_t>     bytes;
  std::string              error;
  ASSERT_TRUE(qt::save_world(src, bytes, error)) << error;
  ASSERT_GT(bytes.size(), 16u);

  bytes.resize(bytes.size() / 2);
  qt::Compiled_world loaded;
  EXPECT_FALSE(qt::load_world(bytes.data(), bytes.size(), loaded, error));
  EXPECT_FALSE(error.empty());
}

TEST(WorldIo, RejectsBadMagic)
{
  const qt::Compiled_world src = compile_hub_();
  std::vector<uint8_t>     bytes;
  std::string              error;
  ASSERT_TRUE(qt::save_world(src, bytes, error)) << error;
  bytes[0] ^= 0xFF;
  qt::Compiled_world loaded;
  EXPECT_FALSE(qt::load_world(bytes.data(), bytes.size(), loaded, error));
  EXPECT_NE(error.find("magic"), std::string::npos);
}

TEST(WorldIo, RejectsHugeCount)
{
  std::vector<uint8_t> bytes;
  auto                 put_u32 = [&](uint32_t v)
  {
    bytes.push_back(static_cast<uint8_t>(v));
    bytes.push_back(static_cast<uint8_t>(v >> 8));
    bytes.push_back(static_cast<uint8_t>(v >> 16));
    bytes.push_back(static_cast<uint8_t>(v >> 24));
  };

  put_u32(qt::c_world_file_magic);
  put_u32(qt::c_world_file_version);
  put_u32(2'000'000u); // node_count
  put_u32(0);
  put_u32(0);
  put_u32(0);
  qt::Compiled_world loaded;
  std::string        error;
  EXPECT_FALSE(qt::load_world(bytes.data(), bytes.size(), loaded, error));
  EXPECT_NE(error.find("too large"), std::string::npos);
}
