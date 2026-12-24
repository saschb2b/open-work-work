/*
 * menu_computer_name.c — what a lobby slot calls a computer of each AI level
 *
 * 1.29.2 names three, COMPUTER_NEWBIE, _NORMAL and _INSANE: "Computer (Normal)" and the like. Open Work Work's own two, a
 * Hard one and a Master (#2139), have no string there, so their names are made in the shape of its Normal's in the
 * player's language: a German lobby lists "Computer (Schwer)" between "Computer (Normal)" and "Computer (Irrsinnig)".
 * The game's players carry the same name (game_setup.c). Docs: docs/games/warcraft-3/master-computer.md.
 */
#include <string.h>

#include "menu_local.h"

/* The levels' names by wc3AiDifficulty_t: the key of 1.29.2's whole name, or ours, the word for the brackets and what the
 * level is called where the language has none. HARD is 1.29.2's word for a hard campaign. UI_GetString answers "Master"
 * with itself, as it does any text that is no key. */
static struct {
    cstring_t name, word, english;
} const computer_names[WC3_AI_DIFFICULTY_COUNT] = {
    [WC3_AI_DIFFICULTY_NEWBIE] = { .name = "COMPUTER_NEWBIE" },
    [WC3_AI_DIFFICULTY_NORMAL] = { .name = "COMPUTER_NORMAL" },
    [WC3_AI_DIFFICULTY_INSANE] = { .name = "COMPUTER_INSANE" },
    [WC3_AI_DIFFICULTY_HARD] = { .word = "HARD", .english = "Computer (Hard)" },
    [WC3_AI_DIFFICULTY_MASTER] = { .word = "Master", .english = "Computer (Master)" },
};

/* A computer's name in the player's language, Normal's for a level that does not exist. One of ours is made anew on every
 * call, as the strings may have been loaded since the last, and stays until the next call for the same level. */
cstring_t UI_ComputerName(wc3AiDifficulty_t level) {
    static UINAME made[WC3_AI_DIFFICULTY_COUNT];
    cstring_t const normal = UI_GetString("COMPUTER_NORMAL"), bracket = strchr(normal, '(');

    if (level >= WC3_AI_DIFFICULTY_COUNT) return normal;
    if (computer_names[level].name) return UI_GetString(computer_names[level].name);
    if (!bracket) return computer_names[level].english;
    snprintf(made[level], sizeof(made[level]), "%.*s%s)", (int)(bracket + 1 - normal), normal, UI_GetString(computer_names[level].word));
    return made[level];
}
