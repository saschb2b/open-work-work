#ifdef BZ_TESTS

#include "t_ai_cast_forms.h"

/* #1684, #2267. Isolate a hit from support and from the other fight on the map. */
static char const csg_data[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Dur1\"\nC;X8;K\"BuffID1\"\n"
    "C;X1;Y2;K\"ACsl\"\nC;X2;K\"AUsl\"\nC;X3;K\"ground,enemy,organic\"\n"
    "C;X4;K125\nC;X5;K6\nC;X6;K800\nC;X7;K10\nC;X8;K\"BUsl\"\nE\n";

/* Both casters have a target. Only a second enemy should make Sleep worthwhile. */
static void csg_scene(int west, int gap, bool second) {
    static UnitAbilities_t const skills = { .abilList = "ACsl" }, empty = { 0 };
    edict_t *caster[2], *foe[2];
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[ACF_CREEP].playerType = kPlayerTypeNeutral;
    slkTestData_t *rows = parse_slk_string(csg_data), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[ACsl]\nOrder=sleep\n"));
    FOR_LOOP(i, 2) {
        float const x = i ? 2000 : -2000;
        caster[i] = acf_actor(i ? "ndth" : "nhrh", &skills, x);
        foe[i] = acf_armed(acf_actor("hfoo", NULL, x + 200));
        order_attack(caster[i], foe[i]);
        if (!i || west) {
            int const dist = i ? west : 750;
            edict_t *other = acf_armed(acf_actor("hfoo", NULL, x - dist));
            /* The next Rifleman in creep-sleep-rifle.j already has its own opponent. */
            order_attack(acf_actor("nhrh", &empty, x - dist - 350), other);
        }
        if (i && !west) order_attack(acf_actor("ngno", &empty, x - 100), foe[i]);
        T_ASSERT(!S_TryUnitAICast(caster[i]));
    }
    T_Damage(caster[0], foe[0], 10);
    T_EQ(caster[0]->mana.value, 475);
    T_EQ(G_GetIssuedOrderTarget(caster[0]), foe[0]);
    level.timer_at = level.time + gap;
    level.time += ((gap + FRAMETIME - 1) / FRAMETIME) * FRAMETIME;
    T_Damage(caster[1], foe[1], 10);
    level.timer_at = 0;
    T_EQ(caster[1]->mana.value, second ? 475 : 600);
    T_EQ(G_UnitStatusLevel(foe[1], FS_SLKKey("BUsl")), second ? 1 : 0);
    T_EQ(unit_issuetargetorder(caster[1], "sleep", foe[1]), !second);
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_creep_sleep_gate, another_enemy_enables_the_reply) {
    csg_scene(0, 1200, false);
    csg_scene(750, 1200, true);
    csg_scene(1000, 1200, true);
    csg_scene(1032, 1200, true); /* acf_actor has collision 32 */
    csg_scene(1033, 1200, false);
    csg_scene(1100, 1200, false);
}

TEST(wc3_creep_sleep_gate, separate_fights_share_the_order_interval) {
    csg_scene(750, 999, false);
    csg_scene(750, 1000, true);
}

#endif
