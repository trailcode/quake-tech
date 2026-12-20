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
| `csg_rooms_clamp_count`             | Clamp room count to 1..8                                                  |
| `csg_rooms_spawn` / `look_target`   | Linear-chain first-room spawn and last-room LOS target                    |

Same `n` and seed rebuild the same random world. Rooms snap to 0.25 m, keep a 0.75 m gap, and connect to the nearest earlier room with a 1 m hall. A hall meets each room with a full-width doorway on one wall, uses a straight run when the rooms face each other, and otherwise takes an L or Z route that stays out of the other rooms.

## Used by

App viewer (`src/main.cpp` generates, compiles, and walks the result), tut13 viewer (scripted world), `WorldIo.RoundTripCsgRoomsWorld`, `Csg.ScriptedRoomsWorldIsSealedAndRoundTrips`, `Csg.GeneratedRoomsWorldIsSealed`, `Csg.RandomRoomsWorldIsSeededAndSealed`, `Csg.RandomRoomsSweepStaysSealed`, and `Csg.RandomRoomsFiveSeedOneHallsStayOnWalls`.
