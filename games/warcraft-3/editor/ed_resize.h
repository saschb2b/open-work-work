/*
 * ed_resize.h - the map resized (ed_resize.c, docs/editor/map-size.md): what the Map Properties dialog's Size page
 * does with Modify Map Bounds, and with a camera margin on a map whose terrain the editor reads whole. One edit
 * (CMD_RESIZE) of every file that follows the terrain's size. ed_props.c's Size page calls it, ed_doc.c runs its undo
 * and redo.
 */
#ifndef ed_resize_h
#define ed_resize_h

#include "ed_props.h"

/* The files a resize can change, in ed_rs_files' order: the terrain, the properties and their texts, the script,
 * the pathing and shadows, and the four placement files. */
typedef enum {
    RS_W3E, RS_W3I, RS_WTS, RS_J, RS_WPM, RS_SHD, RS_DOO, RS_UNITS, RS_W3R, RS_W3C, RS_COUNT
} edResizeFile_t;

/* CMD_RESIZE: each file's bytes before the resize and after, which undo and redo decode into the document's struct;
 * a file the map lacks, or one the resize left as it was, holds none. The command owns them. */
struct edResize { edBytes_t file[RS_COUNT][2]; };

/* Whether the open map can be resized: every file of it that follows the terrain's size is one the editor reads and
 * the game data holds the tables its pathing and shadows are built from. why names what is missing. */
bool Ed_CanResize(cstring_t *why);
/* The open map's terrain as add tiles more at its left, right, bottom and top make it: its size and corner only, for
 * the camera bounds that follow (W3_CameraBounds); it holds no vertices. */
w3eFile_t Ed_Resized(int32_t const add[4]);
/* w's playable area and camera bounds as its margins leave them on a terrain of e's size and corner (W3_CameraBounds);
 * false when the bounds are out of order, their left at or past their right or their bottom at or past their top:
 * where the Size page's arrows stop, and what ed_bounds refuses. */
bool Ed_CameraInOrder(w3iFile_t *w, w3eFile_t const *e);
/* World Editor's message for a full size it refuses: a side outside [WorldEditMisc]'s MinimumMapSize to
 * MaximumMapSize, or one that is no multiple of the smallest. NULL for a size it takes. */
cstring_t Ed_SizeRefused(int32_t const add[4]);
/* The Size page's OK with other map bounds or camera margins: the dialog's copies of war3map.w3i and war3map.wts go
 * into the document, the terrain is resized by add with the copy's margins and every file follows, war3map.j's World
 * Editor parts are rewritten, and all of it becomes one edit. False, the document as it was and the copies still the
 * dialog's, when World Editor refuses the size (on the status bar) or the resize fails (logged). */
bool Ed_ResizeOK(edCopies_t *w, int32_t const add[4]);
void Ed_ResizeApply(struct edResize const *r, bool forward);
void Ed_ResizeFree(struct edResize *r);

#endif
