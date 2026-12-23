#ifdef BZ_TESTS
/*
 * t_heal_buff.c - the buff Heal and Healing Spray leave on the units they heal (#3180).
 *
 * 1.29.2 (tools/parity/probes/heal-once.j, heal-buffs.j, spray-buff.j): Bhea stays 2 s from the effect on and a further
 * heal starts it anew, and the creeps' Heal leaves none; BNhs stays from the first wave to the last, and leaves a unit
 * outside the area 0.4 s after a wave. Both are positive buffs without a kind, and no automatic dispel takes them.
 */
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "../units/buff_filter.h"

static char const hbf_rows[] =
    "ID;PWXL;N;E\nB;X11;Y4;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"DataD1\"\nC;X10;K\"DataF1\"\nC;X11;K\"BuffID1\"\n"
    "C;Y2;X1;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K\"air,ground,friend\"\nC;X5;K800\nC;X7;K17\nC;X11;K\"Bhea\"\n"
    "C;Y3;X1;K\"ANhs\"\nC;X2;K\"ANhs\"\nC;X3;K1\nC;X4;K\"air,ground,friend\"\nC;X5;K800\nC;X6;K300\n"
    "C;X7;K13\nC;X8;K1\nC;X9;K900\nC;X10;K3\nC;X11;K\"BNhs\"\n"
    "C;Y4;X1;K\"Anh1\"\nC;X2;K\"Anhe\"\nC;X3;K1\nC;X4;K\"air,ground,friend\"\nC;X5;K800\nC;X7;K17\nC;X11;K\"Bhea\"\nE\n";
static slkTestData_t *hbf_new, *hbf_old;

static edict_t *hbf_unit(float x, cstring_t skills) {
    static UnitAbilities_t lists[2];
    static UnitBalance_t const still = { .healthRegenType = "none" };
    edict_t *unit = alloc_test_unit(FS_SLKKey("hfoo"), x, 0.0f);
    lists[x > 0.0f].abilList = skills;
    unit->data.UnitAbilities = lists + (x > 0.0f), unit->data.UnitBalance = &still;
    unit->s.player = 0, unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->stand = unit_stand;
    unit->health.value = 100.0f, unit->health.max_value = 1000.0f;
    unit->mana.value = unit->mana.max_value = 500.0f;
    unit->unit_state->weaps_on = WC3_WEAPS_ON_SET;
    unit_stand(unit);
    unit->think = monster_think;
    return unit;
}

static void hbf_begin(void) {
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    hbf_new = parse_slk_string(hbf_rows), hbf_old = G_SetSLKRows("AbilityData", hbf_new);
}

static void hbf_end(void) {
    reset_entities();
    G_SetSLKRows("AbilityData", hbf_old); free_slk_rows(hbf_new);
}

static void hbf_frame(void) { level.time += FRAMETIME, level.framenum++, G_RunTimers(), G_RunEntities(); }

/* The frames in which the unit had the buff, and the first of them, from now on. */
static uint32_t hbf_frames(edict_t *unit, cstring_t buff, uint32_t *first) {
    uint32_t held = 0;
    *first = UINT32_MAX;
    FOR_LOOP(i, 80) {
        hbf_frame();
        if (!unit_findstatus(unit, FS_SLKKey(buff))) continue;
        if (!held++) *first = i + 1;
    }
    return held;
}

TEST(wc3_heal_buff, a_heal_leaves_its_buff_for_two_seconds) {
    hbf_begin();
    edict_t *priest = hbf_unit(-100.0f, "Ahea"), *hurt = hbf_unit(100.0f, "");
    uint32_t first;
    T_ASSERT(S_CastUnitTargetSpell(priest, FS_SLKKey("Ahea"), hurt));
    while (hurt->health.value < 101.0f && level.time < 3000) hbf_frame();
    T_FEQ(hurt->health.value, 117.0f, 0.01f);
    T_NOT_NULL(unit_findstatus(hurt, FS_SLKKey("Bhea")));
    T_EQ(G_CountBuffs(hurt, &(buffFilter_t){ .sides = WC3_STATUS_BUFF_POSITIVE }), 1);
    T_EQ(G_CountBuffs(hurt, &(buffFilter_t){ .kinds = WC3_STATUS_BUFF_MAGICAL }), 0);
    T_EQ(G_CountBuffs(hurt, &(buffFilter_t){ .auto_dispel = true }), 0);
    priest->mana.value = 0.0f;
    T_EQ(hbf_frames(hurt, "Bhea", &first), 19u); /* gone in the twentieth */
    T_EQ(first, 1u);
    hbf_end();
}

TEST(wc3_heal_buff, a_creep_s_heal_leaves_none) {
    hbf_begin();
    edict_t *priest = hbf_unit(-100.0f, "Anh1"), *hurt = hbf_unit(100.0f, "");
    uint32_t first;
    T_ASSERT(S_CastUnitTargetSpell(priest, FS_SLKKey("Anh1"), hurt));
    priest->mana.value = 0.0f;
    T_EQ(hbf_frames(hurt, "Bhea", &first), 0u);
    T_FEQ(hurt->health.value, 117.0f, 0.01f);
    hbf_end();
}

TEST(wc3_heal_buff, a_spray_s_buff_stays_from_its_first_wave_to_its_last) {
    hbf_begin();
    edict_t *alchemist = hbf_unit(-100.0f, "ANhs"), *hurt = hbf_unit(100.0f, "");
    uint32_t first;
    T_ASSERT(S_CastPointTargetSpell(alchemist, FS_SLKKey("ANhs"), &hurt->s.origin2));
    T_EQ(hbf_frames(hurt, "BNhs", &first), 20u);
    T_ASSERT(first >= 8 && first <= 9); /* CLUSTER_WAVE_FIRST_MS after the effect */
    T_FEQ(hurt->health.value, 139.0f, 0.01f);
    T_NULL(unit_findstatus(hurt, FS_SLKKey("BNhs")));
    hbf_end();
}

TEST(wc3_heal_buff, a_unit_outside_the_spray_loses_its_buff) {
    hbf_begin();
    edict_t *alchemist = hbf_unit(-100.0f, "ANhs"), *hurt = hbf_unit(100.0f, "");
    uint32_t held = 0;
    T_ASSERT(S_CastPointTargetSpell(alchemist, FS_SLKKey("ANhs"), &hurt->s.origin2));
    while (!unit_findstatus(hurt, FS_SLKKey("BNhs")) && level.time < 4000) hbf_frame();
    hurt->s.origin2.x = hurt->s.origin.x = 900.0f;
    for (; unit_findstatus(hurt, FS_SLKKey("BNhs")) && held < 40; held++) hbf_frame();
    T_ASSERT(held >= 4 && held <= 5);
    T_FEQ(hurt->health.value, 113.0f, 0.01f);
    hbf_end();
}
#endif
