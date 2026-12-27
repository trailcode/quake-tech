# `world/io` (`quake-tech-lib/include/world/io.h`, `quake-tech-lib/src/world_io.cpp`; lesson 10 keeps `world_io.*`)

Little-endian versioned binary for a compiled leaf tree plus RLE PVS. Lesson: [10-culling-io-validation.md](../../docs/tutorials/10-culling-io-validation.md). CPU-only; tests in `tests/world_io_test.cpp` (suite `WorldIo`).

## File layout (version 1)

Magic `PVSW` (bytes `P V S W`), then `version = 1`, counts, root child, stats, planes, nodes, leaves (including AABBs and `pvs_row`), polygons (color, used flag, vertices), RLE offsets, concatenated lesson-05 PVS rows.

Load never asserts on file bytes: truncated, huge, or inconsistent data returns `false` and an error string (`"world file: ..."`).

## API

| Member                                 | Purpose                                            |
| -------------------------------------- | -------------------------------------------------- |
| `save_world(world, bytes, error)`      | Encode `Compiled_world` (leaf tree + `Pvs_set`)    |
| `load_world(data, size, world, error)` | Decode; validates counts and indices               |
| `save_world_file` / `load_world_file`  | Same, through a path (native filesystem / WASM FS) |

## Used by

`src/main.cpp` / `tutNN.cpp` File menu and the Compiled world file panel. WASM preloads `data/test_world.pvsb` as `/worlds/test_world.pvsb`. Native tests also write that fixture next to the tutorial sources.
