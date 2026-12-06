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

#endif
