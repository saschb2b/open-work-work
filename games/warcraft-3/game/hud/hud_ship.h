#ifndef HUD_SHIP_H
#define HUD_SHIP_H

#include "hud_local.h"

bool HUD_IsTransportShip(edict_t const *unit);
void HUD_ShipSocket(uiFrame_t *frame, uint32_t slot);
void HUD_ShipPassenger(uiFrame_t *button, edict_t const *unit, uint32_t slot);
bool HUD_ShipHealthChanged(gameClient_t *viewer, edict_t *unit);

#endif
