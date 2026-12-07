- **Changing a value in the Object Editor no longer stutters.** Each changed field made the editor load every model
  in the viewport again and rebuild the object tree, two slow frames per value; now only a changed model or name
  does (docs/editor/object-edit-cost.md).
