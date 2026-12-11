#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);
UnitAbilities_t const *G_UnitAbil(uint32_t id);

#define WU(a, b, c, d) MAKEFOURCC(a, b, c, d)

/* World Editor stores udaa (defaultActiveAbility) and uarm (armor sound type)
 * as W3U string modifications (type 3), e.g. udaa="A00H"/"Aams" and
 * uarm="Metal"/"Flesh" in Footmen Frenzy. Both must apply to the unit row,
 * while numeric uarm edits and empty udaa clears continue to work. */
TEST(wc3_w3u_udaa_uarm, string_udaa_and_uarm_edits_apply_to_unit_rows) {
    int32_t wood_int = 3;
    unitModification_t mods_metal[] = {
        { WU('u','d','a','a'), mod_string, 0, 0, "A00H" },
        { WU('u','a','r','m'), mod_string, 0, 0, "Metal" },
    };
    unitModification_t mods_clear[] = {
        { WU('u','d','a','a'), mod_string, 0, 0, "" },
        { WU('u','a','r','m'), mod_int,    0, 0, &wood_int },
    };
    unitData_t custom[2] = {
        { WU('h','f','o','o'), WU('h','0','0','R'), 2, mods_metal },
        { WU('h','f','o','o'), WU('h','0','0','S'), 2, mods_clear },
    };
    mapInfo_t info = { .num_userCreatedUnits = 2, .userCreatedUnits = custom };

    reset_entities();
    setup_test_world();
    G_SetMapUnitOverrides(&info);

    UnitAbilities_t const *ab_metal = G_UnitAbil(WU('h','0','0','R'));
    UnitUI_t const *ui_metal = G_UnitUI(WU('h','0','0','R'));
    T_NOT_NULL(ab_metal);
    T_NOT_NULL(ui_metal);
    T_EQ(ab_metal->defaultActiveAbility, WU('A','0','0','H'));
    T_STREQ(ui_metal->armorSoundType, "Metal");
    T_EQ(ui_metal->armorType, 2);

    UnitAbilities_t const *ab_clear = G_UnitAbil(WU('h','0','0','S'));
    UnitUI_t const *ui_clear = G_UnitUI(WU('h','0','0','S'));
    T_NOT_NULL(ab_clear);
    T_NOT_NULL(ui_clear);
    T_EQ(ab_clear->defaultActiveAbility, 0u);
    T_EQ(ui_clear->armorType, 3);

    G_SetMapUnitOverrides(NULL);
}
#endif
