/*
 * g_bot_master.c -- which script plays a computer of one of our own levels, Hard and Master (#2139). It is one script for
 * all four races, share/Scripts/OpenWorkWork.ai (docs/games/warcraft-3/master-computer.md).
 */
#include "ai/bot_master.h"
#include "games/warcraft-3/common/difficulty.h"

static char const bot_our_script[] = "OpenWorkWork.ai";

static bool map_has(cstring_t path) {
    uint32_t bytes;
    handle_t const own = Game_ReadMapFile(path, &bytes);
    if (own) gi.MemFree(own);
    return own != NULL;
}

/* Blizzard.j's MeleeStartingAI starts a computer with its race's script, and ours takes the place of these four alone. A
 * map with a computer of its own, the race's script or the common.ai below all of them, was made for that one: a Master
 * plays it there as an Insane would, and a Hard one as a Normal one. */
cstring_t G_BotMeleeScript(player_t const *player, cstring_t script) {
    static cstring_t const races[] = { "human.ai", "orc.ai", "undead.ai", "elf.ai" };
    if (!WC3_AiPlaysOurScript(PLAYER_CLIENT(player)->jass.ai_difficulty)) return script;
    FOR_LOOP(i, sizeof(races) / sizeof(*races)) {
        char path[MAX_PATHLEN];
        if (!script || strcasecmp(script, races[i])) continue;
        snprintf(path, sizeof(path), "Scripts\\%s", races[i]);
        if (!map_has(path) && !map_has("Scripts\\common.ai")) return bot_our_script;
        fprintf(stderr, "WC3 AI: player %u, a Hard or a Master, plays the map's own computer\n", (unsigned)PLAYER_NUM(player));
    }
    return script;
}

/* Whether the computer plays our script. A Hard or a Master on a map with a computer of its own does not. */
bool G_BotPlaysOurScript(bot_t const *bot) { return strstr(bot->script, bot_our_script) != NULL; }
