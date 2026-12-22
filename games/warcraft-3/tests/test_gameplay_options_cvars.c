/* test_gameplay_options_cvars.c — the in-game Options dialog's Gameplay and Sound controls are game-authored: the
 * client edits only cvars their owner offered to such UI (CVAR_UI), so each one carries the flag
 * (docs/gameplay-and-sound-options.md#in-game-options). */
#include "common.h"
#include "test.h"
#include "common/options_controls.h"
#include "common/video_options.h"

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

/* A row of either Options screen and what it shows a player who never changed it. */
typedef struct { cstring_t cvar; float value; } gocRow_t;
#define GOC_ROWS (OPTC_COUNT + VIDEO_ROW_COUNT + GRAPHICS_ROW_COUNT + GAMEPLAY_ROW_COUNT) // rows; both tables' pages

static uint32_t goc_popups(gocRow_t *rows, uint32_t at, optionsRow_t const *page, uint32_t count) {
    FOR_LOOP(i, count) rows[at + i] = (gocRow_t){ page[i].cvar, (float)page[i].items[page[i].fallback].value };
    return at + count;
}

/* A first start runs the shipped config.cfg over the code's defaults, so a line there decides what a new player gets. It
 * still turned the allies' plans off when their default had become on, and the count over the gold mines too. */
TEST(commands, the_shipped_config_keeps_to_each_options_rows_default) {
    gocRow_t rows[GOC_ROWS];
    uint32_t count = OPTC_COUNT;
    FOR_LOOP(i, OPTC_COUNT) rows[i] = (gocRow_t){ options_controls[i].cvar, options_controls[i].fallback };
    count = goc_popups(rows, count, video_rows, VIDEO_ROW_COUNT);
    count = goc_popups(rows, count, graphics_rows, GRAPHICS_ROW_COUNT);
    count = goc_popups(rows, count, gameplay_rows, GAMEPLAY_ROW_COUNT);
    test_commands_setup();
    Cvar_Init();
    FOR_LOOP(i, count) Cvar_SetValue(rows[i].cvar, rows[i].value);
    test_commands_shipped_config();
    FOR_LOOP(i, count) {
        float const value = Cvar_Value(rows[i].cvar, -1);
        if (value != rows[i].value) fprintf(stderr, "%s: the shipped config.cfg says %g\n", rows[i].cvar, value);
        T_FEQ(value, rows[i].value, 0.0001f);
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
