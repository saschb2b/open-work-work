/* test_gameplay_options_cvars.c — the cvars behind the Options pages (common/options_controls.h): each is kept over a
 * restart, and offered to the in-game dialog, which the game writes and the client edits only where a cvar's owner said
 * so (CVAR_UI, docs/gameplay-and-sound-options.md#in-game-options). */
#include "common.h"
#include "test.h"
#include "common/options_controls.h"

void test_commands_setup(void);
void test_commands_shipped_config(void); /* test_startup.c */

/* A list of this machine's own names: Output Device's and Muted Players'. */
static bool own_list(uint32_t i) { return options_controls[i].kind == OPT_CHOICE && !options_controls[i].items; }

/* The own lists alone are the main menu's: the game cannot list a player's devices and is not told whom the player muted,
 * so it has no need to reach them. */
TEST(commands, options_cvars_are_archived_and_offered_to_ui) {
    test_commands_setup();
    Cvar_Init();
    FOR_LOOP(i, OPTC_COUNT) {
        uint32_t const flags = Cvar_Flags(options_controls[i].cvar) & (CVAR_UI | CVAR_ARCHIVE);
        uint32_t const want = own_list(i) ? CVAR_ARCHIVE : CVAR_UI | CVAR_ARCHIVE;
        if (i == OPTC_MUSIC_VOLUME) continue; /* client/cl_music.c registers it, which this suite has a stand-in for */
        if (flags != want) fprintf(stderr, "%s: flags %#x, not %#x\n", options_controls[i].cvar, (unsigned)flags, (unsigned)want);
        T_EQ(flags, want);
    }
    Cvar_EndConfig();
}

/* A first start runs the shipped config.cfg over the code's defaults, so a line there decides what a new player gets. It
 * still turned the allies' plans off when their default had become on, and the count over the gold mines too. */
TEST(commands, the_shipped_config_keeps_to_each_options_rows_default) {
    test_commands_setup();
    Cvar_Init();
    FOR_LOOP(i, OPTC_COUNT) if (!own_list(i)) Cvar_SetValue(options_controls[i].cvar, options_controls[i].fallback);
    test_commands_shipped_config();
    FOR_LOOP(i, OPTC_COUNT) {
        optionsControl_t const *row = &options_controls[i];
        float const value = Cvar_Value(row->cvar, -1);
        if (own_list(i)) continue; /* a name, not a number */
        if (value != row->fallback) fprintf(stderr, "%s: the shipped config.cfg says %g\n", row->cvar, value);
        T_FEQ(value, row->fallback, 0.0001f);
    }
    Cvar_EndConfig();
}

/* What only adds to 1.29.2's picture is on until the player turns it off (docs/project-decisions.md#beyond-retail). A
 * player whose config.cfg an earlier version wrote gets it by the shipped file's "cvarretired" lines, so each names a
 * kept cvar and a value that is no longer its default (docs/architecture/runtime.md#changed-defaults). */
TEST(commands, the_shipped_config_names_the_defaults_that_changed) {
    static cstring_t const added[] = { "cl_mine_workers", "cl_game_timer", "cl_deny_indicator" };
    FILE *file = fopen("games/warcraft-3/share/config.cfg", "rb");
    char line[512], name[64], old[64];
    uint32_t found = 0;
    test_commands_setup();
    Cvar_Init();
    test_commands_shipped_config();
    FOR_LOOP(i, sizeof(added) / sizeof(*added)) T_STREQ(Cvar_String(added[i], ""), "1");
    T_NOT_NULL(file);
    while (file && fgets(line, sizeof(line), file)) {
        if (sscanf(line, "cvarretired %63s \"%63[^\"]\"", name, old) != 2) continue;
        FOR_LOOP(i, sizeof(added) / sizeof(*added)) found |= !strcmp(name, added[i]) ? 1u << i : 0;
        T_ASSERT(Cvar_Flags(name) & CVAR_ARCHIVE);
        if (!strcmp(Cvar_String(name, old), old)) fprintf(stderr, "%s: \"%s\" is still its default\n", name, old);
        T_ASSERT(strcmp(Cvar_String(name, old), old));
    }
    T_EQ(found, 7u);
    if (file) fclose(file);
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

/* The game writes each machine's chat, so it is told whose lines to show, everyone's from the start (#2970). The list of
 * muted players goes out to nobody: the client tells the game who of them plays (client/cl_mute.c). */
TEST(commands, the_game_is_told_whose_chat_to_show_and_not_who_is_muted) {
    test_commands_setup();
    Cvar_Init();
    T_ASSERT(Cvar_Flags("cl_chat_from") & CVAR_USERINFO);
    T_STREQ(Cvar_String("cl_chat_from", ""), "0");
    T_ASSERT(!(Cvar_Flags("cl_muted_players") & CVAR_USERINFO));
    T_STREQ(Cvar_String("cl_muted_players", "-"), "");
    Cvar_EndConfig();
}
