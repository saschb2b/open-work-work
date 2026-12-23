/*
 * selection_focus.c -- which of the selected units is the active one as units join and leave (#3330).
 *
 * Measured in 1.29.2 with tools/parity/probes/input-ally-panel.j, stages s20 to s25: a unit that joins alone, by
 * SelectUnit or a Shift-click, leaves the active one active, though it may stand before it in the panel. Ours went to the
 * panel's first with every change, so a Hero selected after a Footman took his card and his portrait. A box, also one with
 * Shift, makes the panel's first active, and so does the active one's leaving.
 * See docs/games/warcraft-3/selection-and-control.md, "Focused Unit In A Multi-Selection".
 */
#include "player/selection_focus.h"

/* After the unit joined or left the selection of the machine acting. Of one type the lowest handle acts for all (casts a
 * Unique Cast spell, shows its card), whatever the order of selection (measured, #743); our handles are edict numbers. A
 * click in the panel still picks one exact unit (G_FocusSelectedUnit) until the selection grows. */
void G_FocusAddedUnit(gameClient_t *client, edict_t *ent) {
    edict_t const *active = G_GetMainSelectedUnit(client);
    if (active && active->class_id == ent->class_id && active->s.number > ent->s.number) G_FocusSelectedUnit(client, ent);
}

/* After a click, a box or a shortcut made the selection anew. `kept` was active before and `added` is the one unit a
 * Shift-click hit; both NULL for every other way. Returns the panel's first, NULL when nothing is selected. */
edict_t *G_FocusNewSelection(gameClient_t *client, edict_t *kept, edict_t *added) {
    edict_t *first[1];
    if (!G_GetOrderedSelectedUnits(client, first, 1)) return NULL;
    if (kept && G_FocusSelectedUnit(client, kept)) G_FocusAddedUnit(client, added);
    else G_FocusSelectedUnit(client, first[0]);
    return first[0];
}
