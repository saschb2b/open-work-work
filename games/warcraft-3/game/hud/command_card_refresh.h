#ifndef WC3_COMMAND_CARD_REFRESH_H
#define WC3_COMMAND_CARD_REFRESH_H

#include "g_local.h"

void UI_TrackCommandMana(gameClient_t const *client, edict_t const *unit, gameCommandButton_t const *buttons, uint8_t count);
void G_UpdateClientCommandCards(void);

#endif
