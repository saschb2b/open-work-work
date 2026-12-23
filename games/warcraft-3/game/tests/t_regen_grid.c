#ifdef BZ_TESTS
/*
 * t_regen_grid.c — a non-hero source's Aoar and Aarm regeneration auras apply on 1.29.2's check grid (#1579,
 * docs/games/warcraft-3/regeneration-auras.md#check-grid).
 *
 * The source checks every 0.5 s on a grid one frame after it spawned, the first time at 0.6 s here (sources spawn at
 * 0). From 2 s on, every fourth grid point each hurt unit in reach gets a
 * 4 s instance of DataA x maximum per second; a unit new in reach gets one at its first check if hurt. Instances of
 * a row without a BuffID stack, a row with one keeps a single instance, and an instance outlasts full life and
 * leaving reach. A hero's aura stays live. Footmen here have 1000 life and 400 mana: one 0.01 instance is 10 life
 * or 4 mana per second.
 */
#include "test.h"
#include "t_utils.h"

#define RGD_FOUNTAIN MAKEFOURCC('A','C','n','r') // Fountain of Health: Aoar, no BuffID, so its instances stack
#define RGD_NAMED MAKEFOURCC('A','o','a','r')    // the base row with BuffID Boar: one instance at a time
#define RGD_MANA MAKEFOURCC('A','N','r','e')     // Fountain of Mana: Aarm, no BuffID
#define RGD_IN 300.0f  // world units; inside the rows' 500 Area
#define RGD_OUT 700.0f // world units; outside it

static char const rgd_slk[] =
    "ID;PWXL;N;EBB;Y6;X8\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Area1\"\nC;Y1;X4;K\"DataA1\"\n"
    "C;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"BuffID1\"\nC;Y1;X7;K\"levels\"\nC;Y1;X8;K\"targs\"\n"
    "C;Y2;X1;K\"ACnr\"\nC;Y2;X2;K\"Aoar\"\nC;Y2;X3;K\"500\"\nC;Y2;X4;K\"0.01\"\nC;Y2;X5;K\"1\"\nC;Y2;X7;K\"1\"\n"
    "C;Y3;X1;K\"Aoar\"\nC;Y3;X2;K\"Aoar\"\nC;Y3;X3;K\"500\"\nC;Y3;X4;K\"0.02\"\nC;Y3;X5;K\"1\"\n"
    "C;Y3;X6;K\"Boar\"\nC;Y3;X7;K\"1\"\n"
    "C;Y4;X1;K\"ANre\"\nC;Y4;X2;K\"Aarm\"\nC;Y4;X3;K\"500\"\nC;Y4;X4;K\"0.01\"\nC;Y4;X5;K\"1\"\nC;Y4;X7;K\"1\"\n"
    "C;Y5;X1;K\"Aarm\"\nC;Y5;X2;K\"Aarm\"\nC;Y5;X7;K\"1\"\n"
    "C;Y6;X1;K\"Boar\"\nC;Y6;X2;K\"Boar\"\nE\n";
static slkTestData_t *rgd_rows, *rgd_old;

static edict_t *rgd_unit(uint32_t code, float x) {
    edict_t *u = alloc_test_unit(code, x, 0);
    u->svflags |= SVF_MONSTER;
    u->targtype = TARG_GROUND;
    u->s.player = 0;
    u->spawn_time = level.time;
    u->health.value = u->health.max_value = 1000.0f;
    u->mana.value = u->mana.max_value = 400.0f;
    return u;
}

static edict_t *rgd_source(uint32_t code, uint32_t aura) {
    edict_t *s = rgd_unit(code, 0);
    s->unit_state->overrides.added[0] = aura;
    ARRAY_COUNT(s->unit_state->overrides.added) = 1;
    return s;
}

static void rgd_setup(void) {
    rgd_rows = parse_slk_string(rgd_slk);
    rgd_old = G_SetSLKRows("AbilityData", rgd_rows);
    reset_entities();
    setup_test_world();
    level.time = 0;
}

static void rgd_done(void) {
    G_SetSLKRows("AbilityData", rgd_old);
    free_slk_rows(rgd_rows);
}

/* Every frame up to `until` (ms), each unit runs its grid as monster_think does through S_UpdateUnitPassiveEffects. */
static void rgd_run(uint32_t until) {
    while (level.time < until) {
        level.time += FRAMETIME;
        FILTER_EDICTS(e, e->inuse && (e->svflags & SVF_MONSTER)) S_UpdateUnitPassiveEffects(e);
    }
}

/* foh1, units 6-11: in reach at full life, hurt later, nothing until the 2 s check, then a second instance 2 s on. */
TEST(wc3_regen_grid, a_hurt_unit_in_reach_waits_for_the_two_second_check) {
    rgd_setup();
    rgd_source(MAKEFOURCC('h','f','o','o'), RGD_FOUNTAIN);
    edict_t *u = rgd_unit(MAKEFOURCC('h','f','o','o'), RGD_IN);
    rgd_run(700); /* the first check, at 600, finds it at full life */
    u->health.value = 500.0f;
    rgd_run(2000);
    T_FEQ(S_RegenerationHealthAura(u), 0.0f, 0.001f);
    rgd_run(2100);
    T_FEQ(S_RegenerationHealthAura(u), 10.0f, 0.001f);
    rgd_run(4000);
    T_FEQ(S_RegenerationHealthAura(u), 10.0f, 0.001f);
    rgd_run(4100);
    T_FEQ(S_RegenerationHealthAura(u), 20.0f, 0.001f);
    rgd_run(6100);
    T_FEQ(S_RegenerationHealthAura(u), 20.0f, 0.001f);
    rgd_done();
}

/* foh1, units 0-5 and 12-17: a hurt unit moved or made in reach gets its instance at the next 0.5 s check. */
TEST(wc3_regen_grid, a_newcomer_starts_at_the_next_half_second_check) {
    rgd_setup();
    rgd_source(MAKEFOURCC('h','f','o','o'), RGD_FOUNTAIN);
    edict_t *u = rgd_unit(MAKEFOURCC('h','f','o','o'), RGD_OUT), *late;
    u->health.value = 500.0f;
    rgd_run(1200);
    T_FEQ(S_RegenerationHealthAura(u), 0.0f, 0.001f);
    u->s.origin2.x = RGD_IN;
    rgd_run(1500);
    T_FEQ(S_RegenerationHealthAura(u), 0.0f, 0.001f);
    rgd_run(1600);
    T_FEQ(S_RegenerationHealthAura(u), 10.0f, 0.001f);
    rgd_run(2100);
    T_FEQ(S_RegenerationHealthAura(u), 20.0f, 0.001f);
    rgd_run(2300);
    late = rgd_unit(MAKEFOURCC('h','f','o','o'), -RGD_IN);
    late->health.value = 500.0f;
    rgd_run(2500);
    T_FEQ(S_RegenerationHealthAura(late), 0.0f, 0.001f);
    rgd_run(2600);
    T_FEQ(S_RegenerationHealthAura(late), 10.0f, 0.001f);
    rgd_done();
}

/* foh6: Aoar on a Farm (BuffID Boar) gave one steady DataA x maximum, never a second instance. */
TEST(wc3_regen_grid, a_row_with_a_buff_keeps_one_instance) {
    rgd_setup();
    rgd_source(MAKEFOURCC('h','f','o','o'), RGD_NAMED);
    edict_t *u = rgd_unit(MAKEFOURCC('h','f','o','o'), RGD_IN);
    rgd_run(700);
    u->health.value = 500.0f;
    rgd_run(2000);
    T_FEQ(S_RegenerationHealthAura(u), 0.0f, 0.001f);
    rgd_run(2100);
    T_FEQ(S_RegenerationHealthAura(u), 20.0f, 0.001f);
    rgd_run(6100);
    T_FEQ(S_RegenerationHealthAura(u), 20.0f, 0.001f);
    rgd_done();
}

/* foh7: two fountains' instances add up, each on its own phase from its spawn; two Aoar sources share one instance. */
TEST(wc3_regen_grid, two_sources_add_up_on_their_own_phases_and_two_named_share_one) {
    rgd_setup();
    rgd_source(MAKEFOURCC('h','f','o','o'), RGD_FOUNTAIN);
    edict_t *u = rgd_unit(MAKEFOURCC('h','f','o','o'), RGD_IN), *v;
    rgd_run(300);
    rgd_source(MAKEFOURCC('h','f','o','o'), RGD_FOUNTAIN)->s.origin2.x = 2 * RGD_IN; /* checks at 900, 1400, ... */
    rgd_run(1000);
    u->health.value = 500.0f;
    rgd_run(2100);
    T_FEQ(S_RegenerationHealthAura(u), 10.0f, 0.001f);
    rgd_run(2400);
    T_FEQ(S_RegenerationHealthAura(u), 20.0f, 0.001f);
    rgd_run(4400);
    T_FEQ(S_RegenerationHealthAura(u), 40.0f, 0.001f);
    rgd_done();
    rgd_setup();
    rgd_source(MAKEFOURCC('h','f','o','o'), RGD_NAMED);
    rgd_source(MAKEFOURCC('h','f','o','o'), RGD_NAMED)->s.origin2.x = 2 * RGD_IN;
    v = rgd_unit(MAKEFOURCC('h','f','o','o'), RGD_IN);
    v->health.value = 500.0f;
    rgd_run(4100);
    T_FEQ(S_RegenerationHealthAura(v), 20.0f, 0.001f);
    rgd_done();
}

/* foh2-foh4: an instance keeps running at full life and out of reach until its 4 s end. */
TEST(wc3_regen_grid, an_instance_outlasts_full_life_and_leaving_reach) {
    rgd_setup();
    rgd_source(MAKEFOURCC('h','f','o','o'), RGD_FOUNTAIN);
    edict_t *u = rgd_unit(MAKEFOURCC('h','f','o','o'), RGD_IN);
    u->health.value = 500.0f;
    rgd_run(600);
    T_FEQ(S_RegenerationHealthAura(u), 10.0f, 0.001f);
    u->health.value = u->health.max_value;
    rgd_run(1200);
    T_FEQ(S_RegenerationHealthAura(u), 10.0f, 0.001f);
    u->health.value = 500.0f;
    u->s.origin2.x = RGD_OUT;
    rgd_run(4500);
    T_FEQ(S_RegenerationHealthAura(u), 10.0f, 0.001f);
    rgd_run(4600);
    T_FEQ(S_RegenerationHealthAura(u), 0.0f, 0.001f);
    rgd_done();
}

/* Hero-carried rows were not measured on the grid and stay on the live two-second refresh. */
TEST(wc3_regen_grid, a_hero_source_stays_live) {
    rgd_setup();
    edict_t *hero = rgd_source(FS_SLKKey("Hpal"), RGD_FOUNTAIN);
    edict_t *u = rgd_unit(MAKEFOURCC('h','f','o','o'), RGD_IN);
    T_ASSERT(G_UnitIsHero(hero));
    rgd_run(300);
    u->health.value = 500.0f;
    T_FEQ(S_RegenerationHealthAura(u), 10.0f, 0.001f);
    rgd_done();
}

/* foh4: Fountain of Mana stacks like Fountain of Health, and a unit short of mana from the start gets nothing at the
 * source's first grid point, one frame in, but its first instance half a second later. */
TEST(wc3_regen_grid, the_mana_aura_stacks_on_the_same_grid) {
    rgd_setup();
    rgd_source(MAKEFOURCC('h','f','o','o'), RGD_MANA);
    edict_t *u = rgd_unit(MAKEFOURCC('h','f','o','o'), RGD_IN);
    u->mana.value = 100.0f;
    rgd_run(500);
    T_FEQ(S_RegenerationManaAura(u), 0.0f, 0.001f);
    rgd_run(600);
    T_FEQ(S_RegenerationManaAura(u), 4.0f, 0.001f);
    rgd_run(2100);
    T_FEQ(S_RegenerationManaAura(u), 8.0f, 0.001f);
    rgd_done();
}

/* #3236, held-ticks.j: a pause stops the time of the instances but not the checks that give new ones, so they pile up. After
 * the pause each runs out its rest. Here a paused unit at a Fountain healed as slowly as any other. */
TEST(wc3_regen_grid, a_paused_unit_keeps_every_instance) {
    rgd_setup();
    rgd_source(MAKEFOURCC('h','f','o','o'), RGD_FOUNTAIN);
    edict_t *u = rgd_unit(MAKEFOURCC('h','f','o','o'), RGD_IN);
    u->health.value = 100.0f, u->health.max_value = 1000.0f;
    rgd_run(3000);
    float const free = S_RegenerationHealthAura(u);
    G_SetUnitFlag(u, UNIT_FLAG_SCRIPT_PAUSED, true);
    rgd_run(6500);
    T_FEQ(S_RegenerationHealthAura(u), free + 20.0f, 0.001f); /* the checks at 4 and 6 s, and none of the old ones ended */
    G_SetUnitFlag(u, UNIT_FLAG_SCRIPT_PAUSED, false);
    rgd_run(11500);
    T_FEQ(S_RegenerationHealthAura(u), 20.0f, 0.001f); /* the last two checks' again */
    rgd_done();
}

/* Instances and who was in reach at the last check come back from a save: no contact instance after loading. */
TEST(wc3_save, regen_grid_instances_round_trip) {
    cstring_t path = Test_TempPath("regen-grid.bin");
    rgd_setup();
    rgd_source(MAKEFOURCC('h','f','o','o'), RGD_FOUNTAIN);
    uint32_t const index = rgd_unit(MAKEFOURCC('h','f','o','o'), RGD_IN)->s.number;
    rgd_run(700);
    g_edicts[index].health.value = 500.0f;
    rgd_run(2100);
    T_ASSERT(WriteGame(path));
    T_ASSERT(ReadGame(path));
    remove(path);
    T_NOT_NULL(G_GetRegenGrid(g_edicts + index));
    T_FEQ(S_RegenerationHealthAura(g_edicts + index), 10.0f, 0.001f);
    rgd_run(2600);
    T_FEQ(S_RegenerationHealthAura(g_edicts + index), 10.0f, 0.001f);
    rgd_run(4100);
    T_FEQ(S_RegenerationHealthAura(g_edicts + index), 20.0f, 0.001f);
    rgd_done();
}
#endif
