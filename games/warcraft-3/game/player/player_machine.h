#ifndef PLAYER_MACHINE_H
#define PLAYER_MACHINE_H

#include "g_local.h"

/* Whether a person took the slot, and whether they are still at their machine (player/g_player_machine.c). */
bool G_SlotHasPerson(mapPlayer_t const *player);
bool G_PlayerHasMachine(uint32_t number);

#endif
