#ifndef G_MINIMAP_MARKERS_H
#define G_MINIMAP_MARKERS_H

/* What every player knows of the map from the start: its gold mines, neutral buildings and creep camps, drawn on the
 * minimap wherever they are. docs/games/warcraft-3/minimap-markers.md, "Strategic markers". */

#include "g_local.h"
#include "games/warcraft-3/common/minimap.h"

void G_MinimapMarkersReset(void);
void G_RunMinimapMarkers(void);
void G_StampInitialCreepCamps(void); /* G_StartScripts, as main() returns */
void G_MinimapMarkersUnitRemoved(edict_t const *ent); /* G_FreeEdict, before the unit goes */
wc3MinimapContact_t G_MinimapMarkerContact(edict_t const *ent);
bool G_MinimapMarkerTint(edict_t const *ent, color32_t *out);
bool G_SnapshotCanSeeEntity(uint32_t player, edict_t const *ent);
void G_SetCreepCampMarkersShown(int32_t player, bool shown); /* player < 0: every player */
bool G_CreepCampMarkersShown(uint32_t player);

#endif
