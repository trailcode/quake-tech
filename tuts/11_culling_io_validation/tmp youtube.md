# tmp youtube: 11 Culling, save/load, and validation

Temporary video plan. Not part of the lesson docs.

## New concept

The PVS says what could be seen from a leaf; the view frustum says what is on screen. Leaves are drawn only if they are in the PVS and their AABB meets the frustum, with an optional portal frustum cull. The compiled world can be saved and loaded, and levels are checked for sealed and legal geometry.

## On screen

- The four-room hub world
- **pvs** panel: `Cull: PVS N  frustum N  portal N  drawn N`, **Portal frustum cull** (off by default, only while the leaf view is on), **Sort leaves back-to-front (translucent)**, **Save world** / **Load world** buttons, **Compiled world file** status, `Validate: sealed and legal`
- **File** menu: **Save world**, **Load world**
- **Aux view**: **Camera frustum**, **Active portals** with **Edge px**, **Hidden leaves** with **Alpha**
- **Annotation colors** (View menu) includes active portal edge and miss colors

## Shot list

1. Start `.\build\Release\tut11_culling_io_validation.exe` in the west room of the hub, looking toward the hub doorway.
2. Read `Cull: PVS / frustum / portal / drawn`. With **Portal frustum cull** off, portal equals frustum and drawn equals that.
3. Turn the camera so a room's AABB leaves the view: frustum and drawn drop.
4. Open **View > Aux view**. **Camera frustum** shows the main camera's clip volume; **Hidden leaves** paints rooms that left the draw set; **Active portals** shows openings of drawn leaves.
5. Leave **Portal frustum cull** off and look along a side wall so a neighbor AABB still meets the frustum but its doorway is off-screen.
6. Turn **Portal frustum cull** on: that neighbor drops, and portal and drawn fall below frustum.
7. Face a blank wall: the camera leaf still draws. Its off-screen doorways stay active and turn orange/amber.
8. Turn toward the doorway: the neighbor returns, and the opening turns back to blue/white.
9. Walk into the doorway until the opening is closer than the near plane: the neighbor stays drawn (near plane skipped).
10. Turn the checkbox off.
11. **File > Save world**, then **File > Load world**. Show the status line and that the view is the same.
12. Repeat the cull counts in `tut11_culling_io_validation.html`; counts should match for the same pose.

## New compared with 09

Lesson 10 drew the whole PVS set of the camera leaf. This lesson also drops leaves outside the view frustum (and optionally leaves seen only through off-screen portals), and adds save/load and validation.

## Setup

- Native: `.\build\Release\tut11_culling_io_validation.exe`
- WASM: `http://localhost:8000/tut11_culling_io_validation.html`; the bundled world is preloaded as `/worlds/test_world.pvsb`
- World: the four-room hub; native save/load uses `test_world.pvsb` next to the exe
- Native `tut11_culling_io_validation.ini` next to the exe remembers **Portal frustum cull** and other checkboxes. Start with it off.

## Could confuse viewers

- Active portals are not "portals inside the frustum". A portal is active when at least one connecting leaf is drawn.
- Portal frustum cull is not a portal-chain clip: a portal behind a wall can still count if it meets the view cone, so some overdraw remains.
- The unsealed-level check is shown by the test `Validate.OpenBoxIsUnsealedAndNamesAPoint`; the viewer has no control to load a bad level, so show the test output if you want that on camera.
