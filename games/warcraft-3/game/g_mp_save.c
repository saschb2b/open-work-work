/*
 * g_mp_save.c - Save Game in a multiplayer game (issue #554, docs/games/warcraft-3/multiplayer-save-load.md).
 *
 * As 1.29.2 measured on LAN: a player or a referee may save and an observer may not; each saves once, after which
 * its Save Game stays disabled (still 4 minutes later); Load Game stays disabled in the game. Saving dims every
 * screen for a moment under the "Saving Game..." box (hud_save_splash.c), white on the saver's and green on the
 * others'. The save goes to the multiplayer saves' folder (SESSION_SAVE_MULTIPLAYER), on the host's machine.
 */

#include "g_local.h"

/* Whether `client` may press Save Game in a multiplayer game. */
bool G_MultiplayerSaveAllowed(gameClient_t const *client) {
    if (G_IsSinglePlayer() || client->ps.number >= MAX_PLAYERS) return false;
    if (client->ps.stats[PLAYERSTATE_OBSERVER] && !G_PauseReferee(client)) return false;
    return !(level.mp_save.saved & (1u << client->ps.number));
}

/* Takes the box down and lifts its dim, leaving a pause's. */
void G_EndSaveSplash(void) {
    if (!level.mp_save.splash) return;
    level.mp_save.splash = 0;
    FOR_LOOP(i, game.max_clients) {
        gameClient_t *client = game.clients + i;
        client->ps.cinefade = level.pause.by ? WC3_PAUSE_DIM : 0.0f;
        if (client->connected) UI_HideSaveSplash(G_GetPlayerEntityByNumber(client->ps.number));
    }
}

/* The box went up during the commands before frame F + 1 ran, and that frame's messages carried it: the frame after
 * takes it down. 1.29.2 showed it as long as its synchronous save took; the host here saves within the command. */
void G_RunSaveSplash(void) {
    if (level.mp_save.splash && level.framenum > level.mp_save.splash) G_EndSaveSplash();
}

/* menu_save_named in a multiplayer game. */
void G_MultiplayerSave(edict_t *ent, cstring_t name) {
    gameClient_t *saver = ent->client;
    if (!G_MultiplayerSaveAllowed(saver)) return;
    level.mp_save.saved |= 1u << saver->ps.number;
    /* TODO: no frame runs while a pause holds to take the box down, so a paused game saves without it; what 1.29.2
     * shows then was not measured. */
    if (!level.pause.by) {
        level.mp_save.splash = level.framenum + 1;
        FOR_LOOP(i, game.max_clients) {
            gameClient_t *client = game.clients + i;
            client->ps.cinefade = WC3_PAUSE_DIM;
            if (client->connected) UI_ShowSaveSplash(G_GetPlayerEntityByNumber(client->ps.number), client == saver);
        }
    }
    gi.RequestSession(SESSION_SAVE_MULTIPLAYER, name);
}
