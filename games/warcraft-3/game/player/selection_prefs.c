/* selection_prefs.c: what each player chose for selecting units, as its client tells the game. The game keeps both by
 * player and never saves them: the client sends every preference again before each begin. */
#include "player/selection_prefs.h"

static uint32_t selection_units[MAX_CLIENTS]; /* units; 12 or 24 from cl_selection_limit, 0 while nothing was said */
static bool selection_box_army[MAX_CLIENTS];  /* cl_box_army */

/* The most units one selection of the player holds, for the server's checks and for the panel: the player's own choice,
 * up to what the host allows with wc3_selection_limit (owner decision of 2026-12-19, #2966). Before, only the host's
 * value counted, so a guest's did nothing and a player had to set two cvars at a console. Only the classic 12 and the
 * Reforged 24 have a layout; anything else of the host's falls back to 24 and is reported once per distinct value, so
 * the substitution is visible. NULL asks for the host's limit alone. */
uint32_t G_SelectionLimit(gameClient_t const *client) {
    static char warned[16];
    cstring_t const value = gi.CvarString("wc3_selection_limit", "24");
    uint32_t const player = client ? client->ps.number : MAX_CLIENTS;

    if (!strcmp(value, "12")) return WC3_SELECTION_CLASSIC;
    if (strcmp(value, "24") && strncmp(value, warned, sizeof(warned) - 1)) {
        fprintf(stderr, "wc3_selection_limit \"%s\" is unsupported (12 or 24); using 24\n", value);
        strlcpy(warned, value, sizeof(warned));
    }
    return player < MAX_CLIENTS && selection_units[player] ? selection_units[player] : WC3_SELECTION_MAX;
}

/* "userinfo cl_selection_limit <units>". The client's cvar takes any number (a shared-input setting, 1 to 64), so what
 * is no more than 12 is the classic selection here. A selection above a lowered limit is trimmed in the next frame
 * (G_UpdateClientSelections). */
void G_SetSelectionLimit(edict_t const *clent, int32_t units) {
    uint32_t const player = clent->client->ps.number;
    if (player < MAX_CLIENTS)
        selection_units[player] = units > WC3_SELECTION_CLASSIC ? WC3_SELECTION_MAX : WC3_SELECTION_CLASSIC;
}

/* Whether a drag box of the player's leaves workers out when it holds a unit that fights (G_SelectRules, #2965). */
bool G_BoxLeavesWorkers(gameClient_t const *client) {
    return client->ps.number < MAX_CLIENTS && selection_box_army[client->ps.number];
}

/* "userinfo cl_box_army <0|1>". */
void G_SetBoxArmy(edict_t const *clent, bool on) {
    uint32_t const player = clent->client->ps.number;
    if (player < MAX_CLIENTS) selection_box_army[player] = on;
}
