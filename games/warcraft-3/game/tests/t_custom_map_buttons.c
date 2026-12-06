#ifdef BZ_TESTS
/* Command card buttons for a custom map's own units: towers a builder builds, units a building trains. See the tower
 * defense section of docs/games/warcraft-3/custom-map-compatibility.md. No test names a map or reads its archive. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include <string.h>

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t source);

/* A builder's card shows a button for each tower in Builds. Wintermaul's towers are custom units: some keep their
 * base unit's icon, some author their own (uico). The card read Art only from the stock unit text, which has no
 * section for a custom unit, so every tower button was dropped and a player could build nothing. The unit's profile
 * holds the base text with the map's edits (icon and Buttonpos), including an edit of a stock unit's icon. */
TEST(wc3_custom_maps, build_buttons_of_custom_units_show_their_icons) {
    int32_t const column = 2, row = 1;
    unitModification_t own_icon[] = {
        { .modID = MAKEFOURCC('u','i','c','o'), .type = mod_string, .data = "TestUI\\Textures\\gather.blp" },
        { .modID = MAKEFOURCC('u','b','p','x'), .type = mod_int, .data = (void *)&column },
        { .modID = MAKEFOURCC('u','b','p','y'), .type = mod_int, .data = (void *)&row },
    };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('h','t','o','w'), .newUnitID = MAKEFOURCC('h','0','0','X'), .numbeOfModifications = 3, .modifications = own_icon },
        { .originalUnitID = MAKEFOURCC('h','t','o','w'), .newUnitID = MAKEFOURCC('h','0','0','Y') },
    };
    unitData_t stock[] = {
        { .originalUnitID = MAKEFOURCC('h','k','e','e'), .numbeOfModifications = 1, .modifications = own_icon },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 2, .userCreatedUnits = custom, .num_originalUnits = 1, .originalUnits = stock };
    mapInfo_t const *saved = level.mapinfo;
    gameCommandButton_t button;
    edict_t *builder;

    reset_entities(); setup_test_world();
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "    call CreateUnit(Player(0), 'hpea', 0.0, 0.0, 270.0)\n"
                           "endfunction\n"));
    builder = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','p','e','a')) builder = ent;
    T_ASSERT(builder != NULL);
    if (builder) {
        T_ASSERT(G_BuildCommandButton(builder, "h00Y", false, 0, &button));
        T_STREQ(button.art, G_UIArtPath("TestUI\\Textures\\solid_white.blp"));
        T_STREQ(button.command, "h00Y");
        T_ASSERT(G_BuildCommandButton(builder, "h00X", false, 0, &button));
        T_STREQ(button.art, G_UIArtPath("TestUI\\Textures\\gather.blp"));
        T_EQ(button.x, 2);
        T_EQ(button.y, 1);
        T_ASSERT(G_BuildCommandButton(builder, "hkee", false, 0, &button));
        T_STREQ(button.art, G_UIArtPath("TestUI\\Textures\\gather.blp"));
    }
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    reset_entities(); setup_test_world();
}

/* Wintermaul's Fire Minion builds six towers on two stock bases: two keep the Human towers' place, four the Orc Watch
 * Tower's, and the map moves none of them (no ubpx, ubpy). The build menu wrote each button at its Buttonpos, so the
 * towers covered each other and two of six showed. The game keeps the first in the list where it is and moves each
 * later one to the first free cell, as the card already does for trained units; Cancel's cell is never given away. */
TEST(wc3_custom_maps, build_menu_moves_towers_that_share_a_button_place) {
    int32_t const column = 1, row = 0;
    unitModification_t builder_mods[] = {
        { .modID = MAKEFOURCC('u','b','u','i'), .type = mod_string, .data = "h00D,h00A,h00B,h00C" },
    };
    unitModification_t placed[] = {
        { .modID = MAKEFOURCC('u','b','p','x'), .type = mod_int, .data = (void *)&column },
        { .modID = MAKEFOURCC('u','b','p','y'), .type = mod_int, .data = (void *)&row },
    };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('h','t','o','w'), .newUnitID = MAKEFOURCC('h','0','0','A') },
        { .originalUnitID = MAKEFOURCC('h','t','o','w'), .newUnitID = MAKEFOURCC('h','0','0','B') },
        { .originalUnitID = MAKEFOURCC('h','t','o','w'), .newUnitID = MAKEFOURCC('h','0','0','C') },
        { .originalUnitID = MAKEFOURCC('h','t','o','w'), .newUnitID = MAKEFOURCC('h','0','0','D'), .numbeOfModifications = 2, .modifications = placed },
    };
    unitData_t stock[] = {
        { .originalUnitID = MAKEFOURCC('h','p','e','a'), .numbeOfModifications = 1, .modifications = builder_mods },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 4, .userCreatedUnits = custom, .num_originalUnits = 1, .originalUnits = stock };
    mapInfo_t const *saved = level.mapinfo;
    gameCommandButton_t buttons[12], base, cancel;
    edict_t *builder = NULL;
    uint8_t count;

    reset_entities(); setup_test_world();
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)\n"
                           "    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)\n"
                           "    call CreateUnit(Player(0), 'hpea', 0.0, 0.0, 270.0)\n"
                           "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','p','e','a')) builder = ent;
    T_ASSERT(builder != NULL);
    if (builder && G_BuildCommandButton(builder, "htow", false, 0, &base) &&
        G_BuildCommandButton(builder, STR_CmdCancel, false, 0, &cancel)) {
        T_ASSERT(base.x < 4 && base.y < 3);
        count = G_BuildMenuButtons(G_GetPlayerClientByNumber(0), builder, buttons, 12);
        T_EQ(count, 4);
        T_STREQ(buttons[0].command, "h00D");
        T_EQ(buttons[0].x, 1);
        T_EQ(buttons[0].y, 0);
        T_STREQ(buttons[1].command, "h00A");
        if (base.x != 1 || base.y != 0) T_ASSERT(buttons[1].x == base.x && buttons[1].y == base.y);
        FOR_LOOP(i, count) {
            T_ASSERT(buttons[i].x < 4 && buttons[i].y < 3);
            T_ASSERT(buttons[i].x != cancel.x || buttons[i].y != cancel.y);
            FOR_LOOP(j, i) T_ASSERT(buttons[i].x != buttons[j].x || buttons[i].y != buttons[j].y);
        }
    } else T_ASSERT(!"the builder, htow and Cancel have buttons");
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    reset_entities(); setup_test_world();
}

#endif
