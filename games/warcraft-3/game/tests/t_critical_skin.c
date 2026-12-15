#ifdef BZ_TESTS
#include "t_utils.h"

/* The fixed primary callbacks from 1.29.2 (#2538). No secondary target can contribute to the measurement. */
static char const crit_skin_rows[] =
    "ID;PWXL;N;EBB;Y5;X6\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
    "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"DataC1\"\n"
    "C;Y2;X1;K\"Assk\"\nC;Y2;X2;K\"Assk\"\nC;Y2;X3;K1\nC;Y2;X4;K100\nC;Y2;X5;K3\nC;Y2;X6;K12\n"
    "C;Y3;X1;K\"Acx2\"\nC;Y3;X2;K\"AOcr\"\nC;Y3;X3;K1\nC;Y3;X4;K100\nC;Y3;X5;K2\n"
    "C;Y4;X1;K\"Acx4\"\nC;Y4;X2;K\"AOcr\"\nC;Y4;X3;K1\nC;Y4;X4;K100\nC;Y4;X5;K4\n"
    "C;Y5;X1;K\"ANca\"\nC;Y5;X2;K\"ANca\"\nC;Y5;X3;K1\nC;Y5;X4;K0.3\nE\n";

TEST(wc3_critical_skin, primary_loses_twelve_once_with_or_without_cleave) {
    static int const hits[][2] = { { 8, 87 }, { 28, 186 }, { 68, 384 } };
    uint32_t const crit[] = { 0, FS_SLKKey("Acx2"), FS_SLKKey("Acx4") };
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(crit_skin_rows), *old = G_SetSLKRows("AbilityData", rows);
    slkTestData_t *tech = parse_slk_string(
        "ID;PWXL;N;E\nB;X3;Y2;D0\nC;X1;Y1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\nC;X3;K\"used\"\n"
        "C;X1;Y2;K\"Rehs\"\nC;X2;K1\nC;X3;K1\nE\n");
    slkTestData_t *saved = G_SetSLKRows("UpgradeData", tech);
    UnitBalance_t balance = { .upgrades = "Rehs" };
    UnitAbilities_t abilities = { .abilList = "Assk" };
    edict_t *pit = alloc_test_unit(FS_SLKKey("Nplh"), 0, 0);
    edict_t *giant = alloc_test_unit(FS_SLKKey("emtg"), 90, 0);
    pit->s.player = 0;
    pit->svflags |= SVF_MONSTER;
    pit->unit_state->attack1.targetsAllowed = G_TargetFlagForType(TARG_GROUND);
    pit->unit_state->attack1.type = ATK_HERO;
    pit->unit_state->attack1.weapon = WPN_NORMAL;
    giant->s.player = 1;
    giant->svflags |= SVF_MONSTER;
    giant->unit_state->defense_type = 1; /* Medium */
    giant->data.UnitBalance = &balance;
    giant->data.UnitAbilities = &abilities;
    game.clients[1].ps.number = 1;
    G_SetPlayerTechResearched(&game.clients[1], FS_SLKKey("Rehs"), 1);
    giant->targtype = TARG_GROUND;
    giant->unit_state->armor_value = 0;
    T_ASSERT(G_UnitAbilityResearchAvailable(giant, FS_SLKKey("Assk")));
    FOR_LOOP(i, 3) {
        pit->unit_state->ranks[0] = MAKE(heroability_t, .code = crit[i], .level = i != 0);
        FOR_LOOP(j, 2) {
            pit->unit_state->ranks[1] = MAKE(heroability_t, .code = FS_SLKKey("ANca"), .level = j);
            FOR_LOOP(k, 2) {
                giant->health.value = giant->health.max_value = 1000;
                S_ResolveAttackHit(pit, giant, k ? 99 : 20);
                T_FEQ(1000 - giant->health.value, hits[i][k], 0.001f);
            }
        }
    }
    G_SetSLKRows("AbilityData", old);
    G_SetSLKRows("UpgradeData", saved);
    free_slk_rows(tech);
    free_slk_rows(rows);
}
#endif
