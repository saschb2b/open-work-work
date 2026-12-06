- **Editor: painting terrain on a large map is as smooth as on a small one.** A brush stroke on a 256x256 map ran at
  6 to 12 frames a second (80 to 150 ms a frame); it now keeps the editor's normal frame rate, because each
  application redraws only the ground it touched ([docs/editor/terrain.md](docs/editor/terrain.md#stroke-cost)).
  A held Raise or Lower now also acts its ten times a second on large maps.
