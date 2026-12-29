# Tutorial demos

Presenter notes for the tutorial viewers. Lessons themselves stay in the numbered files. Use this page when showing a running exe, not when implementing a lesson.

Native run (from the repo root, after a Release build):

```powershell
.\build\Release\quake-tech.exe
```

The application generates a seeded random rooms world (**Rooms**, **Seed**, **Generate CSG world**, **New seed**) and walks it with the lesson 11 cull path. Generate compiles the leaf tree, portals, and PVS; the lesson 04 node oracle waits until **Build node oracle**, BSP tree Node geom, or painter's-order draw. Lesson 13 is the scripted two-room snapshot (`tut13_csg_brushes`). Lesson 12 is the flat CSG fixture view.

WASM: serve `build-em` and open the matching `tutNN_*.html` on localhost. Counts and toggles should match native for the same camera pose.

## Shared viewer setup

From lesson 02 onward:

- Free mouse: LMB orbit, RMB pan, wheel or W/S zoom. Double-click or **Camera mode** for FPV. Esc frees the mouse.
- **View** menu: **Aux view**, **BSP tree**, **BSP tree options**, **Annotation colors**, and **Node BSP** in lessons 04-11 and 13. Lessons 06+ also have **Leaf BSP**. Lessons 12-13 and the app have **CSG**. Lesson 12 is the flat CSG view and does not have the BSP panes.
- From lesson 04, native `<exe>.ini` next to the exe remembers checkboxes, including tut10+ **Portal frustum cull**. Each of those viewers and the app keep their own file.

Turn **Color by leaf** on when a demo is about which leaves draw. Open **Aux view** when the point is what the main camera is drawing, seen from outside.

## Lesson beats (short)

| Lesson | Show this                                                               | Do not claim                                         |
| ------ | ----------------------------------------------------------------------- | ---------------------------------------------------- |
| 02     | Depth, back-face cull, headlamp, grid; FPV through the two-room world   | BSP order or visibility                              |
| 03     | Plane cut debug view; pieces tinted by side                             | A compiled tree                                      |
| 04     | Painter order with depth off; BSP tree hover/pin; Aux camera frustum    | Leaf PVS                                             |
| 05     | Standing box in Aux; FPV slide; unstick after Earth overlap             | Leaf compiler                                        |
| 06     | Leaf view, Color by leaf, L lock render set; RLE tests                  | Portal clipping                                      |
| 07     | Camera leaf id; initial portal sheets; placeholder PVS draws every leaf | Real visibility                                      |
| 08     | Clipped doorway-sized portals; per-leaf portal counts                   | PVS flood                                            |
| 09-10  | Four-room hub; PVS leaf count drops versus all-ones; Aux shows that set | Frustum culling (that is lesson 11)                  |
| 11     | PVS then frustum counts; save/load; Aux frustum and Active portals      | That portal frustum cull is a full portal-chain clip |
| 12     | Flat floor; Object A/B shapes and CSG ops                               | A hub, PVS, or the lesson-13 tree clipper            |

## Tut11: PVS and leaf AABB frustum

1. Start in the west room of the four-room hub, looking toward the hub doorway.
2. Read **Cull: PVS / frustum / portal / drawn**. With **Portal frustum cull** off, portal equals frustum, and drawn equals that count.
3. Turn the camera so a room's AABB leaves the view. Frustum and drawn drop. Aux view should lose those leaves too.
4. **Aux view** **Camera frustum**: blue additive volume plus thin green edges. **Annotation colors** sets fill, wireframe, and alpha. Aux only.
5. **Aux view** **Active portals**: transparent blue openings of leaves in the current draw set, screen-space white edges. Turning away from a doorway drops that portal if both connecting leaves leave the draw set.
6. **Aux view** **Hidden leaves**: culled leaves fill in one shared transparent blue. Color and **Alpha** are in that pane. **Hidden leaf outlines** (default off) draws screen-space edges (default 2 px) with a separate color. Turning the camera so a room leaves the draw set should paint that room as hidden. Zooming the Aux view far out should keep the rooms on screen (near/far follow the world).
7. Leave **Portal frustum cull** off. Every active opening stays blue/white, including a camera-leaf doorway that is off-screen.

Active portals are not "portals that intersect the frustum." A portal is active when at least one connecting leaf is drawn. A doorway of the camera leaf can stay highlighted even when that doorway is off-screen.

## Tut11: Portal frustum cull

The checkbox is in **Portals & PVS**. It appears only while the leaf view is on. Default off. **Draw the leaf tree** and **Sort leaves back-to-front** live in **Leaf BSP**.

A neighbor leaf is visible only through one of its portals. After PVS and leaf AABB, the checkbox drops a leaf whose portals all miss the view cone. The camera leaf stays even when every doorway is off-screen.

The portal test clips against left, right, bottom, top, and far. It **skips the near plane**. A doorway closer than `near_m` (0.05 m) can still show neighbor walls past near; counting that portal as a miss would hide a visible room. Leaf AABB tests still use near.

The filter is not a portal-chain clip. A portal can meet the view cone while sitting behind a wall, so a leaf can stay drawn even when you cannot see it. That is leftover overdraw.

### How to demonstrate

1. Tut11, leaf view on, **Color by leaf** on, **Aux view** on, **Active portals** on.
2. Leave **Portal frustum cull** off. Note frustum and drawn counts while looking along a side wall so a neighbor AABB still clips the frustum but the connecting doorway is off-screen. Active portals stay one color (blue fill, white edges), including that off-screen doorway if its leaf is still drawn.
3. Turn the checkbox on. The neighbor color should drop if every portal of that leaf misses the view cone. Portal and drawn counts fall below frustum. Aux **Active portals** loses openings that belonged only to the dropped leaf.
4. Face a blank wall. The camera leaf must still draw. Its off-screen doorways stay active and turn orange/amber because they miss the view cone. A doorway that still meets the cone stays blue/white.
5. Turn toward the doorway. The neighbor returns if PVS and leaf AABB still keep it. The opening you look through should switch back to blue/white.
6. Walk into that doorway until the opening is closer than the near plane, still looking into the next room. The neighbor must stay drawn, and that close portal still counts as in-cone (near skipped), so it keeps the blue/white annotation.
7. Turn the checkbox off. Counts and draw set return to the AABB path, and every remaining active portal returns to blue/white.

### What success looks like

- Off: same draw set as PVS plus leaf AABB. Active portals are one color.
- On: camera leaf stays; some AABB-kept neighbors can drop; looking at their doorway restores them.
- On: in-cone active portals stay blue/white; active portals that miss the cone (often camera-leaf doorways behind you) are orange/amber.
- On, nose against a portal: the neighbor room stays visible, and that close opening stays in-cone colors.

## Tut12: CSG fixtures

The window is a flat floor and the CSG solid. Fixture controls are in the **CSG** pane. Default: box A, box B, corner placement, union. There is no hub, BSP tree, portal overlay, or PVS readout.

1. Start the tut12 exe. Fragment, volume, and area counts appear. The solid sits on the floor (A blue, B orange, flipped walls magenta).
2. Change **Object A** / **Object B** among Box, Sphere, Cone, Tetrahedron, and Cylinder.
3. Switch **CSG operation** to Intersection, then Difference.
4. Switch **Placement** among Corner overlap, Aligned overlap, and Touching.

## Tut13: Brushes and tree clipper

The window is the compiled CSG rooms world on the lesson 11 walk path. Start in room A looking through the doorway. The **CSG** pane shows brush/clip timings and sealed status. **Rebuild CSG world** regenerates the level.

1. Start the tut13 exe. Walk through the doorway into room B. PVS / frustum counts should change as you turn.
2. Click **Rebuild CSG world**. Timings and sealed status refresh; the view stays walkable.
3. Use File save/load and **Portal frustum cull** as in tut11.
