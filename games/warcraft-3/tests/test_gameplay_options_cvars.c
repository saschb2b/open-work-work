/* test_gameplay_options_cvars.c — the in-game Options dialog's Gameplay and Sound controls are game-authored: the
 * client edits only cvars their owner offered to such UI (CVAR_UI), so each one carries the flag
 * (docs/gameplay-and-sound-options.md#in-game-options). */
#include "common.h"
#include "test.h"
#include "common/options_controls.h"

void test_commands_setup(void);
void test_commands_shipped_config(void); /* test_startup.c */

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

/* A first start runs the shipped config.cfg over the code's defaults, so a line there decides what a new player gets. It
 * still turned the allies' plans off when their default had become on. */
TEST(commands, the_shipped_config_keeps_to_each_options_rows_default) {
    test_commands_setup();
    Cvar_Init();
    FOR_LOOP(i, OPTC_COUNT) Cvar_SetValue(options_controls[i].cvar, options_controls[i].fallback);
    test_commands_shipped_config();
    FOR_LOOP(i, OPTC_COUNT) {
        float const value = Cvar_Value(options_controls[i].cvar, -1);
        if (value != options_controls[i].fallback) fprintf(stderr, "%s: the shipped config.cfg says %g\n", options_controls[i].cvar, value);
        T_FEQ(value, options_controls[i].fallback, 0.0001f);
    }
    Cvar_EndConfig();
}

/* The game decides who is shown whose plans, so it is told each box of the Multiplayer page. A player who never opened
 * it sees the allies' plans and is seen, and an unset cvar's box says the same (docs/games/warcraft-3/ally-plans.md). */
TEST(commands, the_game_is_told_each_choice_of_the_multiplayer_page) {
    static optionsControlId_t const choices[] = { OPTC_ALLY_CURSORS, OPTC_ALLY_ORDERS, OPTC_ALLY_SELECTIONS, OPTC_SHARE_PLANS };
    test_commands_setup();
    Cvar_Init();
    FOR_LOOP(i, sizeof(choices) / sizeof(*choices)) {
        optionsControl_t const *row = &options_controls[choices[i]];
        T_ASSERT(Cvar_Flags(row->cvar) & CVAR_USERINFO);
        T_STREQ(Cvar_String(row->cvar, ""), "1");
        T_FEQ(row->fallback, 1.0f, 0.0001f);
    }
    Cvar_EndConfig();
}
