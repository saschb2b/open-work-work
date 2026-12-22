/* test_gameplay_options_cvars.c — the in-game Options dialog's Gameplay and Sound controls are game-authored: the
 * client edits only cvars their owner offered to such UI (CVAR_UI), so each one carries the flag
 * (docs/gameplay-and-sound-options.md#in-game-options). */
#include "common.h"
#include "test.h"
#include "common/options_controls.h"

void test_commands_setup(void);

TEST(commands, gameplay_and_sound_options_cvars_are_offered_to_ui) {
    test_commands_setup();
    Cvar_Init();
    FOR_LOOP(i, OPTC_COUNT) {
        uint32_t const flags = Cvar_Flags(options_controls[i].cvar);
        if ((flags & (CVAR_UI | CVAR_ARCHIVE)) != (CVAR_UI | CVAR_ARCHIVE))
            fprintf(stderr, "%s: flags %#x, not archived and offered to UI\n", options_controls[i].cvar, (unsigned)flags);
        T_ASSERT((flags & (CVAR_UI | CVAR_ARCHIVE)) == (CVAR_UI | CVAR_ARCHIVE));
    }
    Cvar_EndConfig();
}

/* The game decides who is shown whose plans, so it is told each box of the Multiplayer page. Being seen is on from the
 * start and seeing off, and an unset cvar's box says the same (docs/games/warcraft-3/ally-plans.md). */
TEST(commands, the_game_is_told_each_choice_of_the_multiplayer_page) {
    static struct { optionsControlId_t id; cstring_t value; } const choices[] = {
        { OPTC_ALLY_CURSORS, "0" },
        { OPTC_ALLY_ORDERS, "0" },
        { OPTC_ALLY_SELECTIONS, "0" },
        { OPTC_SHARE_PLANS, "1" },
    };
    test_commands_setup();
    Cvar_Init();
    FOR_LOOP(i, sizeof(choices) / sizeof(*choices)) {
        optionsControl_t const *row = &options_controls[choices[i].id];
        T_ASSERT(Cvar_Flags(row->cvar) & CVAR_USERINFO);
        T_STREQ(Cvar_String(row->cvar, ""), choices[i].value);
        T_FEQ(row->fallback, atof(choices[i].value), 0.0001f);
    }
    Cvar_EndConfig();
}
