- **Redo works in a request from the AI assistant.** Every request the AI assistant sends to the map editor is one
  undo step, and a redo inside one was refused while that step was still open; it now redoes the edit undone before
  it ([One undo step per AI request](docs/editor/ai-batch.md)).
