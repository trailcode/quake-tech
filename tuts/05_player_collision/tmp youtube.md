# tmp youtube: 05 Player collision

Temporary video plan. Not part of the lesson docs.

## New concept

The camera is a standing body, not a point. The node tree tests that box against solid space. FPV slides along walls, and entering FPV lifts or shifts the body if Earth left it overlapping.

## On screen

- **Camera** pane: **Collide with walls**
- Green standing AABB in **Aux view**
- The two-room test world with doorway, yawed pillars, and the X walls

## Shot list

1. Start `.\build\Release\tut05_player_collision.exe`. Open **View > Aux view** and show the green standing box through a wall.
2. Enter FPV with **Collide with walls** on. Fly into a wall and slide along it.
3. Walk through the doorway into the other room.
4. Fly into a yawed pillar and an X wall: the body stops.
5. Press Esc, zoom close to the floor or a wall, switch back to FPV, and show WASD still moving after the body is lifted or shifted clear.
6. Repeat the wall slide in `tut05_player_collision.html`.

## New compared with 04

Lesson 04 classified points and segments. This lesson tests the standing box and changes the move so the body stays in empty space.

## Setup

- Native: `.\build\Release\tut05_player_collision.exe`
- WASM: `http://localhost:8000/tut05_player_collision.html`
- World: the lesson 04 test world
- Native `tut05_player_collision.ini` next to the exe remembers checkboxes and open panes. Check the defaults before recording.

## Could confuse viewers

- Collision runs only in FPV. Earth orbit can still put the body in a wall.
- Touching a wall is free. A 1 mm overlap is the blocked case.
- Lesson 06 moves the same slide onto the leaf tree.
