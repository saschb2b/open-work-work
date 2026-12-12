- **The editor's AI bridge refuses a cliff type the map's tileset lacks.** `ed_terrain ... cliff <layer> <cliff>` and
  `water <depth> <cliff>` now answer an error and change nothing, instead of reporting success while keeping the old
  cliff type.
