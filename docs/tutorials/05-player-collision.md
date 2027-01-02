# 05 - Player collision

<img src="../images/05-player-collision.png" alt="05 - Player collision: the standing box in the Aux view" width="960">

[<img src="../images/run-wasm-build.png" alt="Run the WASM build" width="234">](https://trailcode.github.io/quake-tech/tut05_player_collision.html)

Reference code: `tuts/05_player_collision/` (Visual Studio project **tut05_player_collision**, tests `tut05_player_collision_tests`). It is a snapshot of lesson 04 plus this lesson. File paths below are relative to that folder.

## Goal

Detect when the player body overlaps solid space, and slide or unstick that body so FPV movement stays outside the walls.

## Why

Lesson 04 can say whether a point or a segment is in solid space. A walking player is not a point: the eyes sit near the top of a standing body. Collision tests that body, then changes the move so the body stays in empty space. The same test later runs on the leaf tree.

## You will build

- `bsp_aabb_overlaps_solid`:
  - True when the box center is solid, or a face cuts the box by more than 1 mm
  - Touching a wall or the floor stays free
- `view_collide`:
  - Standing box around the eye: 0.25 m in XY, 1.64 m below, 0.11 m above
  - Axis slide in steps of at most 10 cm
  - Unstick when the start pose already overlaps, preferring a lift
- Viewer:
  - **Collide with walls** in FPV only
  - Green standing AABB in **Aux view**
  - SSAO treats that box as an occluder

## Concepts

- **Detection:**
  - The eye can be in empty space while the feet or shoulders are in solid
  - A box overlaps if its center is solid, even when no face cuts it
  - A 1 mm touch does not count, so the body can rest against a wall and slide

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/05-standing-box-dark.png">
  <img src="../images/05-standing-box.png" alt="Standing box around the eye: 0.25 m to each side, 1.64 m below, and 0.11 m above. The eye can be in empty space while the feet are in the floor. A 1 mm touch stays free, and a deeper overlap is blocked." width="740">
</picture>

- **Response:**
  - Try the move one axis at a time
  - Drop a step that would put the standing box in solid
  - The kept axes are the slide along the wall
- **Recovery:**
  - Earth orbit ignores collision and can leave the body overlapping a floor or wall
  - Entering FPV lifts or shifts the eyes to a nearby free pose before the slide runs
  - Without that recovery, every later step still overlaps and WASD cannot move

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/05-slide-unstick-dark.png">
  <img src="../images/05-slide-unstick.png" alt="A diagonal move into a wall keeps the step along the wall and drops the step into the wall. If the standing box already overlaps the floor, unstick lifts it to a free pose first." width="740">
</picture>


## Steps

1. Copy `tuts/04_bsp_node_compiler/` to `tuts/05_player_collision/` and add the `pvs_add_tutorial(...)` line. Drop unchanged tests.
2. Add `bsp_aabb_overlaps_solid` to `bsp_query`. Test an open room, a wall overlap, a touch, the doorway, and a box buried in the wall.
3. Add `view_collide`: the standing box, the axis slide, and the unstick search. Test a free pose, a wall stop, a floor lift, a wall shift, and the doorway.
4. In `tut05.cpp`, slide in FPV when **Collide with walls** is on. Draw the standing box in Aux and pass it to SSAO.

## Check yourself

**Native**

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --target tut05_player_collision tut05_player_collision_tests
.\build\Release\tut05_player_collision.exe
ctest --test-dir build -C Release -R tut05 --output-on-failure
```

- [ ] `BspQuery.StandingBoxStopsAtWallsAndClearsTheDoorway` and `ViewCollide.*` pass
- [ ] **Collide with walls** on (in FPV): walls, floor, ceiling, and the X walls stop you, the doorway stays open, and a wall slide does not stick
- [ ] Zoom close to the floor or a wall in Earth, switch to FPV, and WASD still moves after the body is lifted or shifted clear
- [ ] The green standing AABB shows through walls in **Aux view** and follows the camera

**WASM**

- [ ] `http://localhost:8000/tut05_player_collision.html` shows the same collision behavior

**Understanding**

- [ ] Why can the eye be in empty space while the standing box still overlaps the floor?
- [ ] Why does a slide test axes separately instead of rejecting the whole move?

## Common mistakes

- Testing only the eye point, so the body walks through a wall the eyes can see past
- Treating a 1 mm touch as blocked, so the body sticks to the wall it is resting on
- Sliding from an overlapping start without unstick, so every step is rejected

## Stretch

Show the standing box only while **Collide with walls** is on.

## Agent shortcut

[agents/reproduce/05-player-collision.md](../../agents/reproduce/05-player-collision.md)

## Next

[06-bsp-leaf-compiler.md](06-bsp-leaf-compiler.md)
