#include "g_local.h"
#include "race_warning.h"

#define WC3_GOLD_MINE_LOW_GOLD 1500u

static void G_PlayRaceWarning(uint32_t player, cstring_t own_key, cstring_t ally_key, PLAYERALLIANCE ally_flag,
                              bool reciprocal) {
    if (player >= PLAYER_NEUTRAL_AGGRESSIVE) return;
    gameClient_t const *owner = G_GetPlayerClientByNumber(player);
    if (!owner || owner->ps.number != player) return;

    FOR_LOOP(i, game.max_clients) {
        gameClient_t *listener = game.clients + i;
        if (!listener->connected || listener->ps.number >= PLAYER_NEUTRAL_AGGRESSIVE) continue;
        if (listener != owner && (!G_GetPlayerAlliance(&owner->ps, &listener->ps, ally_flag) ||
            (reciprocal && !G_GetPlayerAlliance(&listener->ps, &owner->ps, ally_flag)))) continue;
        cstring_t alias = Theme_PlayerString(listener, listener == owner ? own_key : ally_key, NULL);
        G_PlayUISoundForPlayer(G_GetPlayerEntityByNumber(listener->ps.number), alias);
    }
}

void G_PlayHeroDeathWarning(uint32_t owner) {
    G_PlayRaceWarning(owner, "HeroDiesSound", "AllyHeroDiesSound", ALLIANCE_HELP_RESPONSE, true);
}

void G_PlayMineHarvestWarning(uint32_t owner, uint32_t previous, uint32_t remaining) {
    if (!remaining && previous) {
        G_PlayRaceWarning(owner, "GoldMineCollapseSound", "GoldMineCollapseSound", ALLIANCE_SHARED_ADVANCED_CONTROL, false);
    } else if (previous > WC3_GOLD_MINE_LOW_GOLD && remaining <= WC3_GOLD_MINE_LOW_GOLD) {
        G_PlayRaceWarning(owner, "GoldMineLowSound", "GoldMineLowSound", ALLIANCE_SHARED_ADVANCED_CONTROL, false);
    }
}
