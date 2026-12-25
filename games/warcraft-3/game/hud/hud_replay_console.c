#include "hud_local.h"
#include "replay_console.h"

/* For each machine of the player's by itself, as the game timer and the Modern HUD are that one's choices. Returns
 * whether all of them have it: in a command only the machine that sent it is written to. */
bool UI_WritePlayerConsole(edict_t *ent, int32_t food_used, int32_t food_cap) {
    FOR_CLIENT_VIEWS(ent->client) {
        UI_WriteStart(LAYER_CONSOLE);
        UI_WriteConsoleBackdrop(ent->client, food_used, food_cap);
        UI_WriteMinimapFrame();
        UI_WriteEnd(ent);
    }
    return G_ClientActingView(ent->client) < 0;
}

/* A computer has no ClientBegin. Seed its replay even when the economy cache is already current. */
void G_RecordPlayer(edict_t *ent, bool recorded) {
    gameClient_t *client = ent->client;
    G_FowRecordPlayer(ent, recorded);
    if (recorded) G_ResendScriptImages(client->ps.number);
    if (recorded && client->ps.number < MAX_PLAYERS)
        UI_WritePlayerConsole(ent, client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED], G_GetEffectiveFoodCap(client));
}

/* game_export.WritePlayerState: what a client was sent that lasts and the replay recorder does not keep itself (its HUD
 * layers and windows), written to ent again for a STATE record. All of it only reads: the fog plane, the music state and
 * the pictures a script laid on the ground. */
void G_WritePlayerState(edict_t *ent) {
    G_FowWritePlane(ent);
    G_MusicSyncClient(ent->client);
    G_SendScriptImages(ent);
}
