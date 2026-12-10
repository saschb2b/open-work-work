- **Fog of War matches Warcraft III 1.29.2 visuals, cliffs, and flying vision, and runs faster.** Flying units now see
  over trees and cliffs, ground units can no longer see uphill onto higher cliffs, explored fog uses Warcraft III's
  cool slate shading with `FogMaskEnable(false)` dark-mask support, and vision borders fade and smooth cleanly without
  blocky 64-unit edges. Span-cached occluded reveals, steady-state delta diffing, and lazy legacy FOW render targets
  cut CPU, network, and VRAM overhead.
