- **A script driving the map editor can choose a palette object by its id and place it facing a given way.**
  `ed_choose hfoo 0` chooses that unit, item or doodad for that player as clicks in the palette would, with no pixel
  to read off a screenshot, and `ed_place x y 270` places it facing 270 degrees in one undoable step, where a new hero
  faced a random way ([choosing by id](docs/editor/choose-by-id.md)).
