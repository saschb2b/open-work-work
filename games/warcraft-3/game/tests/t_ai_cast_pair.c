#ifdef BZ_TESTS

#include "t_ai_cast_forms.h"

/* #1174. Neither golem nor victim is in the other fight. Only a successful AI order starts
 * the shared delay. A map's order is independent, as is each golem's own spell cooldown. */
static char const pair_data[] =
    "ID;PWXL;N;E\nB;X7;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\nC;X7;K\"DataA1\"\n"
    "C;X1;Y2;K\"ACtb\"\nC;X2;K\"ACtb\"\nC;X3;K\"ground,enemy\"\nC;X4;K75\nC;X5;K8\nC;X6;K800\nC;X7;K100\n"
    "C;X1;Y3;K\"ACfb\"\nC;X2;K\"ACfb\"\nC;X3;K\"ground,enemy\"\nC;X4;K75\nC;X5;K8\nC;X6;K800\nC;X7;K100\nE\n";

typedef enum { PAIR_FIRE, PAIR_AI, PAIR_OOM, PAIR_REMOVE, PAIR_MANUAL_FIRST, PAIR_MANUAL_SECOND } pairMode_t;

/* Does the hit draw the golem's spell? */
static bool pair_hit(edict_t *golem, edict_t *foe) {
    float const mana = golem->mana.value;
    T_Damage(golem, foe, 10);
    return golem->mana.value < mana;
}

static void boulder_pair(uint32_t gap, pairMode_t mode, bool second) {
    static UnitAbilities_t const skills = { .abilList = "ACtb" }, fire = { .abilList = "ACfb" };
    uint32_t const code = FS_SLKKey("ACtb");
    slkTestData_t *rows = parse_slk_string(pair_data), *old;
    edict_t *golem[2], *foe[2];
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[ACtb]\nOrder=creepthunderbolt\n[ACfb]\nOrder=firebolt\n"));
    FOR_LOOP(i, 2) {
        float const x = i ? 2000 : -2000;
        golem[i] = acf_actor("ngst", !i && mode == PAIR_FIRE ? &fire : &skills, x);
        golem[i]->mana.value = golem[i]->mana.max_value = 400;
        foe[i] = acf_actor("hfoo", NULL, x + 585);
        edict_t *ally = acf_actor("nftb", NULL, x + 220);
        ally->s.player = ACF_CREEP;
        ally->data.UnitWeapons = &acf_weapons;
        ally->unit_state->attack1 = golem[i]->unit_state->attack1;
        order_attack(ally, foe[i]);
        order_attack(golem[i], foe[i]);
        foe[i]->health.value = foe[i]->health.max_value = 220;
        G_SetUnitFlag(foe[i], UNIT_FLAG_PAUSED, true);
    }
    if (mode == PAIR_OOM) golem[0]->mana.value = 0;
    if (mode == PAIR_MANUAL_FIRST) T_ASSERT(S_CastUnitTargetSpell(golem[0], code, foe[0]));
    else T_EQ(pair_hit(golem[0], foe[0]), mode != PAIR_OOM);
    T_EQ(golem[0]->mana.value, mode == PAIR_OOM ? 0 : 325);
    if (mode == PAIR_REMOVE) G_FreeEdict(golem[0]);
    level.time += gap;
    T_ASSERT(S_SpellCooldownReady(golem[1], code));
    if (mode == PAIR_MANUAL_SECOND) T_ASSERT(S_CastUnitTargetSpell(golem[1], code, foe[1]));
    else T_EQ(pair_hit(golem[1], foe[1]), second);
    T_EQ(golem[1]->mana.value, second ? 325 : 400);
    if (mode != PAIR_MANUAL_SECOND) T_EQ(G_GetIssuedOrderTarget(golem[1]) == foe[1], second);
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_ai_cast_pair, one_second_between_boulder_orders) {
    boulder_pair(0, PAIR_AI, false);
    boulder_pair(600, PAIR_FIRE, false);
    boulder_pair(999, PAIR_AI, false);
    boulder_pair(1000, PAIR_AI, false);
    boulder_pair(1001, PAIR_AI, true);
    boulder_pair(500, PAIR_REMOVE, false);
}

TEST(wc3_ai_cast_pair, no_shared_delay_on_manual_or_failed_casts) {
    boulder_pair(500, PAIR_OOM, true);
    boulder_pair(500, PAIR_MANUAL_FIRST, true);
    boulder_pair(500, PAIR_MANUAL_SECOND, true);
}

#endif
