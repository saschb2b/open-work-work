#include "hud/command_card_refresh.h"

/* Mana interval that leaves the published card's icons the same for one viewer's selection. */
typedef struct {
    edict_t const *unit;
    uint32_t spawn;
    float lower, upper;
} commandManaRange_t;

/* One cache per selection bit, including each extra machine of a shared seat. */
static commandManaRange_t command_mana[sizeof(uint32_t) * CHAR_BIT];

/* The next change is at the greatest affordable or least unaffordable cost on this card. */
void UI_TrackCommandMana(gameClient_t const *client, edict_t const *unit, gameCommandButton_t const *buttons, uint8_t count) {
    commandManaRange_t range = { .lower = -INFINITY, .upper = INFINITY };
    FOR_LOOP(i, count) {
        gameCommandButton_t const *button = buttons + i;
        if (button->disabled || button->indicator || button->research || button->engaged || button->manacost <= 0) continue;
        range.unit = unit;
        range.spawn = unit->spawn_time;
        if (button->mana_dimmed) range.upper = MIN(range.upper, button->manacost);
        else range.lower = MAX(range.lower, button->manacost);
    }
    command_mana[__builtin_ctz(G_ClientViewBit(client))] = range;
}

/* Check the focused unit's mana without serializing the card on each regeneration tick. */
static bool CommandManaChanged(gameClient_t *client) {
    commandManaRange_t const *range = command_mana + __builtin_ctz(G_ClientViewBit(client));
    if (!range->unit) return false;
    edict_t const *unit = G_GetMainSelectedUnit(client);
    if (unit != range->unit || unit->spawn_time != range->spawn) return false;
    return unit->mana.value < range->lower || unit->mana.value >= range->upper;
}

/* Each machine's command card follows its selection, leaving open target modes and submenus in place. */
void G_UpdateClientCommandCards(void) {
    FOR_LOOP(i, game.max_clients) FOR_CLIENT_VIEWS(game.clients + i) {
        gameClient_t *client = game.clients + i;
        edict_t *clent;

        if (!client->connected) continue;
        G_UpdateSelectedShopStock(client);
        if (client->menu.on_entity_selected || client->menu.on_location_selected) continue;
        if (!client->commands_dirty && (client->menu.refresh || !CommandManaChanged(client))) continue;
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
