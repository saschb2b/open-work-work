#include "hud/command_card_refresh.h"
#include "../world/g_day_night.h"

/* Conditions that leave the published card's icons the same for one viewer's selection. */
typedef struct {
    edict_t const *unit;
    uint32_t spawn;
    float lower, upper;
    bool tracks_night, night;
} commandAvailability_t;

/* One cache per selection bit, including each extra machine of a shared seat. */
static commandAvailability_t command_availability[sizeof(uint32_t) * CHAR_BIT];

bool UI_CommandUsesNight(uint32_t code) {
    return G_AbilityCode(code) == MAKEFOURCC('A', 's', 'h', 'm');
}

/* The next change is at the greatest affordable or least unaffordable cost on this card. */
void UI_TrackCommandAvailability(gameClient_t const *client, edict_t const *unit,
                                 gameCommandButton_t const *buttons, uint8_t count) {
    commandAvailability_t state = { .lower = -INFINITY, .upper = INFINITY };
    FOR_LOOP(i, count) {
        gameCommandButton_t const *button = buttons + i;
        if (button->indicator || button->research) continue;
        if (strlen(button->command) == 4 && UI_CommandUsesNight(FS_SLKKey(button->command)))
            state.tracks_night = true;
        if (button->disabled || button->engaged || button->manacost <= 0) continue;
        if (button->mana_dimmed) state.upper = MIN(state.upper, button->manacost);
        else state.lower = MAX(state.lower, button->manacost);
    }
    if (state.tracks_night || state.lower > -INFINITY || state.upper < INFINITY) {
        state.unit = unit;
        state.spawn = unit->spawn_time;
        state.night = state.tracks_night && G_IsNight();
    }
    command_availability[__builtin_ctz(G_ClientViewBit(client))] = state;
}

static bool CommandAvailabilityChanged(gameClient_t *client) {
    commandAvailability_t const *state = command_availability + __builtin_ctz(G_ClientViewBit(client));
    if (!state->unit) return false;
    edict_t const *unit = G_GetMainSelectedUnit(client);
    if (unit != state->unit || unit->spawn_time != state->spawn) return false;
    return (state->tracks_night && state->night != G_IsNight()) ||
        unit->mana.value < state->lower || unit->mana.value >= state->upper;
}

/* Each machine's command card follows its selection, leaving open target modes and submenus in place. */
void G_UpdateClientCommandCards(void) {
    FOR_LOOP(i, game.max_clients) FOR_CLIENT_VIEWS(game.clients + i) {
        gameClient_t *client = game.clients + i;
        edict_t *clent;

        if (!client->connected) continue;
        G_UpdateSelectedShopStock(client);
        if (client->menu.on_entity_selected || client->menu.on_location_selected) continue;
        if (!client->commands_dirty && (client->menu.refresh || !CommandAvailabilityChanged(client))) continue;
        clent = G_GetPlayerEntityByNumber(client->ps.number);
        if (!clent || clent->client != client) continue;
        if (client->menu.refresh) {
            client->commands_dirty = false;
            client->menu.refresh(clent);
        } else {
            Get_Commands_f(clent);
        }
    }
}

/* Refresh a client's command card immediately when idle, or defer via commands_dirty while
 * build placement, target mode or a submenu owns client->menu (#2768). */
void G_RefreshCommandCardPreservingMode(edict_t *clent) {
    gameClient_t *client = clent ? clent->client : NULL;
    if (!client) return;
    if (client->menu.on_entity_selected || client->menu.on_location_selected || client->menu.refresh) {
        G_InvalidateCommands(client);
        return;
    }
    Get_Commands_f(clent);
}
