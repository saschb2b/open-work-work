#ifdef BZ_TESTS

#include "t_utils.h"

#define CONTACT_IMPALE MAKEFOURCC('A', 'U', 'i', 'm')
#define CONTACT_BUFF MAKEFOURCC('B', 'U', 'i', 'm')

static char const contact_abilities[] =
    "ID;PWXL;N;EBB;Y2;X13\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\n"
    "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"DataC1\"\n"
    "C;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"BuffID1\"\nC;Y1;X9;K\"Dur1\"\n"
    "C;Y1;X10;K\"HeroDur1\"\nC;Y1;X11;K\"levels\"\nC;Y1;X12;K\"Rng1\"\nC;Y1;X13;K\"DataD1\"\n"
    "C;Y2;X1;K\"AUim\"\nC;Y2;X2;K\"AUim\"\nC;Y2;X3;K\"ground,enemy,organic\"\n"
    "C;Y2;X4;K600\nC;Y2;X5;K0.3\nC;Y2;X6;K75\nC;Y2;X7;K250\n"
    "C;Y2;X8;K\"BUim\"\nC;Y2;X9;K2\nC;Y2;X10;K1\nC;Y2;X11;K1\nC;Y2;X12;K700\nC;Y2;X13;K1\nE\n";
static UnitAbilities_t const contact_spells = { .abilList = "AUim" };
static UnitBalance_t const contact_no_regen = { .healthRegenType = "none" };
static UnitBalance_t const contact_hero_balance = { .strength = 18, .healthRegenType = "none" };

static edict_t *impale_contact_unit(uint32_t code, float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(code, x, y);
    unit->s.player = player;
    unit->targtype = TARG_GROUND;
    unit->svflags |= SVF_MONSTER;
    unit->collision = 31.0f;
    unit->health.value = unit->health.max_value = 500.0f;
    unit->data.UnitBalance = (UnitBalance_t *)&contact_no_regen;
    return unit;
}

static void contact_run_to(uint32_t time) {
    while (level.time < time) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
}

TEST(wc3_impale_contact, stock_spikes_lift_near_targets_at_effect_and_continue_in_order) {
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(contact_abilities);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = impale_contact_unit(MAKEFOURCC('U', 'c', 'r', 'l'), 0, 0, 0);
    edict_t *foot = impale_contact_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 250, 65, 1);
    edict_t *mage = impale_contact_unit(MAKEFOURCC('H', 'a', 'm', 'g'), 200, -130, 1);
    edict_t *lateral = impale_contact_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 250, -100, 1);
    edict_t *first_edge = impale_contact_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 275, 0, 1);
    edict_t *next_edge = impale_contact_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 282, 0, 1);
    edict_t *middle = impale_contact_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 475, 0, 1);
    edict_t *far = impale_contact_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 650, 0, 1);
    edict_t *outside = impale_contact_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 900, 0, 1);
    level.time = 1000;
    caster->data.UnitAbilities = &contact_spells;
    mage->collision = 32.0f;
    mage->data.UnitBalance = (UnitBalance_t *)&contact_hero_balance;
    mage->unit_state->defense_type = 5; /* Hero armor. */

    T_ASSERT(S_CastPointTargetSpell(caster, CONTACT_IMPALE, &(vec2_t){ 600, 0 }));
    T_ASSERT(S_ImpaleIsAirborne(foot));
    T_ASSERT(S_ImpaleIsAirborne(mage));
    T_EQ(G_UnitStatusLevel(foot, CONTACT_BUFF), 1);
    T_EQ(G_UnitStatusLevel(mage, CONTACT_BUFF), 1);
    T_ASSERT(S_ImpaleIsAirborne(first_edge));
    T_ASSERT(!S_ImpaleIsAirborne(next_edge));
    T_ASSERT(!S_ImpaleIsAirborne(lateral));
    T_ASSERT(!S_ImpaleIsAirborne(middle));
    contact_run_to(1100);
    T_ASSERT(S_ImpaleLiftOffset(foot) > 0.0f);
    T_ASSERT(S_ImpaleIsAirborne(lateral));
    T_ASSERT(S_ImpaleIsAirborne(next_edge));
    T_ASSERT(!S_ImpaleIsAirborne(middle));
    contact_run_to(1200);
    T_ASSERT(S_ImpaleIsAirborne(middle));
    T_ASSERT(!S_ImpaleIsAirborne(far));
    contact_run_to(1300);
    T_ASSERT(S_ImpaleIsAirborne(far));
    T_ASSERT(!S_ImpaleIsAirborne(outside));

    contact_run_to(1900);
    T_FEQ(foot->health.value, 500.0f, 0.001f);
    T_FEQ(mage->health.value, 500.0f, 0.001f);
    contact_run_to(2000);
    T_ASSERT(!S_ImpaleIsAirborne(foot));
    T_FEQ(foot->health.value, 425.0f, 0.001f);
    T_FEQ(mage->health.value, 447.5f, 0.001f);
    contact_run_to(3000);
    T_EQ(G_UnitStatusLevel(mage, CONTACT_BUFF), 0);
    T_EQ(G_UnitStatusLevel(foot, CONTACT_BUFF), 1);
    contact_run_to(4000);
    T_EQ(G_UnitStatusLevel(foot, CONTACT_BUFF), 0);
    T_FEQ(outside->health.value, 500.0f, 0.001f);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
