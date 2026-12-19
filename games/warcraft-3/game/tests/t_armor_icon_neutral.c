#ifdef BZ_TESTS
/* Which armor icon the info panel shows for a unit without an armor upgrade. war3skins.txt has two per armor type:
 * InfoPanelIconArmor<Type> (its art has the level box) and InfoPanelIconArmor<Type>Neutral. 1.29.2, with a map skin
 * replacing one of the two or both (tools/parity/probes/armor-icon.j): Hero and Divine show the first, the other six
 * the Neutral one. None showed the first here, so a Priest's icon had an empty level box (#2919). Element TD 3.0's
 * Divine Builder shows its map's purple InfoPanelIconArmorDivine. See
 * docs/games/warcraft-3/economy-and-unit-presentation.md#armor-icon-of-units-without-an-armor-upgrade. */
#include "test.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t source);
bool UI_TestInfoPanelArmorUpgradeArt(edict_t *ent);

TEST(wc3_armor_icon_neutral, hero_and_divine_armor_use_the_upgradeable_icon) {
    static cstring_t const types[] = { "small", "medium", "large", "fort", "normal", "hero", "divine", "none" };
    unitModification_t mods[8][2];
    unitData_t custom[8];
    mapInfo_t mapinfo = { .num_userCreatedUnits = 8, .userCreatedUnits = custom };
    mapInfo_t const *saved = level.mapinfo;

    reset_entities(); setup_test_world();
    FOR_LOOP(i, 8) {
        uint32_t const id = MAKEFOURCC('h','0','0','0' + i), foot = MAKEFOURCC('h','f','o','o');
        mods[i][0] = (unitModification_t){ .modID = MAKEFOURCC('u','d','t','y'), .type = mod_string };
        mods[i][0].data = (void *)types[i];
        mods[i][1] = (unitModification_t){ .modID = MAKEFOURCC('u','p','g','r'), .type = mod_string, .data = "" };
        custom[i] = (unitData_t){ .originalUnitID = foot, .newUnitID = id, .numbeOfModifications = 2 };
        custom[i].modifications = mods[i];
    }
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "    local integer i = 0\n"
                           "    loop\n"
                           "        exitwhen i == 8\n"
                           "        call CreateUnit(Player(0), 'h000' + i, 100.0 * i, 0.0, 270.0)\n"
                           "        set i = i + 1\n"
                           "    endloop\n"
                           "endfunction\n"));
    FOR_LOOP(i, 8) {
        edict_t *unit = NULL;
        FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','0','0','0' + i)) unit = ent;
        T_NOT_NULL(unit);
        if (!unit) continue;
        T_EQ(unit->unit_state->defense_type, (uint32_t)i);
        T_EQ(G_GetUnitUpgradeForClass(unit, "armor"), 0u);
        T_EQ(UI_TestInfoPanelArmorUpgradeArt(unit), !strcmp(types[i], "hero") || !strcmp(types[i], "divine"));
    }
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    reset_entities(); setup_test_world();
}
#endif
