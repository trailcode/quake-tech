# `src/doc/plans/`

Open **technical plans** for work that is in the tree but not finished, or that needs a next pass. Not a second architecture overview and not GitHub issue/PR text.

| Kind                         | Where                                                             |
| ---------------------------- | ----------------------------------------------------------------- |
| Current module behavior      | `src/doc/<stem>.md` next to [architecture.md](../architecture.md) |
| Plans (intent, gaps, next)   | This folder (`src/doc/plans/<topic>.md`)                          |
| GitHub issue / PR drafts     | [agents/drafts/](../../../agents/drafts/)                         |

**Agents:** when continuing a planned topic, read the matching plan first, then the module page. Update the plan in the same change when the approach or remaining work shifts. Keep `src/doc/<stem>.md` as the source of truth for what the code does **now**.

## Plans

| Plan                               | Topic                                                           |
| ---------------------------------- | --------------------------------------------------------------- |
| [bsp-pipeline.md](bsp-pipeline.md) | Compile (BSP, portals, PVS, CSG) and render pipeline decisions  |
| [csg-clipper.md](csg-clipper.md)   | CSG boolean rules, coplanar policy, clipper API for lesson 13   |
