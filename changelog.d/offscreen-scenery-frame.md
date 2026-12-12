- **Scenery at the edge of the view no longer shows geometry its animation hides.** Doodads the server counted as off
  screen, such as huts in the top corners of the view or under a zoomed-out camera, were sent an animation time
  outside every animation and drew their portrait or death geometry, like the fishing-village huts' backdrop quad.
  They now keep the last frame they were shown with.
