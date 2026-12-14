/*
 * ed_status.h - what the status bar says about the pointer, the tool and the selection (ed_status.c,
 * docs/editor/shell.md) and the bar itself. ed_we.c hands it the strings, ed_ui.c calls the bar each frame.
 */
#ifndef ed_status_h
#define ed_status_h

#include "common/stb_slk.h"

#define ED_STATUS_INFO 0.33f // of the window's width; the status bar's part for the line below, a fixed share so
                             // the error beside it does not move as the pointer's numbers change

/* World Editor's words for the line: WESTRING_POINT, _CLIFFLEVEL, _BRUSH and _SELECTION. */
void Ed_LoadStatus(stbIniCache_t const *ini);
/* The line into out: the ground point under the pointer and its vertex's cliff level while the pointer is over the
 * map, the chosen brush or the object a click places, the selected object's name; empty without a map or with none
 * of them. */
void Ed_StatusInfo(char *out, size_t size);
/* The status bar along the window's foot: the line above and the last error left, the map's own line right, each
 * cut to its cell with an ellipsis. */
void Ed_StatusBar(void);

#endif
