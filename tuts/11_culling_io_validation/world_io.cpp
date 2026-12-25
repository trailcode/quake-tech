#include "world_io.h"

#include <pvs/encode_rle.h> // lesson 05

#include <cstddef>
#include <cstring>
#include <fstream>

namespace
{
constexpr uint32_t c_max_count = 1'000'000u;

void put_u32_(std::vector<uint8_t>& out, uint32_t v)
{
  out.push_back(static_cast<uint8_t>(v));
  out.push_back(static_cast<uint8_t>(v >> 8));
  out.push_back(static_cast<uint8_t>(v >> 16));
  out.push_back(static_cast<uint8_t>(v >> 24));
}

void put_f32_(std::vector<uint8_t>& out, float v)
{
  uint32_t bits = 0;
  std::memcpy(&bits, &v, sizeof(bits));
  put_u32_(out, bits);
}

void put_vec3_(std::vector<uint8_t>& out, const glm::vec3& v)
{
  put_f32_(out, v.x);
  put_f32_(out, v.y);
  put_f32_(out, v.z);
}

struct Reader_
{
  const uint8_t* p{nullptr};
  size_t         n{0};
  size_t         i{0};
  std::string    err;

  bool fail_(const char* msg)
  {
    err = msg;
    return false;
  }

  bool u32(uint32_t& v)
  {
    if (i + 4 > n)
      return fail_("world file: truncated");

    v = static_cast<uint32_t>(p[i]) | (static_cast<uint32_t>(p[i + 1]) << 8) | (static_cast<uint32_t>(p[i + 2]) << 16) |
        (static_cast<uint32_t>(p[i + 3]) << 24);
    i += 4;
    return true;
  }

  bool f32(float& v)
  {
    uint32_t bits = 0;
    if (!u32(bits))
      return false;

    std::memcpy(&v, &bits, sizeof(v));
    return true;
  }

  bool vec3(glm::vec3& v) { return f32(v.x) && f32(v.y) && f32(v.z); }

  bool kind(qt::Bsp_child_kind& k)
  {
    uint32_t raw = 0;
    if (!u32(raw))
      return false;

    if (raw > 2)
      return fail_("world file: invalid child kind");

    k = static_cast<qt::Bsp_child_kind>(raw);
    return true;
  }
};

bool child_ok_(qt::Bsp_child_kind kind, uint32_t index, uint32_t node_count, uint32_t leaf_count, std::string& error)
{
  if (kind == qt::Bsp_child_kind::node)
  {
    if (index >= node_count)
    {
      error = "world file: node child index out of range";
      return false;
    }
  }
  else if (kind == qt::Bsp_child_kind::leaf)
  {
    if (index >= leaf_count)
    {
      error = "world file: leaf child index out of range";
      return false;
    }
  }
  return true;
}
} // namespace

bool save_world(const Compiled_world& world, std::vector<uint8_t>& bytes, std::string& error)
{
  error.clear();
  bytes.clear();

  const qt::Bsp_leaf_tree& tree = world.tree;
  if (world.pvs.leaf_count != tree.leaves.size())
  {
    error = "world file: PVS leaf count does not match the tree";
    return false;
  }

  if (tree.nodes.size() > c_max_count || tree.planes.size() > c_max_count || tree.leaves.size() > c_max_count ||
      tree.polygons.size() > c_max_count)
  {
    error = "world file: count exceeds the save limit";
    return false;
  }

  put_u32_(bytes, c_world_file_magic);
  put_u32_(bytes, c_world_file_version);
  put_u32_(bytes, static_cast<uint32_t>(tree.nodes.size()));
  put_u32_(bytes, static_cast<uint32_t>(tree.planes.size()));
  put_u32_(bytes, static_cast<uint32_t>(tree.leaves.size()));
  put_u32_(bytes, static_cast<uint32_t>(tree.polygons.size()));
  put_u32_(bytes, static_cast<uint32_t>(tree.root.kind));
  put_u32_(bytes, tree.root.index);
  put_u32_(bytes, static_cast<uint32_t>(tree.stats.polygons_in));
  put_u32_(bytes, static_cast<uint32_t>(tree.stats.polygons_out));
  put_u32_(bytes, static_cast<uint32_t>(tree.stats.split_count));
  put_u32_(bytes, static_cast<uint32_t>(tree.stats.solid_terminators));
  put_u32_(bytes, tree.stats.max_depth);

  for (const qt::Plane& plane : tree.planes)
  {
    put_vec3_(bytes, plane.normal);
    put_f32_(bytes, plane.distance);
  }
  for (const qt::Bsp_leaf_node& node : tree.nodes)
  {
    put_u32_(bytes, node.plane);
    put_u32_(bytes, static_cast<uint32_t>(node.front.kind));
    put_u32_(bytes, node.front.index);
    put_u32_(bytes, static_cast<uint32_t>(node.back.kind));
    put_u32_(bytes, node.back.index);
  }
  for (const qt::Bsp_leaf& leaf : tree.leaves)
  {
    put_u32_(bytes, leaf.first_polygon);
    put_u32_(bytes, leaf.polygon_count);
    put_vec3_(bytes, leaf.bounds_min);
    put_vec3_(bytes, leaf.bounds_max);
    put_u32_(bytes, leaf.pvs_row);
  }
  for (const qt::Convex_polygon& poly : tree.polygons)
  {
    put_vec3_(bytes, poly.color);
    put_u32_(bytes, poly.used_as_splitter ? 1u : 0u);
    put_u32_(bytes, static_cast<uint32_t>(poly.vertices.size()));
    for (const glm::vec3& v : poly.vertices)
      put_vec3_(bytes, v);
  }

  const size_t leaf_count = tree.leaves.size();
  const size_t stride     = qt::pvs_row_bytes(leaf_count);
  if (world.pvs.bits.size() != stride * leaf_count)
  {
    error = "world file: PVS bit buffer size does not match the leaf count";
    return false;
  }

  std::vector<uint32_t> offsets(leaf_count + 1, 0);
  std::vector<uint8_t>  rle;
  for (size_t leaf = 0; leaf < leaf_count; ++leaf)
  {
    offsets[leaf] = static_cast<uint32_t>(rle.size());
    std::vector<uint8_t> row(world.pvs.bits.begin() + static_cast<std::ptrdiff_t>(leaf * stride),
                             world.pvs.bits.begin() + static_cast<std::ptrdiff_t>(leaf * stride + stride));
    std::vector<uint8_t> encoded;
    qt::pvs_encode_rle(row, encoded);
    rle.insert(rle.end(), encoded.begin(), encoded.end());
  }
  offsets[leaf_count] = static_cast<uint32_t>(rle.size());
  for (uint32_t off : offsets)
    put_u32_(bytes, off);
  bytes.insert(bytes.end(), rle.begin(), rle.end());
  return true;
}

bool load_world(const uint8_t* data, size_t size, Compiled_world& world, std::string& error)
{
  error.clear();
  world = Compiled_world{};
  if (data == nullptr && size != 0)
  {
    error = "world file: null buffer";
    return false;
  }

  Reader_ in{data, size, 0, {}};
  uint32_t magic = 0;
  uint32_t version = 0;
  if (!in.u32(magic) || !in.u32(version))
  {
    error = in.err;
    return false;
  }

  if (magic != c_world_file_magic)
  {
    error = "world file: bad magic";
    return false;
  }

  if (version != c_world_file_version)
  {
    error = "world file: unsupported version";
    return false;
  }

  uint32_t node_count = 0, plane_count = 0, leaf_count = 0, polygon_count = 0;
  if (!in.u32(node_count) || !in.u32(plane_count) || !in.u32(leaf_count) || !in.u32(polygon_count))
  {
    error = in.err;
    return false;
  }

  if (node_count > c_max_count || plane_count > c_max_count || leaf_count > c_max_count || polygon_count > c_max_count)
  {
    error = "world file: count too large";
    return false;
  }

  qt::Bsp_leaf_tree tree;
  if (!in.kind(tree.root.kind) || !in.u32(tree.root.index))
  {
    error = in.err;
    return false;
  }

  uint32_t polygons_in = 0, polygons_out = 0, split_count = 0, solid_terminators = 0, max_depth = 0;
  if (!in.u32(polygons_in) || !in.u32(polygons_out) || !in.u32(split_count) || !in.u32(solid_terminators) ||
      !in.u32(max_depth))
  {
    error = in.err;
    return false;
  }

  tree.stats.polygons_in       = polygons_in;
  tree.stats.polygons_out      = polygons_out;
  tree.stats.split_count       = split_count;
  tree.stats.solid_terminators = solid_terminators;
  tree.stats.max_depth         = max_depth;
  tree.stats.node_count        = node_count;
  tree.stats.leaf_count        = leaf_count;

  tree.planes.resize(plane_count);
  for (qt::Plane& plane : tree.planes)
  {
    if (!in.vec3(plane.normal) || !in.f32(plane.distance))
    {
      error = in.err.empty() ? "world file: truncated at planes" : in.err;
      return false;
    }
  }

  tree.nodes.resize(node_count);
  for (size_t i = 0; i < tree.nodes.size(); ++i)
  {
    qt::Bsp_leaf_node& node = tree.nodes[i];
    if (!in.u32(node.plane) || !in.kind(node.front.kind) || !in.u32(node.front.index) || !in.kind(node.back.kind) ||
        !in.u32(node.back.index))
    {
      error = in.err.empty() ? "world file: truncated at nodes" : in.err;
      return false;
    }

    if (node.plane >= plane_count)
    {
      error = "world file: node plane index out of range";
      return false;
    }

    if (!child_ok_(node.front.kind, node.front.index, node_count, leaf_count, error) ||
        !child_ok_(node.back.kind, node.back.index, node_count, leaf_count, error))
      return false;
  }
  if (!child_ok_(tree.root.kind, tree.root.index, node_count, leaf_count, error))
    return false;

  tree.leaves.resize(leaf_count);
  for (qt::Bsp_leaf& leaf : tree.leaves)
  {
    if (!in.u32(leaf.first_polygon) || !in.u32(leaf.polygon_count) || !in.vec3(leaf.bounds_min) ||
        !in.vec3(leaf.bounds_max) || !in.u32(leaf.pvs_row))
    {
      error = in.err.empty() ? "world file: truncated at leaves" : in.err;
      return false;
    }

    const uint64_t end = static_cast<uint64_t>(leaf.first_polygon) + leaf.polygon_count;
    if (end > polygon_count)
    {
      error = "world file: leaf polygon range out of range";
      return false;
    }

    if (leaf.pvs_row != qt::c_no_pvs_row && leaf.pvs_row >= leaf_count)
    {
      error = "world file: leaf PVS row out of range";
      return false;
    }
  }

  tree.polygons.resize(polygon_count);
  for (qt::Convex_polygon& poly : tree.polygons)
  {
    uint32_t used = 0, vertex_count = 0;
    if (!in.vec3(poly.color) || !in.u32(used) || !in.u32(vertex_count))
    {
      error = in.err.empty() ? "world file: truncated at polygons" : in.err;
      return false;
    }

    if (vertex_count < 3 || vertex_count > 1024)
    {
      error = "world file: polygon vertex count is invalid";
      return false;
    }

    poly.used_as_splitter = used != 0;
    poly.vertices.resize(vertex_count);
    for (glm::vec3& v : poly.vertices)
    {
      if (!in.vec3(v))
      {
        error = in.err.empty() ? "world file: truncated at vertices" : in.err;
        return false;
      }
    }
  }

  std::vector<uint32_t> offsets(static_cast<size_t>(leaf_count) + 1, 0);
  for (uint32_t& off : offsets)
  {
    if (!in.u32(off))
    {
      error = in.err.empty() ? "world file: truncated at PVS offsets" : in.err;
      return false;
    }
  }
  const size_t rle_bytes = size - in.i;
  if (offsets[0] != 0 || offsets.back() != rle_bytes)
  {
    error = "world file: PVS RLE offsets do not match the remaining bytes";
    return false;
  }

  for (size_t leaf = 0; leaf < leaf_count; ++leaf)
  {
    if (offsets[leaf] > offsets[leaf + 1] || offsets[leaf + 1] > rle_bytes)
    {
      error = "world file: PVS RLE offsets are not increasing";
      return false;
    }
  }

  const uint8_t* rle_base = data + in.i;
  const size_t   stride   = qt::pvs_row_bytes(leaf_count);
  world.pvs.leaf_count    = leaf_count;
  world.pvs.bits.assign(stride * leaf_count, 0);
  for (size_t leaf = 0; leaf < leaf_count; ++leaf)
  {
    const uint32_t begin = offsets[leaf];
    const uint32_t end   = offsets[leaf + 1];
    std::vector<uint8_t> encoded(rle_base + begin, rle_base + end);
    std::vector<uint8_t> row;
    if (!qt::pvs_decode_rle(encoded, stride, row))
    {
      error = "world file: corrupt PVS RLE row";
      return false;
    }

    std::memcpy(world.pvs.bits.data() + leaf * stride, row.data(), stride);
  }

  world.tree = std::move(tree);
  return true;
}

bool save_world_file(const std::string& path, const Compiled_world& world, std::string& error)
{
  std::vector<uint8_t> bytes;
  if (!save_world(world, bytes, error))
    return false;

  std::ofstream out(path, std::ios::binary);
  if (!out)
  {
    error = "world file: could not open for write: " + path;
    return false;
  }

  out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  if (!out)
  {
    error = "world file: write failed: " + path;
    return false;
  }

  return true;
}

bool load_world_file(const std::string& path, Compiled_world& world, std::string& error)
{
  std::ifstream in(path, std::ios::binary);
  if (!in)
  {
    error = "world file: could not open for read: " + path;
    return false;
  }

  in.seekg(0, std::ios::end);
  const std::streamoff len = in.tellg();
  if (len < 0)
  {
    error = "world file: could not read size: " + path;
    return false;
  }

  in.seekg(0, std::ios::beg);
  std::vector<uint8_t> bytes(static_cast<size_t>(len));
  if (len > 0)
    in.read(reinterpret_cast<char*>(bytes.data()), len);

  if (!in)
  {
    error = "world file: read failed: " + path;
    return false;
  }

  return load_world(bytes.data(), bytes.size(), world, error);
}
