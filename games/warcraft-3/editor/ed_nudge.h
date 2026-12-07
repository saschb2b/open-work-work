/*
 * ed_nudge.h - World Editor's Edit > Nudge Selection (ed_nudge.c, docs/editor/nudge.md): the selected doodad or unit
 * moved, turned or scaled one step from the number pad or the Edit menu, each step one undoable edit. ed_we.c loads
 * its texts, ed_ui.c shows its rows in the Edit menu and hands it the keys.
 */
#ifndef ed_nudge_h
#define ed_nudge_h

#include "ed_local.h"

/* The nudges in World Editor's order (WorldEditStrings.txt's WESTRING_MENU_NUDGE_*): the eight moves, the two turns,
 * the scales on every axis, on x and y, on z. */
typedef enum {
    NUDGE_MOVE_L, NUDGE_MOVE_R, NUDGE_MOVE_U, NUDGE_MOVE_D, NUDGE_MOVE_LU, NUDGE_MOVE_LD, NUDGE_MOVE_RU, NUDGE_MOVE_RD,
    NUDGE_ROTATE_L, NUDGE_ROTATE_R, NUDGE_SCALE_U, NUDGE_SCALE_D, NUDGE_SCALE_UXY, NUDGE_SCALE_DXY, NUDGE_SCALE_UZ,
    NUDGE_SCALE_DZ, ED_NUDGES
} edNudge_t;

#define ED_NUDGE_ROWS (ED_NUDGES + 1) // Edit menu rows: the heading WESTRING_MENU_NUDGE and a row for each nudge

void Ed_LoadNudge(stbIniCache_t const *strings);
/* Whether a doodad or unit is selected: what a nudge acts on. */
bool Ed_NudgeCan(void);
/* One step on the selection, as one edit; false, nothing changed, when nothing is selected or the step would leave
 * the map or the object's scale range. */
bool Ed_Nudge(edNudge_t nudge);
/* The Edit menu's rows. */
void Ed_NudgeMenu(void);
/* A key press: true when it was a nudge's key (and the selection, if any, took the step). */
bool Ed_NudgeShortcut(SDL_Event const *event);

#endif
