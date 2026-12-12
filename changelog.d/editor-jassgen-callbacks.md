- **The editor writes the script of maps with For Each and filter triggers.** Triggers that pick every player or
  unit, filter them, join conditions or run loops are written into `war3map.j` as World Editor 1.29.2 writes them, so
  such a map's script follows its changed triggers instead of keeping the old one
  ([the nested functions](docs/editor/trigger-callbacks.md)).
