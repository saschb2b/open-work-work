#ifdef BZ_TESTS

/* A script's `rechargeon` turns a Moon Well's Replenish on (#1793). 1.29.2, moon-well-autocast.j: the order returned
 * true (852158) and the well, whose autocast started off, cast within 1 s; `rechargeoff` is its off order. Ambt's
 * profile names only `Order=recharge`, its cast, which the engine took as the on order and refused `rechargeon`. */

#include "test.h"
#include "../skills/s_skills.h"

#define MWR_AMBT MAKEFOURCC('A', 'm', 'b', 't')

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Replenish Mana and Life as 1.29.2's AbilityData row is shaped. */
static char const mwr_abilities[] =
    "ID;PWXL;N;E\nB;X4;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\n"
    "C;X1;Y2;K\"Ambt\"\nC;X2;K\"Ambt\"\nC;X3;K1\nC;X4;K\"air,ground,invu,vuln,friend,organic\"\n"
    "E\n";

/* NightElfAbilityFunc.txt gives Ambt only its cast order. */
static char const mwr_profile[] = "[Ambt]\nOrder=recharge\n";

static UnitAbilities_t const mwr_well = { .abilList = "Ambt" };

TEST(wc3_moon_well_recharge_order, rechargeon_and_off_switch_replenish) {
    slkTestData_t *rows = parse_slk_string(mwr_abilities), *old;
    reset_entities(); setup_test_world(); level.time = 1000;
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(mwr_profile));
    edict_t *well = alloc_test_unit(MAKEFOURCC('e', 'm', 'o', 'w'), 256.0f, 192.0f);
    well->s.player = 0; well->svflags |= SVF_MONSTER; well->stand = unit_stand;
    well->mana.value = well->mana.max_value = 200.0f;
    well->data.UnitAbilities = &mwr_well;
    unit_stand(well);
    T_STREQ(S_ToggleOrder(MWR_AMBT, true), "rechargeon");
    T_STREQ(S_ToggleOrder(MWR_AMBT, false), "rechargeoff");
    T_ASSERT(!G_UnitAutocastIsOn(well, MWR_AMBT));
    T_ASSERT(G_IssueImmediateOrderById(well, G_StringOrderId("rechargeon")));
    T_ASSERT(G_UnitAutocastIsOn(well, MWR_AMBT));
    T_ASSERT(G_IssueImmediateOrderById(well, G_StringOrderId("rechargeoff")));
    T_ASSERT(!G_UnitAutocastIsOn(well, MWR_AMBT));
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
