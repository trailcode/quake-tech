#pragma once

// Per-leaf draw data for the solid leaf tree (lesson 06). Pure CPU: no WebGPU, so the tests run natively.
//
// The mesh for a tree is build_mesh(polygons), where `polygons` is tree.polygons. Polygons are grouped per leaf, in
// that order, and build_mesh keeps each polygon's vertices and triangles together. So each leaf's triangles are one
// contiguous run of the index list, and a leaf draws with one call (Renderer::draw with fill_ranges).

#include "bsp_leaf_tree.h"
#include <geom/mesh.h> // lesson 02

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

// One triangle index range per leaf, in leaf order. Every polygon must have at least 3 vertices.
std::vector<qt::Index_range> leaf_index_ranges(const Bsp_leaf_tree& tree);

// tree.polygons, optionally recolored so each leaf has one flat color (the "color by leaf" view). The tree itself
// is not changed. With color_by_leaf false this is a plain copy.
std::vector<qt::Convex_polygon> leaf_polygons(const Bsp_leaf_tree& tree, bool color_by_leaf);

// A color per leaf number. Neighbouring numbers get far-apart hues (golden-ratio steps), so neighbours differ.
glm::vec3 leaf_debug_color(uint32_t leaf_index);