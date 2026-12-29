# 05 - Player collision

**Outcome:** Standing-box collision against the node tree, FPV slide, and unstick when the start pose overlaps. Tutorial: [05-player-collision.md](../../docs/tutorials/05-player-collision.md).

## Prompt

```text
You are working on pvs. This chat is PHASE 05 only.

Read first:
- agents/reproduce/00-overview.md, _dual-target.md, 05-player-collision.md
- tuts/04_bsp_node_compiler/bsp_query.h, src/doc/architecture.md

Goal:
- New folder tuts/05_player_collision/ = copy of tuts/04_bsp_node_compiler/ plus this phase; add pvs_add_tutorial(05_player_collision tut05_player_collision ... DEFS GLM_FORCE_DEPTH_ZERO_TO_ONE) to the root CMakeLists.txt. Tests in its tests/ folder -> tut05_player_collision_tests. Drop any test file that is unchanged from lesson 04.
- bsp_aabb_overlaps_solid:
  - True when the box center is solid, or a face cuts the box by more than 1 mm
  - Touching a wall or the floor stays free
- view_collide:
  - Standing box around the eye: 0.25 m in XY, 1.64 m below, 0.11 m above
  - Axis slide in steps of at most 10 cm
  - Unstick when the start pose already overlaps, preferring a lift
- Viewer:
  - Collide with walls in FPV only
  - Green standing AABB in Aux view
  - SSAO uses that box
- Later lessons and the app use the quake-tech-lib copy

Out of scope: leaf-tree collision, portals, PVS.

Stop when native AND WASM Verify pass. Do not start phase 06. Do not git commit/push.
```

## Verify

- [ ] `tut05_player_collision_tests` passes (`BspQuery` standing box, `ViewCollide`)
- [ ] FPV collision stops at walls, floor, ceiling, and the X walls, and passes the doorway
- [ ] Entering FPV from an overlapping Earth pose still leaves WASD able to move
- [ ] Aux view shows the green standing AABB through walls
