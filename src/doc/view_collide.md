# `view/view_collide` (`quake-tech-lib/include/view/view_collide.h`, `quake-tech-lib/src/view_collide.cpp`; lesson 05 keeps `view_collide.*`)

Player collision response for FPV. Detection is `bsp_aabb_overlaps_solid` on the node tree in lesson 05 ([bsp_query.md](bsp_query.md)) and on the leaf tree from lesson 06 ([query_leaf.md](query_leaf.md)). `#include <view/view_collide.h> // lesson 05`.

| Member                                         | Purpose                                                                                               |
| ---------------------------------------------- | ----------------------------------------------------------------------------------------------------- |
| `Player_body`                                  | Standing box: XY half-width 0.25 m, 1.6383 m below the eyes, 0.1143 m above                           |
| `player_standing_aabb(eye)`                    | Axis-aligned box around the eye, used by the Aux overlay and SSAO                                     |
| `slide_move_solid(tree, from, wanted, radius)` | Unstick an overlapping start, then slide toward `wanted` one axis at a time in steps of at most 10 cm |

Collision runs only in FPV. Earth orbit can leave the standing box overlapping solid. `slide_move_solid` first looks for a nearby free pose, preferring a lift, then a drop, then XY rings, then Z plus XY. A 1 mm touch does not count as blocked, so the body can rest on the floor and slide along a wall.

## Used by

- Lesson 05 `tut05.cpp` keeps the local copy and tests the node tree.
- Lessons 06+ and the application include the library copy. Lesson 12 (flat CSG view) does not use it.
- Tests: `tut05_player_collision_tests` (`ViewCollide.*`) and `quake-tech_tests` (`tests/view_collide_test.cpp`).

Lesson: [05-player-collision.md](../../docs/tutorials/05-player-collision.md).
