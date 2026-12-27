# tmp youtube: 09 PVS calculator

Temporary video plan. Not part of the lesson docs.

## New concept

The real PVS: recursive portal visibility that clips each target portal to the anti-penumbra and tightens as it goes. Each leaf's set is the union of its portals' actual bits, compressed with RLE, and the renderer draws with it. Frame cost now depends on what can be seen, not on level size.

## On screen

- The four-room hub world, drawn with the real PVS for the camera leaf
- **pvs** panel readouts: `PVS draws N of M leaves`, `PVS compile: N s  portals N/N`, `PVS size: N raw bytes, N RLE bytes`, `PVS pairs: N of N (all-ones would be N)`
- **Debug one-way portal** and **Draw that portal's possible leaves**, with `(actual)` marks in the possible list
- **Color by leaf**, **Lock render set (L)**
- **Aux view** with **Hidden leaves**, **Camera frustum**

## Shot list

1. Start `.\build\Release\tut09_pvs_calculator.exe`. Stand in one room of the hub, **Color by leaf** on.
2. Read `PVS draws N of M leaves` and `PVS pairs: N of N (all-ones would be N)`. Point out the drop versus all-ones.
3. Read `PVS compile` time and `PVS size` raw versus RLE bytes.
4. Open **View > Aux view**, tick **Hidden leaves**, and orbit outside. The rooms the camera leaf cannot see are filled in the hidden color.
5. Walk through the hub doorway into another room. The drawn set and hidden leaves change with the camera leaf.
6. Press **L** to lock the PVS set from this leaf, walk into another room, and show the set staying put. Press **L** again.
7. Use **Debug one-way portal** and **Draw that portal's possible leaves**; compare entries with and without `(actual)`.
8. On a long compile, Esc can cancel (progress callback). Only show this if a compile is slow enough to see.
9. Repeat the room and hidden-leaves shots in `tut09_pvs_calculator.html`; counts should match native.

## New compared with 08

Lesson 08 had the scaffolding and an unclipped flood. This lesson clips through the anti-penumbra, so the drawn set drops sharply, and it adds compile time, PVS size, and pair counts.

## Setup

- Native: `.\build\Release\tut09_pvs_calculator.exe`
- WASM: `http://localhost:8000/tut09_pvs_calculator.html`
- World: the four-room hub
- Native `tut09_pvs_calculator.ini` next to the exe remembers checkboxes.

## Could confuse viewers

- The PVS is about what could be seen from anywhere in the leaf, not what is on screen. Frustum culling is lesson 10.
- The PVS is conservative: it may include leaves that turn out not to be visible, but must never drop a visible one.
- Aux view shows the main camera's draw set, not what the Aux camera sees.
