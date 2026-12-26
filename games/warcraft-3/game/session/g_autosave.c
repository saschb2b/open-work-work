/* g_autosave.c - a solo game saves itself (#2968, docs/games/warcraft-3/automatic-saves.md): every sv_autosave minutes
 * of play, and once when a campaign mission begins. 1.29.2 had none, so a crash or a forgotten save cost the mission.
 *
 * It is an ordinary save under a name of its own (common/save_names.h), made at the end of a frame in which the player
 * plays: not in a cinematic, a dialog or a pause, nor on the score screen. No player asked for it, so the map's script
 * does not hear of it and no "Game saved." appears. The newest three are kept, and only its own names are ever deleted. */
#include "session/g_autosave.h"
#include "session/g_player_quit.h"
#include "common/save_names.h"

#define AUTOSAVE_MINUTE 60000 // game ms; sv_autosave counts minutes
#define AUTOSAVE_QUIET 3000 // game ms the player has played on before a save, which so never falls between two scenes of
                            // one cinematic or into the first moment after it

/* How far the game's own save is. The server writes it within the request, so no other save can come between. */
static enum { AUTOSAVE_NONE, AUTOSAVE_ASKED, AUTOSAVE_WRITTEN } autosave_step;

bool G_AutosaveRuns(void) { return autosave_step != AUTOSAVE_NONE; }

bool G_AutosaveCheckpoint(gameCheckpointPhase_t phase) {
    if (!G_AutosaveRuns()) return false;
    if (phase == GAME_CHECKPOINT_SAVE_COMMITTED) autosave_step = AUTOSAVE_WRITTEN;
    return true;
}

/* The one person who plays this game, at this machine. NULL without one: a game of computers only, one that a program
 * plays through the agent interface, a multiplayer game, and one that is over. */
static edict_t *autosave_player(void) {
    if (!G_IsSinglePlayer() || G_ScoreTransitionOwnsExit()) return NULL;
    if (globals.ExternalActive && globals.ExternalActive()) return NULL; /* not in a build without the interface */
    FOR_LOOP(i, game.max_clients) {
        gameClient_t const *client = game.clients + i;
        edict_t *ent = client->connected && !client->jass.removed ? G_GetPlayerEntityByNumber(client->ps.number) : NULL;
        if (ent && gi.ClientIsLocal(ent)) return ent;
    }
    return NULL;
}

/* A cinematic, or a dialog or a pause that began within this frame. No frame runs while one of the latter holds. */
static bool autosave_disturbed(gameClient_t const *client) {
    return level.script_paused || level.quest_paused || level.modal_paused || client->no_control ||
           client->ps.client_ui_state != CLIENT_UI_GAME;
}

/* Whether the map's script does something of its own when the player saves. Fifteen maps of the bonus campaign put the
 * other zones' saves under the player's name for the save then, and look for them there after a load. An automatic save
 * must not set that off, and without it a loaded game has lost its other zones, so these maps have none. */
static bool autosave_map_listens(void) {
    FOR_EACH_EVENT(event) if (event->type == EVENT_GAME_SAVE) return true;
    return false;
}

/* The save folder's names come newest first, all read before the first visit, so a file may go meanwhile. */
static void autosave_prune(cstring_t name, void *context) {
    uint32_t *kept = context;
    if (!WC3_SaveIsAutomatic(name) || (*kept)++ < WC3_AUTOSAVE_KEPT) return;
    gi.EditStorage(GAME_STORAGE_SAVE, GAME_STORAGE_REMOVE, name, NULL); /* logs a failure */
}

static void autosave_write(edict_t *player) {
    char name[CMDARG_LEN] = { WC3_AUTOSAVE_MARK };
    time_t const now = time(NULL);
    uint32_t kept = 0;

    WC3_SaveName(name + 1, sizeof(name) - 1, level.map_path, localtime(&now));
    autosave_step = AUTOSAVE_ASKED;
    gi.RequestSession(SESSION_SAVE_NAMED, name);
    if (autosave_step == AUTOSAVE_WRITTEN) gi.VisitCatalog(GAME_CATALOG_SAVES, "", autosave_prune, &kept);
    else G_ShowCommandNotificationText(player, "The automatic save could not be written.");
    autosave_step = AUTOSAVE_NONE;
}

void G_RunAutosave(void) {
    uint32_t const minutes = (uint32_t)atoi(gi.CvarString("sv_autosave", "0"));
    edict_t *player = autosave_player();

    if (!level.autosave.from) { /* the map's first frame, or the first one after a load */
        level.autosave.from = level.autosave.busy = level.time;
        level.autosave.mission = level.framenum == 1 && level.setup.campaign_session;
    }
    if (!player || autosave_disturbed(player->client)) level.autosave.busy = level.time;
    if (!minutes || level.time - level.autosave.busy < AUTOSAVE_QUIET) return;
    if (!level.autosave.mission && level.time - level.autosave.from < minutes * AUTOSAVE_MINUTE) return;
    level.autosave.from = level.time;
    level.autosave.mission = false;
    if (!autosave_map_listens()) autosave_write(player);
}
