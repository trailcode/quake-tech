# TODO

## Tutorials

### Line of sight (dedicated lesson)

Add a future tutorial on **line of sight** as a gameplay-facing topic, not only a BSP debug readout:

- Shooting / hitscan traces (gun firing along the view axis or aim vector)
- Enemy (or target) visibility checks from the player
- Relate BSP segment tests and leaf-tree queries to what designers expect in a shooter

Until that lesson exists, **tutorial viewers omit** the World-pane line-of-sight target and clear/blocked labels. The helpers (`line_of_sight_clear` on node and leaf trees) remain in `quake-tech-lib` and tests.