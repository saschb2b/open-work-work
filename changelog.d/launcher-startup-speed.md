- **Faster launcher startup.** Opens the launcher window directly at its final size with no initial resize flash,
  loads only the active edition's skin assets once, defers game controller and audio device initialization until after
  the first frame presents, compiles unused in-game shaders lazily, and bakes TrueType glyph atlases lazily at their
  estimated size on the first pass.
