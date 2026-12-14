/*
 * ed_assets.h - the open map's files read before the game data (ed_assets.c, docs/editor/imported-assets.md): an
 * imported model, texture or sound draws and plays in the editor as the game would read it from the map, at once
 * after an import, a change of its path, a delete, an undo or a redo. ed_main.c sets the overlay up, ed_doc.c and
 * ed_tabs.c hand it a map's open and close, ed_filecmd.c every edit of whole files.
 */
#ifndef ed_assets_h
#define ed_assets_h

#include "ed_local.h"

void Ed_AssetsInit(void);
void Ed_AssetsShutdown(void);
/* The open map comes in front (before the renderer registers it) or goes: what was cached under its files' names,
 * from the game data or from the map before, is let go. */
void Ed_AssetsOpen(void);
void Ed_AssetsClose(void);
/* A file of the map joined, changed or left: what was cached under its name is let go and the placements' models are
 * resolved again, so the next frame draws the file as it now is, or the game data's or InvalidModel without it. */
void Ed_AssetChanged(cstring_t name);

#endif
