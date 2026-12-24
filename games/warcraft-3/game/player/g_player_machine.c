/* Which players are people at a machine of their own. */
#include "player/player_machine.h"

/* A lobby's observer is a person too, though its slot plays nothing: 1.29.2's host beside one chatted "To Allies:" and
 * had the chat dialog, a multiplayer game's (issue #571). */
bool G_SlotHasPerson(mapPlayer_t const *player) {
    return (player->used && player->playerType == kPlayerTypeHuman) || player->lobbyObserver;
}

/* jass_host.PlayerHasMachine. In 1.29.2 each of these machines runs the map's script for itself, until its player leaves
 * the game (docs/games/warcraft-3/jass-local-player.md). */
bool G_PlayerHasMachine(uint32_t number) {
    return level.mapinfo && G_SlotHasPerson(level.mapinfo->players + number) &&
           !G_GetPlayerClientByNumber(number)->jass.left;
}
