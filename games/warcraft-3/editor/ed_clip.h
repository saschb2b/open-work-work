/*
 * ed_clip.h - cut, copy and paste of placed doodads and units (ed_clip.c, docs/editor/clipboard.md). ed_ui.c's Edit
 * menu and toolbar run the commands, Escape ends a pasting and the status bar names it; ed_view.c hands a left press
 * on the map to the pasting first and draws its outlines; ed_doc.c empties the clipboard with the map.
 */
#ifndef ed_clip_h
#define ed_clip_h

#include "ed_local.h"

#define ED_CLIP_GHOSTS 256 // outlines one frame draws of what the pointer carries, 16 vertices each: with ED_SEL_BOXES,
                           // ED_MAX_MARKERS and ED_MAX_PATH_RUNS inside ED_GL_VERTICES; a paste puts down all of them

/* the Edit menu's commands and whether each can run */
bool Ed_CanCopy(void);
bool Ed_CanPaste(void);
void Ed_CmdCut(void);
void Ed_CmdCopy(void);
void Ed_CmdPaste(void);
/* World Editor's Mirror Paste Horizontally, Vertically, Rotate Paste 90 CW and CCW: what the clipboard holds mirrored
 * or turned about its main object, and the pointer carrying it */
void Ed_CmdPasteFlipH(void);
void Ed_CmdPasteFlipV(void);
void Ed_CmdPasteRotCW(void);
void Ed_CmdPasteRotCCW(void);

/* the objects on the clipboard; whether the pointer carries them (a paste waits for its click) */
uint32_t Ed_ClipCount(void);
bool Ed_ClipPasting(void);
void Ed_ClipCancel(void);
/* the map closes: the clipboard's records are of its file version */
void Ed_ClipClose(void);

/* ed_view.c: a press on the map, true when the pasting took it; the outlines where a click would put the objects */
bool Ed_ClipPress(SDL_Event const *e);
void Ed_DrawPasting(struct nk_command_buffer *out);

#endif
