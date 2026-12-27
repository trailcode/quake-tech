# tmp youtube: 08 PVS theory

Temporary video plan. Not part of the lesson docs.

## New concept

Portal flow and the anti-penumbra: what can be seen from one opening through another. Portals become one-way (one copy per direction), a cheap initial visibility test marks each portal's *possible* leaves, and a flood walks the portal graph without clipping. The result is conservative, not final.

## On screen

- The four-room hub world: each room has one doorway into a central hub, so opposite rooms are occluded
- Clipped portals (cyan fills, white edges, on by default); **Show initial portals** off by default
- **pvs** panel: **Debug one-way portal** slider (-1 = none), **Draw that portal's possible leaves**, and for a chosen portal `Owner leaf N -> neighbor N  possible N ...`, `Possible leaves (N):`, with `(actual)` marks
- Readouts: `Portals: N clipped  (N one-way)  (N initial oversized)`, `PVS draws N of M leaves (lesson 08 flood)`, `Camera leaf portals: N`
- **Aux view** with **Hidden leaves**

## Shot list

1. Start `.\build\Release\tut08_pvs_theory.exe` in the four-room hub. Orbit or use Aux view to show the hub and the four rooms.
2. Read `Portals: N clipped (N one-way) ...`: the one-way count is twice the clipped count.
3. Move **Debug one-way portal** from -1 to a portal. Read its owner leaf, neighbor leaf, and possible count.
4. Read the `Possible leaves` list and which ones are marked `(actual)`.
5. Tick **Draw that portal's possible leaves**: the drawn set becomes that portal's possible leaves. Step the slider through a few portals.
6. Untick it to return to the camera leaf's flood set.
7. Stand in one room and read `PVS draws N of M leaves (lesson 08 flood)`. Compare with the placeholder "all" from lesson 07.
8. Open **View > Aux view**, tick **Hidden leaves**, and orbit outside to see which leaves the flood set leaves out.
9. Explain the anti-penumbra on a diagram or paper: planes through a source portal edge and a target portal vertex bound what can be seen through both openings.
10. Repeat the possible-leaves shot in `tut08_pvs_theory.html`.

## New compared with 07

Lesson 07 produced clipped, two-sided portals and still drew every leaf. This lesson adds one-way portals, possible-visibility bits, and a flood, and the viewer can show one portal's possible leaves.

## Setup

- Native: `.\build\Release\tut08_pvs_theory.exe`
- WASM: `http://localhost:8000/tut08_pvs_theory.html`
- World: the four-room hub (`build_four_room_hub_world`)
- Native `tut08_pvs_theory.ini` next to the exe remembers portal and leaf-view checkboxes.

## Could confuse viewers

- Drawing the anti-penumbra planes is not built (it is only a stretch goal). Use a diagram, and do not promise it on screen.
- The lesson 08 flood does not clip, so its set is a conservative superset. Real anti-penumbra clipping comes in lesson 09.
- The **Debug one-way portal** slider does not highlight the chosen portal itself. Say which portal you picked by its owner and neighbor leaves.
