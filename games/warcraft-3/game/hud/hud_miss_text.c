#include "../g_local.h"

#define MISS_TEXT_HEIGHT 0.024f // WC3 UI units; the data has no MissTextHeight, so the gold text's size; font size

/* Retail's floating "miss" over a unit whose attack just missed (the hit resolver in skills/s_attack.c calls this for
 * Evasion, Drunken Brawler, Drunken Haze, Curse and the high-ground miss). The word is GlobalStrings.fdf's MISS and
 * the color, lifetime and fade are UI\MiscData.txt's "missile 'miss' text tag data"; a data set without those three
 * keys shows nothing, and no stock value stands in. That the text is over the attacker, and that every player who
 * sees the attacker sees it, is established behavior, not data: a player who cannot see the unit is not told where
 * it stands. */
/* Retail combat floating text (CriticalStrike, ShadowStrike, ManaBurn, Miss) driven by UI\MiscData.txt. */
void G_CombatFloatingText(edict_t const *unit, cstring_t name, cstring_t text) {
    char key_color[48], key_life[48], key_fade[48];
    miscText_t const tag = {
        .name = name,
        .text = text,
        .source = unit,
        .fallback_height = MISS_TEXT_HEIGHT,
    };
    edict_t *viewers[MAX_CLIENTS];
    uint32_t viewer_count = 0;

    if (!unit || !name || !text || !*text) return;
    snprintf(key_color, sizeof(key_color), "%sTextColor", name);
    snprintf(key_life, sizeof(key_life), "%sTextLifetime", name);
    snprintf(key_fade, sizeof(key_fade), "%sTextFadeStart", name);
    if (!Stb_IniCacheFind(&game.config.misc, "Misc", key_color) ||
        !Stb_IniCacheFind(&game.config.misc, "Misc", key_life) ||
        !Stb_IniCacheFind(&game.config.misc, "Misc", key_fade)) return;
    FOR_LOOP(i, MIN((uint32_t)game.max_clients, (uint32_t)MAX_CLIENTS)) {
        gameClient_t *client = &game.clients[i];
        edict_t *ent = client->connected ? G_GetPlayerEntityByNumber(client->ps.number) : NULL;
        if (!ent || ent->client != client || !G_FowPlayerCanSeeEntity(client->ps.number, unit)) continue;
        viewers[viewer_count++] = ent;
    }
    G_MiscFloatingText(&tag, viewers, viewer_count);
}

void G_AttackMissEvent(edict_t const *attacker) {
    G_CombatFloatingText(attacker, "Miss", UI_GetString("MISS"));
}
