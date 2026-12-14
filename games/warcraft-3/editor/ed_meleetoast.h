/*
 * ed_meleetoast.h - telling the user that an edit ended the melee map (ed_meleetoast.c, docs/editor/melee-toast.md):
 * a toast with What changes? and Undo, the What changes? dialog (DLG_MELEE) that lists every reason and what the game
 * does differently, and the Inspector's "Melee Map: No, because ..." line. ed_melee.c raises it, ed_ui.c and
 * ed_inspector.c draw it.
 */
#ifndef ed_meleetoast_h
#define ed_meleetoast_h

#include "ed_local.h"

#define ED_MELEE_WHAT "What changes?"
#define ED_MELEE_BECAUSE "because"
#define ED_MELEE_MORE "and %u more"
/* What the game does with a map that is no melee map (docs/editor/melee.md): G_MapGameDataSet, GameSetup_GroupsByForce. */
#define ED_MELEE_DATA "The game plays it with the Custom game data instead of the Melee data, while Map Properties keeps the Default game data set."
#define ED_MELEE_FORCES "The lobby lists its players under the map's forces and keeps the map's teams: players no longer pick their own."

/* The edit just made (the last of the history, at the map's current revision) ended the melee map for reason, the
 * first of World Editor's reasons that holds: the toast says so with the warning, What changes? and Undo. */
void Ed_MeleeEnded(cstring_t reason);
/* Each frame: the toast goes once the map moved on from that edit (another edit, its Undo, another map), as its Undo
 * would then take back something else. */
void Ed_MeleeFrame(void);
/* DLG_MELEE: World Editor's warning (or the status bar's "Melee Map: No" once the edit is not the last), every
 * reason, what the game does differently, OK, and Undo while the last edit is the one that ended it. */
void Ed_MeleeWhyFrame(void);
/* The Inspector's Map Overview row: "Melee Map: Yes", or "No, because" the first reason, with What changes?. */
void Ed_MeleeInspect(struct nk_context *nk);

#endif
