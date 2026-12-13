#include "../g_local.h"

#define MISS_TEXT_HEIGHT 0.024f // WC3 UI units; the data has no MissTextHeight, so the gold text's size; font size

/* Retail's floating "miss" over a unit whose attack just missed (the hit resolver in skills/s_attack.c calls this for
 * Evasion, Drunken Brawler, Drunken Haze, Curse and the high-ground miss). The word is GlobalStrings.fdf's MISS and
 * the color, velocity, lifetime and fade are UI\MiscData.txt's "missile 'miss' text tag data"; a data set without
 * those four keys shows nothing, and no stock value stands in. That the text is over the attacker, and that every
 * player who sees the attacker sees it, is established behavior, not data: a player who cannot see the unit is not
 * told where it stands. */
/* Retail combat floating text (CriticalStrike, ShadowStrike, ManaBurn, Miss) driven by UI\MiscData.txt. Bash has
 * BashText* keys too, but 1.29.2 showed no text over a Mountain King's bashes (measured, issue #591): none is sent. */
void G_CombatFloatingText(edict_t const *unit, cstring_t name, cstring_t text) {
    static cstring_t const keys[] = { "Color", "Velocity", "Lifetime", "FadeStart" };
    char key[48];
    miscText_t const tag = {
        .name = name,
        .text = text,
        .source = unit,
        .fallback_height = MISS_TEXT_HEIGHT,
    };
    edict_t *viewers[MAX_CLIENTS];

    if (!unit || !name || !text || !*text) return;
    FOR_LOOP(i, sizeof(keys) / sizeof(*keys)) {
        snprintf(key, sizeof(key), "%sText%s", name, keys[i]);
        if (!Stb_IniCacheFind(&game.config.misc, "Misc", key)) return;
    }
    G_MiscFloatingText(&tag, viewers, G_UnitTextViewers(unit, viewers));
}

/* Every connected player who sees `unit` (fog, invisibility), into `viewers` (MAX_CLIENTS long): the audience of a
 * text over it, so a player who cannot see the unit is not told where it stands. Returns how many. */
uint32_t G_UnitTextViewers(edict_t const *unit, edict_t **viewers) {
    uint32_t count = 0;
    FOR_LOOP(i, MIN((uint32_t)game.max_clients, (uint32_t)MAX_CLIENTS)) {
        gameClient_t *client = &game.clients[i];
        edict_t *ent = client->connected ? G_GetPlayerEntityByNumber(client->ps.number) : NULL;
        if (!ent || ent->client != client || !G_FowPlayerCanSeeEntity(client->ps.number, unit)) continue;
        viewers[count++] = ent;
    }
    return count;
}

void G_AttackMissEvent(edict_t const *attacker) {
    G_CombatFloatingText(attacker, "Miss", UI_GetString("MISS"));
}
