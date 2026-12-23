/*
 * g_bot_master.c -- which script plays a Master, the computer level above 1.29.2's Insane (#2139). It is one script for
 * all four races, share/Scripts/OpenWorkWork.ai (docs/games/warcraft-3/master-computer.md).
 */
#include "ai/bot_master.h"
#include "games/warcraft-3/common/difficulty.h"

static bool map_has(cstring_t path) {
    uint32_t bytes;
    handle_t const own = Game_ReadMapFile(path, &bytes);
    if (own) gi.MemFree(own);
    return own != NULL;
}

/* Blizzard.j's MeleeStartingAI starts a computer with its race's script, and ours takes the place of these four alone. A
 * map with a computer of its own, the race's script or the common.ai below all of them, was made for that one: a Master
 * plays it there as an Insane would. */
cstring_t G_BotMeleeScript(player_t const *player, cstring_t script) {
    static cstring_t const races[] = { "human.ai", "orc.ai", "undead.ai", "elf.ai" };
    if (PLAYER_CLIENT(player)->jass.ai_difficulty != WC3_AI_DIFFICULTY_MASTER) return script;
    FOR_LOOP(i, sizeof(races) / sizeof(*races)) {
        char path[MAX_PATHLEN];
        if (!script || strcasecmp(script, races[i])) continue;
        snprintf(path, sizeof(path), "Scripts\\%s", races[i]);
        if (!map_has(path) && !map_has("Scripts\\common.ai")) return "OpenWorkWork.ai";
        fprintf(stderr, "WC3 AI: player %u, a Master, plays the map's own computer\n", (unsigned)PLAYER_NUM(player));
    }
    return script;
}
