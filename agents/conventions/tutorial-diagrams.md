# Tutorial diagrams

Concept figures in `docs/tutorials/` share one look, and each figure has a light file and a dark file so the lesson reads on GitHub's light theme and dark theme.

Lesson header screenshots are a different kind of image. Their capture, size, README, and website rules stay in [user-docs-sync.md](user-docs-sync.md#lesson-screenshots).

## When to add one

Add a diagram when a spatial idea is easy to misread from prose alone: winding, a normal, a split, a portal, a visibility flow. Keep one figure on one idea. Place it in **Concepts**, next to the paragraph it explains.

Lesson 02's `Convex_poly` figure is the reference: `docs/images/02-convex-poly.png` and `docs/images/02-convex-poly-dark.png`.

## Files

| File                            | Role                                               |
| ------------------------------- | -------------------------------------------------- |
| `docs/images/NN-topic.png`      | Light palette. Fallback for every viewer.          |
| `docs/images/NN-topic-dark.png` | Dark palette. Same size, layout, labels, geometry. |

- `NN` is the lesson number. `topic` is a short stem, for example `convex-poly`.
- Both files are opaque RGB PNGs. A transparent PNG that depends on the page color fails on one theme.
- Redraw both files together when the idea changes. Do not recolor only one file.
- Concept diagrams stay in the lesson markdown. They are not `tuts/<folder>/screenshot.png`, not the README Lessons table, and not the website thumbnail.

## Look

Flat schematic. Solid page color, rounded panels, a thin rule, and labels. The geometry is exact. A painterly or generated illustration is the wrong kind of picture for these figures.

Draw with code (Pillow is fine) so both themes stay aligned. A temporary generator goes in `build/agent-scratch/` and is deleted when the figure is done.

Type is Segoe UI. Titles use Segoe UI Semibold.

| Role   | Light     | Dark      | Use                            |
| ------ | --------- | --------- | ------------------------------ |
| Page   | `#f4f1ea` | `#12161d` | Canvas behind the panels       |
| Panel  | `#fffdf8` | `#1b222c` | Figure card                    |
| Rule   | `#d2ccc2` | `#343e4c` | Panel border                   |
| Ink    | `#1e2430` | `#e7edf5` | Titles and primary labels      |
| Muted  | `#5c6570` | `#a7b2c0` | Captions                       |
| Stroke | `#2c4a6e` | `#8eb4d8` | Edges                          |
| Fill   | `#d9e6f2` | `#243447` | Face fill                      |
| Fan B  | `#f3e0c8` | `#3a3228` | Second fan triangle            |
| Fan C  | `#d6e8d6` | `#243830` | Third fan triangle             |
| Accent | `#c45c26` | `#f0a36a` | Vertices and the winding arrow |
| Normal | `#1f7a4d` | `#6dcea0` | Normal mark and its label      |

For plane splits, reuse the same colors as `docs/images/03-split-polygon.png`: Fill for the front side, Fan B for the back side, Normal for the plane, and Accent for the cut edge.

Labels are ASCII. Keep captions inside the panel, clear of the border.

## Embed

GitHub picks the dark file from a `<picture>` element. The light file is the `<img>` fallback.

```html
<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../images/NN-topic-dark.png">
  <img src="../images/NN-topic.png" alt="..." width="W">
</picture>
```

Leave a blank line after `</picture>`. Without it, the HTML block continues and the following Markdown stays unparsed.

`W` is half the PNG pixel width, the same half-size rule as a lesson header screenshot. Write alt text that states the idea the figure shows.

## Check

Open both PNGs. Confirm the labels match, nothing collides with a vertex or a caption, and each theme keeps contrast on its own page color.
