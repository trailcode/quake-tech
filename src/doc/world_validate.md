# `world_validate` (`tutorials/11_culling_io_validation/world_validate.*`)

Sealed-level and illegal-geometry checks after a leaf compile. Lesson: [11-culling-io-validation.md](../../docs/tutorials/11-culling-io-validation.md). CPU-only; tests in `tests/world_validate_test.cpp` (suite `Validate`).

## Checks

| Function                     | Rule                                                                                          |
| ---------------------------- | --------------------------------------------------------------------------------------------- |
| `validate_world_sealed`      | Points a short step outside the polygon AABB must be solid. Failure names the empty point     |
| `validate_world_faces`       | Each leaf face: 2 cm in front is empty, 2 cm behind is solid                                  |
| `validate_compiled_world`    | Sealed first, then faces                                                                      |

A leak is empty space that reaches outside the hull. Illegal geometry is a front face that does not bound solid on its back (a thin shelf, an overhang): the compiler cannot decide solid vs empty there.

## Used by

`main.cpp` runs `validate_compiled_world` after each compile or load and prints the message in the panel when it fails.
