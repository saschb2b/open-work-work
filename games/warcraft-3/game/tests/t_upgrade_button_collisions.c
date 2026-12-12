#ifdef BZ_TESTS
/* A unit's "Upgrades To" buttons that share a Buttonpos. Legion TD Mega 3.44's Race Picker lists ten races, all at
 * Buttonpos=0,0, and has no Trains list; 1.29.2 lays them out in the free cells one after another, row by row, so all
 * ten show. We moved colliding buttons only for producers with a Trains list, so the ten covered each other and one
 * showed. See docs/games/warcraft-3/custom-map-compatibility.md#fixed. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t source);

TEST(wc3_upgrade_button_collisions, upgrade_targets_sharing_a_cell_each_get_their_own) {
    unitModification_t picker_mods[] = {
        { .modID = MAKEFOURCC('u','u','p','t'), .type = mod_string, .data = "h00A,h00B,h00C" },
    };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('h','p','e','a'), .newUnitID = MAKEFOURCC('h','0','0','A') },
        { .originalUnitID = MAKEFOURCC('h','p','e','a'), .newUnitID = MAKEFOURCC('h','0','0','B') },
        { .originalUnitID = MAKEFOURCC('h','p','e','a'), .newUnitID = MAKEFOURCC('h','0','0','C') },
    };
    unitData_t stock[] = {
        { .originalUnitID = MAKEFOURCC('h','p','e','a'), .numbeOfModifications = 1, .modifications = picker_mods },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 3, .userCreatedUnits = custom, .num_originalUnits = 1, .originalUnits = stock };
    mapInfo_t const *saved = level.mapinfo;
    gameCommandButton_t buttons[COMMAND_CARD_CELLS], target;
    edict_t *picker = NULL;
    uint8_t count, found = 0;

    reset_entities(); setup_test_world();
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)\n"
                           "    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)\n"
                           "    call CreateUnit(Player(0), 'hpea', 0.0, 0.0, 270.0)\n"
                           "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','p','e','a')) picker = ent;
    T_ASSERT(picker != NULL);
    if (picker && G_BuildCommandButton(picker, "h00A", false, 0, &target)) {
        T_ASSERT(!G_UnitProfile(picker->class_id)->trains);
        count = G_GetCommandButtons(picker, buttons, COMMAND_CARD_CELLS);
        FOR_LOOP(i, count) {
            found += !strcmp(buttons[i].command, "h00A") || !strcmp(buttons[i].command, "h00B") ||
                     !strcmp(buttons[i].command, "h00C");
            T_ASSERT(buttons[i].x < COMMAND_CARD_COLUMNS && buttons[i].y < COMMAND_CARD_ROWS);
            FOR_LOOP(j, i) T_ASSERT(buttons[i].x != buttons[j].x || buttons[i].y != buttons[j].y);
        }
        T_EQ(found, 3);
    } else T_ASSERT(!"h00A has a button");
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    reset_entities(); setup_test_world();
}

#endif
