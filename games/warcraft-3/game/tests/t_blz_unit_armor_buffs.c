/*
 * t_blz_unit_armor_buffs.c -- BlzGetUnitArmor answers the unit's whole armor, buffs included (#1665). 1.29.2
 * measured with tools/parity/probes/unit-buff-timers.j: a Footman under Inner Fire goes 2.0 -> 7.0 and back to 2.0
 * when the buff ends; Frost Armor and Devotion Aura count too (hero-effects probes). Ours read only the stored armor,
 * which combat and the info panel add those bonuses to (G_UnitArmorValue).
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Inner Fire with a non-stock armor bonus (DataB 6, stock 5) so the test cannot pass on a retail constant. */
static char const bua_abilities[] =
    "ID;PWXL;N;E\nB;X4;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\n"
    "C;X1;Y2;K\"Ainf\"\nC;X2;K\"Ainf\"\nC;X3;K0.1\nC;X4;K6\n"
    "E\n";

TEST(wc3_blz_unit_armor_buffs, inner_fire_counts_in_the_armor) {
    slkTestData_t *rows = parse_slk_string(bua_abilities), *old;
    edict_t *footman = NULL;

    setup_test_world();
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit bua_u = null\n"
        "  real bua_base = 0.0\n"
        "endglobals\n"
        "function BUA_Buffed takes nothing returns nothing\n"
        "  call BJassAssert(BlzGetUnitArmor(bua_u) == bua_base + 6.0, \"Inner Fire's 6 armor counts\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set bua_u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call BlzSetUnitArmor(bua_u, 2.0)\n"
        "  set bua_base = BlzGetUnitArmor(bua_u)\n"
        "  call BJassAssert(bua_base == 2.0, \"the set armor\")\n"
        "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts)
        if (globals.edicts[i].inuse && globals.edicts[i].class_id == MAKEFOURCC('h', 'f', 'o', 'o'))
            footman = &globals.edicts[i];
    T_NOT_NULL(footman);
    if (footman) {
        /* Inner Fire's buff as its cast applies it, with its authored modifiers. */
        T_NOT_NULL(S_SpellApplyTimedStatusFromAbility(footman, MAKEFOURCC('A', 'i', 'n', 'f'), 1, "Binf", 60.0f));
        T_FEQ(G_UnitArmorValue(footman), 8.0f, 0.001f);
        jass_callbyname(level.vm, "BUA_Buffed", true);
        jass_runevents(level.vm);
    }
    T_ASSERT(!jass_rterror_pending(level.vm));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
