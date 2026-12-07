/*
 * ed_ghost.h - whether the chosen object can go where the pointer is (ed_ghost.c, docs/editor/placement-ghost.md).
 * ed_view.c refuses the click and draws the footprint, ed_models.c tints the preview model.
 */
#ifndef ed_ghost_h
#define ed_ghost_h

#include "ed_local.h"

/* Read the hint a refused ghost shows from the editor's own strings (ed_we.c, with World Editor's data). */
void Ed_LoadGhost(void);
/* Whether the placement a click at the pointer would make is refused: false while nothing is chosen, the pointer is
 * off the map or the map's pathing is kept as read. */
bool Ed_PlacingBlocked(void);
/* The preview model's tint while its placement is refused; ent is left as it is otherwise. */
void Ed_GhostTint(renderEntity_t *ent);
/* The refused placement's footprint on the ground, the cells in its way marked. */
void Ed_DrawGhost(struct nk_command_buffer *out);

#endif
