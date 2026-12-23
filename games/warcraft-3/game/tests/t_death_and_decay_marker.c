#ifdef BZ_TESTS

#include "test.h"
#include "t_utils.h"
#include "t_channel_clock.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define DECAY_ABILITY MAKEFOURCC('A', 'U', 'd', 'd')
#define DECAY_BUFF MAKEFOURCC('B', 'U', 'd', 'd')

static char const decay_slk[] =
    "ID;PWXL;N;EBB;Y2;X10\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Rng1\"\n"
    "C;Y1;X5;K\"Area1\"\nC;Y1;X6;K\"Dur1\"\nC;Y1;X7;K\"HeroDur1\"\nC;Y1;X8;K\"DataA1\"\n"
    "C;Y1;X9;K\"DataB1\"\nC;Y1;X10;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AUdd\"\nC;Y2;X2;K\"AUdd\"\nC;Y2;X3;K\"air,ground,structure,ward\"\nC;Y2;X4;K1000\n"
    "C;Y2;X5;K300\nC;Y2;X6;K35\nC;Y2;X7;K35\nC;Y2;X8;K0.04\nC;Y2;X9;K1\nC;Y2;X10;K\"BUdd\"\nE\n";

static UnitAbilities_t const decay_abilities = { .abilList = "AUdd" };

static edict_t *decay_unit(uint32_t code, uint32_t player, float x) {
    edict_t *unit = alloc_test_unit(code, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = 2000.0f;
    unit->stand = unit_stand;
    unit->die = unit_die;
    unit->movetype = MOVETYPE_NONE;
    return unit;
}

static edict_t *decay_caster(float x) {
    edict_t *lich = decay_unit(MAKEFOURCC('U', 'l', 'i', 'c'), 0, x);
    lich->mana.value = lich->mana.max_value = 1000.0f;
    lich->data.UnitAbilities = &decay_abilities;
    lich->unit_state->ranks[0] = MAKE(heroability_t, .code = DECAY_ABILITY, .level = 1);
    unit_stand(lich);
    return lich;
}

TEST(wc3_death_and_decay_marker, refreshes_membership_between_damage_pulses_and_clears_on_stop) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(decay_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *lich = decay_caster(0);
    edict_t *foot = decay_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 100);
    edict_t *tower = decay_unit(MAKEFOURCC('h', 'w', 't', 'w'), 1, 150);
    edict_t *outside = decay_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 500);
    edict_t *thinker = NULL;
    tower->targtype = TARG_STRUCTURE;
    tower->s.flags |= EF_BUILDING;

    G_SeedRandom(1);
    T_ASSERT(S_CastPointTargetSpell(lich, DECAY_ABILITY, &lich->s.origin2));
    FILTER_EDICTS(ent, ent->think == death_and_decay_think && ent->owner == lich) { thinker = ent; break; }
    T_NOT_NULL(thinker);
    T_EQ(G_UnitStatusLevel(lich, DECAY_BUFF), 1);
    T_EQ(G_UnitStatusLevel(foot, DECAY_BUFF), 1);
    T_EQ(G_UnitStatusLevel(tower, DECAY_BUFF), 1);
    T_EQ(G_UnitStatusLevel(outside, DECAY_BUFF), 0);
    T_FEQ(foot->health.value, 2000.0f, 0.01f);
    T_FEQ(tower->health.value, 2000.0f, 0.01f);

    if (thinker) {
        foot->s.origin2.x = 500;
        channel_test_ticks(4);
        T_FEQ(foot->health.value, 1920.0f, 0.01f); /* Still a member until the scan. */
        death_and_decay_think(thinker);
        T_EQ(G_UnitStatusLevel(foot, DECAY_BUFF), 1);
        channel_test_ticks(1);
        death_and_decay_think(thinker);
        T_EQ(G_UnitStatusLevel(foot, DECAY_BUFF), 0);
        foot->s.origin2.x = 100;
        channel_test_ticks(4);
        T_FEQ(tower->health.value, 1920.0f, 0.01f);
        death_and_decay_think(thinker);
        T_EQ(G_UnitStatusLevel(foot, DECAY_BUFF), 0);
        T_FEQ(foot->health.value, 1920.0f, 0.01f);
        channel_test_ticks(1);
        death_and_decay_think(thinker);
        T_EQ(G_UnitStatusLevel(foot, DECAY_BUFF), 1);
        T_FEQ(foot->health.value, 1920.0f, 0.01f);
        channel_test_ticks(10);
        T_FEQ(foot->health.value, 1840.0f, 0.01f);
        S_SpellCancelChannel(lich);
        T_EQ(G_UnitStatusLevel(lich, DECAY_BUFF), 0);
        T_EQ(G_UnitStatusLevel(foot, DECAY_BUFF), 0);
        T_EQ(G_UnitStatusLevel(tower, DECAY_BUFF), 0);
        death_and_decay_think(thinker);
        channel_test_ticks(10);
        T_FEQ(foot->health.value, 1840.0f, 0.01f);
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_death_and_decay_marker, reload_keeps_overlapping_casts_independent_until_death_and_expiry) {
    cstring_t file = Test_TempPath("wc3-save-death-and-decay-marker.bin");
    reset_entities();
    setup_test_world();
    level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(decay_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *first = decay_caster(-100);
    edict_t *second = decay_caster(100);
    edict_t *foot = decay_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 0);
    edict_t *first_thinker = NULL, *second_thinker = NULL;
    vec2_t point = { 0, 0 };

    G_SeedRandom(846);
    T_ASSERT(S_CastPointTargetSpell(first, DECAY_ABILITY, &point));
    T_ASSERT(S_CastPointTargetSpell(second, DECAY_ABILITY, &point));
    FILTER_EDICTS(ent, ent->think == death_and_decay_think) {
        if (ent->owner == first) first_thinker = ent;
        if (ent->owner == second) second_thinker = ent;
    }
    T_NOT_NULL(first_thinker);
    T_NOT_NULL(second_thinker);
    if (first_thinker && second_thinker) {
        T_ASSERT(WriteGame(file));
        T_ASSERT(ReadGame(file));
        T_NOT_NULL(unit_findstatussource(foot, DECAY_BUFF, first_thinker));
        T_NOT_NULL(unit_findstatussource(foot, DECAY_BUFF, second_thinker));
        T_FEQ(foot->health.value, 2000.0f, .01f);
        /* Of two casts 1.29.2 lets the first one alone hurt a unit until it ends (pulse-stack.j, #3202). */
        channel_test_ticks(10);
        T_FEQ(foot->health.value, 1920.0f, .01f);

        unit_die(first, foot);
        T_EQ(G_UnitStatusLevel(first, DECAY_BUFF), 0);
        death_and_decay_think(first_thinker);
        T_NULL(unit_findstatussource(foot, DECAY_BUFF, first_thinker));
        T_NOT_NULL(unit_findstatussource(foot, DECAY_BUFF, second_thinker));
        channel_test_ticks(10);
        T_FEQ(foot->health.value, 1840.0f, .01f);

        level.time = second_thinker->spawn_time;
        death_and_decay_think(second_thinker);
        T_EQ(G_UnitStatusLevel(foot, DECAY_BUFF), 0);
        T_EQ(G_UnitStatusLevel(second, DECAY_BUFF), 0);
        T_FEQ(foot->health.value, 1840.0f, 0.01f);
    }
    remove(file);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
