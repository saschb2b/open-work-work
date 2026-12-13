/*
 * ed_playlog.h - the Play tab of the bottom dock (ed_playlog.c, docs/editor/test-map-options.md): the test game's
 * log as Test Map started it, read from the process's stdout and stderr (editorImport_t.GameLog), as UE5's Output Log
 * follows Play in Editor. JASS errors are marked, the map script's DisplayText lines shown as its texts, and a line
 * that names a trigger's function opens that trigger in the Trigger Editor.
 */
#ifndef ed_playlog_h
#define ed_playlog_h

#include "editor/edp.h"

#define ED_PLAY_MAX 256   // lines the tab keeps; the oldest goes first, as the Console drops its
#define ED_PLAY_LINE 240  // bytes; one line as the tab keeps it, a longer one cut there
#define ED_PLAY_READ 4096 // bytes; one read of the game's output
#define ED_PLAY_READS 16  // reads a frame at most: a game that writes faster waits on its pipe, the editor's frame not

/* A test began on map: the tab empties, says so and comes to the front. */
void Ed_PlayLogStart(cstring_t map);
/* Each frame: the game's output since the last frame, line by line, into the tab; once it ends, a last line says so. */
void Ed_PlayLogPump(void);
/* The tab, registered in the bottom dock beside the Console and the References (ed_workspace.c). */
void Ed_PlayLogRegister(edpDock_t *dock);

#endif
