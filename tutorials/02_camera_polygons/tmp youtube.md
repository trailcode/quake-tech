# tmp youtube: 02 Camera and polygon viewer

Temporary video plan. Not part of the lesson docs.

## New concept

A depth-tested 3D viewer: convex polygons, a Z-up camera, back-face culling, and a fly camera. This is the tool used to inspect everything the later lessons build.

## On screen

- The two-room test world (rooms A and B joined by a doorway), flat colored per polygon
- **pvs** panel: camera position and yaw / pitch, **Camera mode** (Earth / FPV), **Fly speed (m/s)**, **Back-face culling**, **Edges (wireframe)**, **Headlamp (light at the camera)** with radius / intensity / ambient, **Grid** with spacing, polygon and triangle counts
- The crosshair while the mouse is captured

## Shot list

1. Start `.\build\Release\tut02_camera_polygons.exe`. Show both rooms through the doorway.
2. Free mouse (Earth mode): LMB orbit, RMB pan, wheel or W / S zoom.
3. Double-click (or set **Camera mode** to FPV) to capture the mouse. Show the crosshair. Fly with WASD, hold Shift for speed, press Esc to release.
4. Without capturing the mouse, use the arrow keys: Up / Down move, Left / Right turn, Alt + Left / Right strafes, Page Up / Page Down look, End levels the view.
5. Fly through the doorway and back. Walls keep the right depth order.
6. Turn **Back-face culling** off: the backs of walls show. Turn it on again.
7. Toggle **Edges (wireframe)**.
8. Toggle **Headlamp** and **Grid**, and move the spacing slider so scale is easy to read.
9. Resize the window.
10. Repeat the FPV and doorway shots in `tut02_camera_polygons.html`.

## New compared with 01

Lesson 01 drew one flat triangle. This lesson adds depth, a real camera, polygons with winding, and lighting and grid shading. Depth and back-face culling can now be seen working.

## Setup

- Native: `.\build\Release\tut02_camera_polygons.exe`
- WASM: `http://localhost:8000/tut02_camera_polygons.html`
- World: the hardcoded two-room doorway world

## Could confuse viewers

- Mouse right turns right only if the yaw sign is correct. Show it briefly.
- A wall missing from one side is a winding problem, not a depth problem. If it happens on camera, say that.
- `build-em` has no `tut02_camera_polygons.html` right now, so build it before the browser shot.
