#pragma once

// CSG boolean rules on solid / empty (lesson 12). Pure CPU. The 3D tree clipper is lesson 13.
//
// Facing: a brush face normal points into empty space (out of the solid). Winding is counterclockwise
// seen from that front side. Difference flips both winding and the implied plane of B fragments that
// become cavity walls.
//
// Coplanar policy (frozen for lesson 13):
// - Same-facing overlap: union and intersection keep A's fragment and drop B's duplicate.
// - Same-facing overlap on difference: drop both copies. B's same-facing face on A's surface is not a
//   carved wall.
// - Opposite-facing overlap: union drops both (the plane is interior). Intersection of volumes that
//   only touch is empty. Difference keeps A's face when A's solid behind it is still outside B.

#include <cstdint>

namespace qt
{

enum class Csg_op : uint8_t
{
  Union,
  Intersection,
  Difference,
};

// True when the result is solid. Difference is A AND NOT B.
bool csg_solid(Csg_op op, bool a_solid, bool b_solid);

// Same-facing coplanar overlap: true when this source's fragment is the copy to keep.
// `from_a` is true for an A fragment. Difference keeps neither copy.
bool csg_keep_coplanar_same_facing(Csg_op op, bool from_a);

// Opposite-facing coplanar overlap. Union keeps neither. Intersection keeps neither (touching
// volumes have empty interior). Difference keeps A's fragment.
bool csg_keep_coplanar_opposite_facing(Csg_op op, bool from_a);

} // namespace qt
