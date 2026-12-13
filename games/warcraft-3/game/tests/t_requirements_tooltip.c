#ifdef BZ_TESTS
/*
 * t_requirements_tooltip.c — a command button whose requirements are unmet lists them under its name and leaves out
 * its cost line (issue #779).
 *
 * Measured in 1.29.2 (800x600): with a Barracks and no Blacksmith, Train Rifleman showed its name, "Requires:" and
 * " - Blacksmith" in yellow (GlobalStrings.fdf's REQUIRESTOOLTIP "|Cffffff00Requires:") and no cost line, with
 * Enhanced Tooltips on (the description below) and off; Train Knight listed " - Lumber Mill", " - Castle",
 * " - Blacksmith", its Requires field's order (hlum,hcas,hbla). A Priest's Dispel Magic, its training missing, showed
 * "Requires:" and " - Priest Adept Training" and no mana line, where Heal showed its 5 mana. Here the cost line stayed
 * and only the first missing building followed the description, as "Requires Blacksmith".
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define RT_HEADING "|Cffffff00Fixture Requires:" /* the test's own REQUIRESTOOLTIP, deliberately not retail's */
#define RT_MAX_BUTTONS 12 // command card cells
#define RT_TRAINEE MAKEFOURCC('h','0','r','k') // the Knight's stand-in, trained by RT_BARRACKS
#define RT_BARRACKS MAKEFOURCC('h','0','r','b')
#define RT_MILL MAKEFOURCC('h','0','r','1') // the three buildings it may require, in its Requires order
#define RT_CASTLE MAKEFOURCC('h','0','r','2')
#define RT_SMITHY MAKEFOURCC('h','0','r','3')

static mapInfo_t rt_mapinfo, *rt_saved;
static char rt_heading[128]; /* GlobalStrings.fdf's REQUIRESTOOLTIP, put back after each test */

/* Set REQUIRESTOOLTIP, as a map's or the game's StringList would. */
static void rt_set_heading(cstring_t heading) {
    char fdf[256];
    snprintf(fdf, sizeof(fdf), "StringList {\n    REQUIRESTOOLTIP \"%s\",\n}\n", heading);
    T_ASSERT(UI_ParseFDF_Buffer("t_requirements_tooltip.fdf", fdf));
}

/* Player 0's Barracks stand-in training a Footman-based unit that requires `requires` (of the three named buildings
 * below), with an icon of its own so the card shows it, and gold, lumber and food to spare. */
static edict_t *rt_begin(cstring_t requires) {
    static unitModification_t trainee[3], barracks_mods[1], names[3][1];
    static unitData_t custom[5];
    static cstring_t const name[3] = { "Fixture Mill", "Fixture Castle", "Fixture Smithy" };
    gameClient_t *client = &game.clients[0];
    edict_t *barracks;

    reset_entities(); setup_test_world();
    UI_EnsureFDF("UI\\FrameDef\\GlobalStrings.fdf");
    strlcpy(rt_heading, UI_GetString("REQUIRESTOOLTIP"), sizeof(rt_heading));
    rt_set_heading(RT_HEADING);
    client->chat_cheats = 0;
    memset(client->tech, 0, sizeof(client->tech));
    trainee[0] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','r','e','q'), .type = mod_string,
                      .data = (string_t)requires);
    trainee[1] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','i','c','o'), .type = mod_string,
                      .data = "TestUI\\Textures\\gather.blp");
    trainee[2] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','t','i','p'), .type = mod_string,
                      .data = "Train Fixture Knight");
    barracks_mods[0] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','t','r','a'), .type = mod_string,
                            .data = "h0rk");
    custom[0] = MAKE(unitData_t, .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = RT_TRAINEE,
                     .numbeOfModifications = 3, .modifications = trainee);
    custom[1] = MAKE(unitData_t, .originalUnitID = MAKEFOURCC('h','h','o','u'), .newUnitID = RT_BARRACKS,
                     .numbeOfModifications = 1, .modifications = barracks_mods);
    FOR_LOOP(i, 3) {
        names[i][0] = MAKE(unitModification_t, .modID = MAKEFOURCC('u','n','a','m'), .type = mod_string,
                           .data = (string_t)name[i]);
        custom[2 + i] = MAKE(unitData_t, .originalUnitID = MAKEFOURCC('h','h','o','u'),
                             .newUnitID = RT_MILL + (i << 24), /* h0r1, h0r2, h0r3 */
                             .numbeOfModifications = 1, .modifications = names[i]);
    }
    rt_saved = (mapInfo_t *)level.mapinfo;
    rt_mapinfo = MAKE(mapInfo_t, .num_userCreatedUnits = 5, .userCreatedUnits = custom);
    rt_mapinfo.players[0] = level.mapinfo->players[0];
    level.mapinfo = &rt_mapinfo;
    G_SetMapUnitOverrides(&rt_mapinfo);
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 30;
    barracks = alloc_test_unit(RT_BARRACKS, 256, 192);
    barracks->s.player = client->ps.number;
    return barracks;
}

static void rt_end(void) {
    rt_set_heading(rt_heading);
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = rt_saved;
    reset_entities(); setup_test_world();
}

/* The building's button for the unit, NULL when its card has none. */
static gameCommandButton_t const *rt_button(edict_t *barracks, gameCommandButton_t *buttons) {
    uint8_t const count = G_GetCommandButtons(barracks, buttons, RT_MAX_BUTTONS);
    FOR_LOOP(i, count) if (!strcmp(buttons[i].command, "h0rk")) return &buttons[i];
    return NULL;
}

/* Three unmet requirements: each on its own line under the heading, in the Requires field's order, before the
 * description and outside its detail (so they show with Enhanced Tooltips off), and no cost line. */
TEST(wc3_requirements_tooltip, unmet_requirements_are_listed_without_the_cost_line) {
    static char const want[] = "Train Fixture Knight|n" RT_HEADING
        "|n - Fixture Mill|n - Fixture Castle|n - Fixture Smithy|r\x0e";
    gameCommandButton_t buttons[RT_MAX_BUTTONS];
    gameCommandButton_t const *button = rt_button(rt_begin("h0r1,h0r2,h0r3"), buttons);
    char text[1024];

    T_NOT_NULL(button);
    if (button) {
        T_ASSERT(button->disabled);
        UI_FormatCommandTooltip(button, text, sizeof(text));
        T_ASSERT(!strncmp(text, want, strlen(want)));
        if (strncmp(text, want, strlen(want))) fprintf(stderr, "got  %s\nwant %s\n", text, want);
        T_NULL(strstr(text, "<Icon,")); /* no cost line */
    }
    rt_end();
}

/* A requirement the player has is left out: with the Mill only the Castle and the Smithy are listed. */
TEST(wc3_requirements_tooltip, met_requirements_are_left_out) {
    gameCommandButton_t buttons[RT_MAX_BUTTONS];
    gameCommandButton_t const *button;
    edict_t *barracks = rt_begin("h0r1,h0r2,h0r3"), *mill = alloc_test_unit(RT_MILL, 0, 0);
    char text[1024];

    mill->s.player = game.clients[0].ps.number;
    button = rt_button(barracks, buttons);
    T_NOT_NULL(button);
    if (button) {
        UI_FormatCommandTooltip(button, text, sizeof(text));
        T_NOT_NULL(strstr(text, RT_HEADING "|n - Fixture Castle|n - Fixture Smithy|r"));
        T_NULL(strstr(text, "<Icon,"));
    }
    rt_end();
}

/* A trainable unit keeps its cost line and lists nothing. */
TEST(wc3_requirements_tooltip, an_available_button_keeps_its_cost_line) {
    gameCommandButton_t buttons[RT_MAX_BUTTONS];
    gameCommandButton_t const *button = rt_button(rt_begin("_"), buttons);
    char text[1024];

    T_NOT_NULL(button);
    if (button) {
        T_ASSERT(!button->disabled);
        UI_FormatCommandTooltip(button, text, sizeof(text));
        T_NOT_NULL(strstr(text, "<Icon,"));
        T_NULL(strstr(text, RT_HEADING));
    }
    rt_end();
}

/* An order's error still names only the first missing building, as before. */
TEST(wc3_requirements_tooltip, an_order_error_names_the_first_missing_building) {
    edict_t *barracks = rt_begin("h0r1,h0r2,h0r3");
    char reason[128];

    T_EQ(G_GetTrainCommandState(&game.clients[0], barracks, RT_TRAINEE, reason, sizeof(reason)),
         BUILD_COMMAND_DISABLED);
    T_STREQ(reason, "Requires Fixture Mill");
    rt_end();
}
#endif
