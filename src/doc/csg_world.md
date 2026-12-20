# `csg_world` (`src/csg_world.*`)

Brush CSG worlds for the application and lesson 13. Two-room script, a linear room chain, or a seeded random layout. Outer hull minus cavities; corridor differences keep wall volume solid. Outer hull faces are dropped so the result is sealed.

## API

| Member                              | Purpose                                                                   |
| ----------------------------------- | ------------------------------------------------------------------------- |
| `csg_scripted_rooms_world()`        | Lesson-13 two-room polygon list                                           |
| `csg_scripted_rooms_world(t)`       | Same, plus leaf/portal/PVS timings and validator result in `t`            |
| `csg_generate_rooms_world(n)`       | Linear chain of `n` rooms (clamped 1..8) with doorways                    |
| `csg_generate_rooms_world(n, t)`    | Same, plus timings and validator result                                   |
| `csg_generate_random_world(n, s)`   | Seeded random rooms and routed 1 m halls; spawn and look target filled in |
| `csg_generate_random_world(n,s,t)`  | Same, plus timings and validator result                                   |
| `csg_generate_random_world(p[, t])` | Same with every knob in `Csg_gen_params` (clamped first)                  |
| `csg_gen_params_clamp`              | Clamp every knob to its range, keep min <= max; idempotent                |
| `csg_rooms_clamp_count`             | Clamp room count to 1..50 (`c_csg_rooms_max`)                             |
| `csg_rooms_spawn` / `look_target`   | Linear-chain first-room spawn and last-room LOS target                    |

`Csg_gen_params` knobs (meters; defaults reproduce the original world):

| Field                              | Default   | Meaning                                                                              |
| ---------------------------------- | --------- | ------------------------------------------------------------------------------------ |
| `room_count`, `seed`               | 2, 1      | Rooms (1..50) and RNG seed                                                           |
| `room_min_m`, `room_max_m`         | 4, 6.5    | Room width and depth are drawn from this range (2..20)                               |
| `hall_len_min_m`, `hall_len_max_m` | 0.75, 20  | Gap to every room is at least min; gap to the nearest room is at most max (0.75..60) |
| `hall_width_m`                     | 1         | Hall and doorway width (0.5..3); rooms stay wide enough for a doorway                |
| `room_height_m`, `hall_height_m`   | 2.5, 1.95 | Room ceiling above the floor (2..6); doorway top stays below it                      |

Same parameters and seed rebuild the same random world. Rooms snap to 0.25 m. Placement scatters candidates in the build area; if none fits the hall-length range it attaches a room beside an existing one (mostly facing, so a straight hall fits; sometimes corner-offset for an L hall). Each room connects to the nearest earlier room with a hall. A hall meets each room with a full-width doorway on one wall, uses a straight run when the rooms face each other, and otherwise takes an L or Z route that stays out of the other rooms.

## Used by

App viewer (`src/main.cpp` generates, compiles, and walks the result), tut13 viewer (scripted world), `WorldIo.RoundTripCsgRoomsWorld`, `Csg.ScriptedRoomsWorldIsSealedAndRoundTrips`, `Csg.GeneratedRoomsWorldIsSealed`, `Csg.RandomRoomsWorldIsSeededAndSealed`, `Csg.RandomRoomsSweepStaysSealed`, and `Csg.RandomRoomsFiveSeedOneHallsStayOnWalls`.
