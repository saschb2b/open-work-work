- **The map editor keeps a backup of the map on every save.** Before Save or Save As replaces a map file, the file
  as it was is copied beside it as `<name>.bak`, so a save that went wrong costs one save and not the map; World
  Editor 1.29.2 keeps none. `ed_backup 0` turns it off ([a backup on every save](docs/editor/backup.md)).
