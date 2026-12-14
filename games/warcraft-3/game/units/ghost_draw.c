#include "g_local.h"
#include "units/ghost_draw.h"

/* 1.29.2 adds these units onto the scene: under them the ground only brightens and their dark texels vanish
 * (measured with ghost-units.j and ghost-two.j, #2177 and #2215). */
bool G_UnitDrawsAdditive(edict_t const *ent) {
    return ent && ent->inuse && (G_UnitIsDissipating(ent) || unit_hasstatusstate(ent, WC3_STATUS_STATE_ETHEREAL));
}
