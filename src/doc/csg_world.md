# `csg_world` (`src/csg_world.*`)

Brush CSG worlds for the application and lesson 13. Two-room script, a linear room chain, or a seeded random layout. Outer hull minus cavities; corridor differences keep wall volume solid. Outer hull faces are dropped so the result is sealed.

## API

| Member                                      | Purpose                                                               |
| ------------------------------------------- | --------------------------------------------------------------------- |
| `csg_scripted_rooms_world()`                | Lesson-13 two-room polygon list                                       |
| `csg_scripted_rooms_world(t)`               | Same, plus leaf/portal/PVS timings and validator result in `t`        |
| `csg_generate_rooms_world(n)`               | Linear chain of `n` rooms (clamped 1..8) with doorways                |
| `csg_generate_rooms_world(n, t)`            | Same, plus timings and validator result                               |
| `csg_generate_random_world(n, s)`           | Seeded random rooms and routed halls; spawn and look target filled in |
| `csg_generate_random_world(n,s,t)`          | Same, plus timings and validator result                               |
| `csg_generate_random_world(p[, t])`         | Same with every knob in `Csg_gen_params` (clamped first)              |
| `csg_generate_random_world(p, progress)`    | Geometry only; optional stage callback (0..1)                         |
| `csg_generate_random_world(p, t, progress)` | Geometry plus brush/clip timings; the viewer compiles itself          |
| `csg_gen_params_clamp`                      | Clamp every knob to its range, keep min <= max; idempotent            |
| `csg_rooms_clamp_count`                     | Clamp room count to 1..100 (`c_csg_rooms_max`)                        |
| `csg_rooms_spawn` / `look_target`           | Linear-chain first-room spawn and last-room LOS target                |

`Csg_gen_params` knobs (meters; defaults reproduce the original world):

| Field                              | Default        | Meaning                                                                               |
| ---------------------------------- | -------------- | ------------------------------------------------------------------------------------- |
| `room_count`, `seed`               | 25, 1          | Rooms (1..100) and RNG seed                                                           |
| `room_min_m`, `room_max_m`         | 10, 16.25      | Room width and depth are drawn from this range (2..50)                                |
| `hall_len_min_m`, `hall_len_max_m` | 0.75, 50       | Gap to every room is at least min; gap to the nearest room is at most max (0.75..150) |
| `hall_width_m`                     | 2.5            | Hall and doorway width (0.5..8); rooms stay wide enough for a doorway                 |
| `room_height_m`, `hall_height_m`   | 6.25, 4.875    | Room ceiling above the floor (2..15); doorway top stays below it                      |
| `levels`                           | 4              | Floor levels (1..10). 1 is the flat world                                             |
| `level_rise_m`                     | 3.75           | Floor height difference between adjacent levels (1..10)                               |
| `stair_chance`                     | 0.6            | Chance a new room is placed one level up or down from its neighbor (0..1)             |
| `step_rise_m`, `step_run_m`        | 0.1778, 0.2794 | Riser and tread of each step (7 in and 11 in); ranges 0.1..1 and 0.2..2.5             |
| `stair_ceiling`                    | 2 (random)     | Over a staircase: 0 sloped plane, 1 flat roof, 2 one of the two per staircase         |

Same parameters and seed rebuild the same random world. Rooms snap to 0.25 m. Placement scatters candidates in the build area; if none fits the hall-length range it attaches a room beside an existing one (mostly facing, so a straight hall fits; sometimes corner-offset for an L hall). Each room connects to the nearest earlier room with a hall.

**Depth.** With `levels` > 1 each new room may sit one level up or down from the room it connects to (`stair_chance`). Its hall then carries a staircase: the leg with the longest straight run clear of both rooms and the other legs is cut as one cavity per step (floor `step_rise_m` higher each step), butted together. The ceiling is either a sloped plane parallel to the stair pitch (each step is a convex wedge: flat floor, tilted top, meeting the landings' ceilings at both ends; headroom is `hall_height_m` minus one rise at worst) or a flat roof: every step's air is extended up to the upper landing's ceiling height, so the empty space is a stairwell under one roof (`stair_ceiling`); legs before it sit at the old floor and legs after it at the new one. If no leg is long enough the room stays on its neighbor's level. With more than one level every hall keeps at least one staircase length (`ceil(level_rise_m / step_rise_m) * step_run_m`) between rooms. Rooms still never overlap in plan, so levels are connected terraces, not stacked floors. `Csg_generated_world` reports `stair_count` and `level_count`; `spawn` and `look_target` sit at eye height (1.64 m, a 5 ft 9 in person) above their room floors. Stair defaults are a 7 in rise and an 11 in run. The defaults are 2.5 times the original compact world (rooms 4..6.5 m, 1 m halls, 2.5 m rooms) so the rooms and halls are not cramped. The `(n, seed)` overloads keep that original compact flat world (`levels` 1).

Carving does not rebuild a BSP of the growing solid for each cavity: every surface face is clipped to outside the new cavity, and each wall of the new cavity is kept only outside the earlier cavities (`carve_cavities_`). A cavity edge within 1 mm of a room or earlier hall plane is pulled onto that plane, so a 7 in / 11 in step that misses a 0.25 m wall does not leave a hairline. Carving 50 rooms with stairs stays near 4 s; leaf compile, portals, and PVS take the rest, about a minute in all. 100 rooms and 10 levels take longer. The viewer shows a progress popup on **Generate CSG world** / **New seed**. A hall meets each room with a full-width doorway on one wall, uses a straight run when the rooms face each other, and otherwise takes an L or Z route that stays out of the other rooms.

## Used by

App viewer (`src/main.cpp` generates, compiles, and walks the result), tut13 viewer (scripted world), `WorldIo.RoundTripCsgRoomsWorld`, `Csg.ScriptedRoomsWorldIsSealedAndRoundTrips`, `Csg.GeneratedRoomsWorldIsSealed`, `Csg.RandomRoomsWorldIsSeededAndSealed`, `Csg.RandomRoomsSweepStaysSealed`, `Csg.RandomRoomsFiveSeedOneHallsStayOnWalls`, `Csg.StairWorldsSealAndClimb`, `Csg.StairHallLiftsTheFloor`, `Csg.FlatLegacyOverloadStaysFlat`, `Csg.ParallelStairsShareRiserPlanes`, `Csg.ScaledStairWorldSealsWithoutAHairline`, and `Csg.RandomRoomsMaxCountBuildsAndSeals`.
