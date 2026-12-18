#ifndef rally_click_h
#define rally_click_h

#include "g_local.h"

/* Issues a player's Smart widget click. An accepted widget order sets the indicator flag. */
bool G_IssueSmartWidgetClick(edict_t *unit, edict_t *widget, bool queued, uint32_t player, bool *targeted);
/* True while the client's command target mode belongs to CmdRally / ARal (minimap clicks set rally). */
bool G_RallyTargetModeActive(gameClient_t const *client);

#endif
