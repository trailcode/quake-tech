#pragma once

// Brush-CSG world generator for the pvs application. Pure CPU.
// Outer solid hull minus room and corridor cavities. Doorways and halls are extra differences
// so wall volume stays solid and portals shrink to the opening.

#include "csg_brush.h"
#include <geom/polygon.h>

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct Csg_world_timings
{
  float       brush_ms{0.0f};
  float       clip_ms{0.0f};
  float       leaf_ms{0.0f};
  float       portal_ms{0.0f};
  float       pvs_ms{0.0f};
  float       validate_ms{0.0f};
  size_t      fragment_count{0};
  size_t      leaf_count{0};
  size_t      portal_count{0};
  size_t      pvs_visible_pairs{0};
  bool        sealed{false};
  std::string validate_message;
};

struct Csg_generated_world
{
  std::vector<qt::Convex_polygon> polygons;
  glm::vec3                   spawn{0.0f};
  glm::vec3                   look_target{0.0f};
  uint32_t                    seed{1};
  int                         room_count{1};
  int                         stair_count{0};   // staircases carved between rooms on different levels
  int                         level_count{1};   // distinct floor levels actually used
};

constexpr int c_csg_rooms_min = 1;
constexpr int c_csg_rooms_max = 100;

// The linear chain (`csg_generate_rooms_world`) is a fixed-size baseline: it clamps to 1..8.
constexpr int c_csg_chain_max = 8;

int csg_rooms_clamp_count(int room_count);

// Knobs for the seeded random world. Lengths are meters. Hall length is the gap between a room and
// its nearest neighbor (what a straight hall has to span); `hall_len_max_m` is a soft cap: placement
// retries to honor it, then falls back to attaching beside an existing room.
struct Csg_gen_params
{
  int      room_count{25};
  uint32_t seed{1};
  float    room_min_m{10.0f};
  float    room_max_m{16.25f};
  float    hall_len_min_m{0.75f};
  float    hall_len_max_m{50.0f};
  float    hall_width_m{2.5f};
  float    room_height_m{6.25f};
  float    hall_height_m{4.875f};

  // 3D depth: rooms sit on up to `levels` floors, `level_rise_m` apart. A hall between rooms on
  // different levels carries a staircase (`step_rise_m` per step, `step_run_m` deep) inside its
  // straight run, so those halls keep at least one staircase length between the rooms.
  // `levels` 1 is the flat world.
  int   levels{4};
  float level_rise_m{3.75f};
  float stair_chance{0.6f};
  float step_rise_m{0.1778f};
  float step_run_m{0.2794f};

  // Ceiling over a staircase: a sloped plane parallel to the stair pitch, a flat roof (the empty space is
  // extended up to the upper landing's ceiling), or one of the two at random per staircase.
  int stair_ceiling{2};
};

constexpr int c_csg_stair_ceiling_sloped = 0;
constexpr int c_csg_stair_ceiling_flat   = 1;
constexpr int c_csg_stair_ceiling_random = 2;

constexpr float c_csg_room_size_lo   = 2.0f;
constexpr float c_csg_room_size_hi   = 50.0f;
constexpr float c_csg_hall_len_lo    = 0.75f;
constexpr float c_csg_hall_len_hi    = 150.0f;
constexpr float c_csg_hall_width_lo  = 0.5f;
constexpr float c_csg_hall_width_hi  = 8.0f;
constexpr float c_csg_room_height_lo = 2.0f;
constexpr float c_csg_room_height_hi = 15.0f;
constexpr int   c_csg_levels_max     = 10;
constexpr float c_csg_level_rise_lo  = 1.0f;
constexpr float c_csg_level_rise_hi  = 10.0f;
constexpr float c_csg_step_rise_lo   = 0.10f;
constexpr float c_csg_step_rise_hi   = 1.00f;
constexpr float c_csg_step_run_lo    = 0.20f;
constexpr float c_csg_step_run_hi    = 2.50f;

// Clamp every field to its legal range and keep min <= max. Idempotent.
Csg_gen_params csg_gen_params_clamp(const Csg_gen_params& params);

// Camera spawn in the first room, looking +X. Last-room look target for the LOS readout.
glm::vec3 csg_rooms_spawn(int room_count);
glm::vec3 csg_rooms_look_target(int room_count);

// Lesson-13 two-room script: hull minus room A, room B, and an explicit doorway.
std::vector<qt::Convex_polygon> csg_scripted_rooms_world();
std::vector<qt::Convex_polygon> csg_scripted_rooms_world(Csg_world_timings& timings);

// Linear chain of rooms joined by doorways. `room_count` is clamped to 1..8.
std::vector<qt::Convex_polygon> csg_generate_rooms_world(int room_count);
std::vector<qt::Convex_polygon> csg_generate_rooms_world(int room_count, Csg_world_timings& timings);

// Seeded random rooms with L-corridors. Same seed and room count rebuild the same world.
// These two overloads build the original compact flat world (`levels` 1, pre-scale sizes); pass `Csg_gen_params` for stairs.
Csg_generated_world csg_generate_random_world(int room_count, uint32_t seed);
Csg_generated_world csg_generate_random_world(int room_count, uint32_t seed, Csg_world_timings& timings);

// Stage name and 0..1 fraction. Empty / default skips reports.
using Csg_progress_fn = std::function<void(const char* stage, float fraction)>;

// Same, with every knob. Parameters are clamped first (`csg_gen_params_clamp`).
// The two-argument timings overload also compiles leaves, portals, and PVS for the validator.
// The progress+timings overload only fills brush/clip timings (the viewer compiles itself).
Csg_generated_world csg_generate_random_world(const Csg_gen_params& params);
Csg_generated_world csg_generate_random_world(const Csg_gen_params& params, const Csg_progress_fn& progress);
Csg_generated_world csg_generate_random_world(const Csg_gen_params& params, Csg_world_timings& timings);
Csg_generated_world csg_generate_random_world(const Csg_gen_params& params, Csg_world_timings& timings,
                                              const Csg_progress_fn& progress);
