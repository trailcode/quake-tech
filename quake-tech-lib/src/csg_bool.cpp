#include <csg/bool.h> // lesson 12

namespace qt
{

bool csg_solid(Csg_op op, bool a_solid, bool b_solid)
{
  if (op == Csg_op::Difference)
    return a_solid && !b_solid;
  else if (op == Csg_op::Intersection)
    return a_solid && b_solid;
  else
    return a_solid || b_solid;
}

bool csg_keep_coplanar_same_facing(Csg_op op, bool from_a)
{
  if (op == Csg_op::Difference)
    return false;
  else if (from_a)
    return true;
  else
    return false;
}

bool csg_keep_coplanar_opposite_facing(Csg_op op, bool from_a)
{
  if (op == Csg_op::Union)
    return false;
  else if (op == Csg_op::Intersection)
    return false;
  else
    return from_a;
}

} // namespace qt
