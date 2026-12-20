# Open work: brushes in the tutorial ladder

## Context

Test world (lesson 02+) now uses solid-backed geometry: empty in front of every face, solid behind. Thick shared wall + doorway tunnel + closed pillars. Door-sized portals work in lesson 08 without waiting for CSG.

## Done

Lessons 12-13: Quake-style brushes and CSG (`csg_brush` / `csg_clip` / `csg_world` in tut13).

## Application

`src/` generates a seeded random rooms world with `csg_generate_random_world` and walks the compiled world (`quake-tech` / `quake-tech.html`).
