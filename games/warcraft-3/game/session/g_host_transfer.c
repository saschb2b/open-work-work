/* g_host_transfer.c - a network game outlives its host (#2936, docs/architecture/host-migration.md). The machine that
 * hosts a game is its server, so the game used to end for everybody with it. Now another player's machine takes it over
 * from a copy of the whole game: the server does that (server/sv_handover.c), and the game says which players may have
 * such a copy, asks for the hand-over when the host's own player leaves, and tells everybody what happens. */
#include "session/g_host_transfer.h"
#include "session/g_player_quit.h"

/* The host's own player leaves a multiplayer game, by Quit Mission or the OK of its score screen: the others play on
 * once another machine has the game (SESSION_LEAVE_GAME). A script's EndGame still ends it for everybody. */
void G_RequestLeaveGame(cstring_t menu) {
    if (G_ScoreTransitionOwnsExit()) return;
    G_ResetDifficultyTransition();
    gi.RequestSession(SESSION_LEAVE_GAME, menu);
}

/* Whether the machine that plays ent may hold a copy of the running game and go on with it. The copy is the whole
 * world, fog or not, so Host Keeps Saves (#2209) forbids it as it forbids a guest's save. An observer or a player who
 * is out of the game leaves whenever they like, and would take the game with them. */
bool G_CanHost(edict_t *ent) {
    gameClient_t const *client = ent->client;
    return client && !G_IsSinglePlayer() && !G_ScoreTransitionOwnsExit() &&
           !(level.setup.map_flags & WC3_MAP_HOST_SAVES) && !client->ps.stats[PLAYERSTATE_OBSERVER] &&
           !client->jass.removed && !G_PlayerQuitAwaiting(ent);
}

static cstring_t HostTransferName(uint32_t player) {
    gameClient_t const *client = G_GetPlayerClientByNumber(player);
    return client && client->ps.number == player && client->ps.name && *client->ps.name ? client->ps.name : "The host";
}

/* Every connected player reads what happens. The worlds stand still and dim, as for a player's pause, from the moment
 * the host leaves until the game goes on. */
void G_HostTransfer(hostTransferEvent_t event, uint32_t player, uint32_t value) {
    cstring_t const name = HostTransferName(player);
    char line[256];

    switch (event) {
    case HOST_LEAVES:
        snprintf(line, sizeof(line), "%s is leaving. %s takes over the game.", HostTransferName(value), name);
        break;
    case HOST_STAYS:
        snprintf(line, sizeof(line), "The game could not be handed over. It goes on here until %s leaves.", name);
        break;
    case HOST_TAKEN:
        if (value) snprintf(line, sizeof(line), "%s now hosts the game. It goes on from %u seconds before the host was "
                            "lost.", name, (unsigned)value);
        else snprintf(line, sizeof(line), "%s now hosts the game.", name);
        break;
    default:
        return;
    }
    FOR_LOOP(i, game.max_clients) {
        gameClient_t *client = game.clients + i;
        if (event != HOST_TAKEN)
            client->ps.cinefade = event == HOST_LEAVES || level.pause.by ? WC3_PAUSE_DIM : 0.0f;
        if (client->connected)
            UI_ShowText(G_GetPlayerEntityByNumber(client->ps.number), &MAKE(vec2_t, 0, 0), line, UI_MessageDuration(line));
    }
}
