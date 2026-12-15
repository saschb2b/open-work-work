#ifdef BZ_TESTS

#include "t_ai_cast_forms.h"

/* #1684. Both archives implement the Storm-hag's ACsl with AUsl. Only the creep spell waits for
 * a hit or camp support. A Neutral Hostile unit given the hero spell keeps the ordinary AI turn. */
static void csa_acquire(bool creep) {
    static UnitAbilities_t const hag = { .abilList = "ACsl" }, hero = { .abilList = "AUsl" };
    static char const data[] =
        "ID;PWXL;N;E\nB;X7;Y3;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\nC;X7;K\"Dur1\"\n"
        "C;X1;Y2;K\"ACsl\"\nC;X2;K\"AUsl\"\nC;X3;K\"ground,enemy,organic\"\nC;X4;K125\nC;X5;K6\nC;X6;K800\nC;X7;K10\n"
        "C;X1;Y3;K\"AUsl\"\nC;X2;K\"AUsl\"\nC;X3;K\"ground,enemy,organic\"\nC;X4;K125\nC;X5;K6\nC;X6;K800\nC;X7;K10\nE\n";
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[ACF_CREEP].playerType = kPlayerTypeNeutral;
    slkTestData_t *rows = parse_slk_string(data), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[ACsl]\nOrder=sleep\n[AUsl]\nOrder=sleep\n"));
    edict_t *caster = acf_actor("nhrh", creep ? &hag : &hero, 0);
    edict_t *foe = acf_actor("hfoo", NULL, 350);
    T_ASSERT(unit_issueimmediateorder(foe, "holdposition"));
    acf_run(6);
    T_EQ(G_UnitStatusLevel(foe, FS_SLKKey("BUsl")), creep ? 0 : 1);
    T_EQ(caster->mana.value, creep ? 600 : 475);
    if (creep) {
        T_EQ(S_UnitAttackTarget(caster), foe);
        T_Damage(caster, foe, 10);
        T_EQ(caster->mana.value, 600);
        acf_actor("hfoo", NULL, -750);
        T_Damage(caster, foe, 10);
        T_EQ(caster->mana.value, 475);
        T_EQ(G_GetIssuedOrderTarget(caster), foe);
    }
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_creep_sleep_alias, only_creep_sleep_waits_for_a_trigger) {
    csa_acquire(true);
    csa_acquire(false);
}

#endif
