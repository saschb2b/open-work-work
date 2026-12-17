#ifndef WC3_COMMAND_CARD_REFRESH_H
#define WC3_COMMAND_CARD_REFRESH_H

#include "g_local.h"

bool UI_CommandUsesNight(uint32_t code);
void UI_TrackCommandAvailability(gameClient_t const *client, edict_t const *unit,
                                 gameCommandButton_t const *buttons, uint8_t count);
void G_UpdateClientCommandCards(void);
void G_RefreshCommandCardPreservingMode(edict_t *clent);

#endif
