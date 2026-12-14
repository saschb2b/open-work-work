#ifdef BZ_TESTS
/* BlzSetUnitArmor sets the whole armor, what buffs, auras, abilities and items add included; a bonus that ends after
 * the set lowers it again (#2187). 1.29.2 (tools/parity/probes/set-armor.j): after BlzSetUnitArmor(u, 0) a Footman
 * under Inner Fire, a Crypt Lord with Spiked Carapace, a Footman in Devotion Aura and an Archmage with a Ring of
 * Protection all read 0 and took a 100-point hit whole; after setting 10 and taking the buff off, the Footman read 5
 * (10 less Inner Fire's 5), the Crypt Lord 3 without Spiked Carapace and the Archmage 8 without the ring. Ours set the
 * base and kept every bonus on top: 9.5, 7, 4.5, 2 after setting 0. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

/* Inner Fire with a non-stock armor bonus (DataB 6, stock 5) so the test cannot pass on a retail constant. */
static char const sat_abilities[] =
    "ID;PWXL;N;E\nB;X4;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\n"
    "C;X1;Y2;K\"Ainf\"\nC;X2;K\"Ainf\"\nC;X3;K0.1\nC;X4;K6\n"
    "E\n";

static char const sat_jass[] =
    "globals\n"
    "  unit sat_u = null\n"
    "endglobals\n"
    "function SAT_Zero takes nothing returns nothing\n"
    "  call BlzSetUnitArmor(sat_u, 0.0)\n"
    "  call BJassAssert(BlzGetUnitArmor(sat_u) == 0.0, \"a set of 0 leaves no bonus\")\n"
    "endfunction\n"
    "function SAT_Set takes nothing returns nothing\n"
    "  call BlzSetUnitArmor(sat_u, 10.0)\n"
    "  call BJassAssert(BlzGetUnitArmor(sat_u) == 10.0, \"the set armor is the whole armor\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set sat_u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
    "  call BlzSetUnitArmor(sat_u, 2.0)\n"
    "endfunction\n";

TEST(wc3_set_armor_total, the_set_armor_takes_in_the_buff_and_its_end_lowers_it) {
    slkTestData_t *rows = parse_slk_string(sat_abilities), *old;
    heroabilitystatus_t *buff;
    edict_t *foot = NULL;
    setup_test_world();
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(run_test_jass(sat_jass));
    FOR_LOOP(i, globals.num_edicts)
        if (globals.edicts[i].inuse && globals.edicts[i].class_id == MAKEFOURCC('h', 'f', 'o', 'o'))
            foot = &globals.edicts[i];
    T_NOT_NULL(foot);
    if (foot) {
        T_NOT_NULL(buff = S_SpellApplyTimedStatusFromAbility(foot, MAKEFOURCC('A', 'i', 'n', 'f'), 1, "Binf", 60.0f));
        T_FEQ(G_UnitArmorValue(foot), 2.0f + 6.0f, 0.001f);
        jass_callbyname(level.vm, "SAT_Zero", true);
        jass_runevents(level.vm);
        T_ASSERT(!jass_rterror_pending(level.vm));
        T_FEQ(G_UnitArmorValue(foot), 0.0f, 0.001f);
        jass_callbyname(level.vm, "SAT_Set", true);
        jass_runevents(level.vm);
        T_ASSERT(!jass_rterror_pending(level.vm));
        T_FEQ(G_UnitArmorValue(foot), 10.0f, 0.001f);
        if (buff) unit_expirestatus(foot, buff);
        T_FEQ(G_UnitArmorValue(foot), 10.0f - 6.0f, 0.001f);
    }
    jass_rterror_clear(level.vm);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
