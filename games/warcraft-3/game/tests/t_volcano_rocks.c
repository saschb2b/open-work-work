#ifdef BZ_TESTS
/*
 * t_volcano_rocks.c - Volcano throws rocks in rings; each rock is its own small blast, and a unit takes one a wave.
 *
 * 1.29.2 measured (tools/parity/probes/volcano-grid.j and volcano-grid4.j, grids of Footmen, collision 31): a wave is
 * a centre rock and DataA rings at about 145/290/435 of Area 500 with 1/5/6/10 rocks, leaving 0.93-2.67 s after the
 * wave starts. A rock deals DataE within about 101 of a Footman's centre and DataE x DataF out to about 171; a unit
 * carrying BNva, which the rock that hits it gives it for DataC, takes nothing. The channel ends DataB x DataC
 * after EFFECT. The engine hit every unit in Area at once at EFFECT, full inside Area/2 (#1833).
 */
#include "t_utils.h"
#include "../g_local.h"
#include "../game/skills/s_skills.h"

#define VR_LIFE 500.0f // hit points; every unit's life, well above the rocks' damage
#define VR_FULL 40.0f // damage; fixture DataE, not stock 100
#define VR_HALF 10.0f // damage; DataE x fixture DataF 0.25, not stock 0.5
#define VR_BUILDING 3.0f // factor; fixture DataD, not stock 2
#define VR_INTERVAL 4000u // milliseconds; fixture DataC, not stock 5
#define VR_WAVES 2u // waves; fixture DataB, not stock 8
#define VR_COLLISION 31.0f // map units; a Footman's collision, the measured reach adds it
#define VR_LAUNCH_FIRST 900u // milliseconds; a wave's first rock leaves this long after the wave starts
#define VR_LAUNCH_LAST 2650u // milliseconds; and its last by this long (0.93..2.67 s measured)
#define VR_START 1000u // milliseconds; level.time when the test casts

static char const vr_format[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Cost1\"\n"
    "C;Y1;X6;K\"Rng1\"\nC;Y1;X7;K\"Dur1\"\nC;Y1;X8;K\"HeroDur1\"\nC;Y1;X9;K\"Area1\"\nC;Y1;X10;K\"DataA1\"\n"
    "C;Y1;X11;K\"DataB1\"\nC;Y1;X12;K\"DataC1\"\nC;Y1;X13;K\"DataD1\"\nC;Y1;X14;K\"DataE1\"\nC;Y1;X15;K\"DataF1\"\n"
    "C;Y1;X16;K\"BuffID1\"\n"
    "C;Y2;X1;K\"ANvc\"\nC;Y2;X2;K\"ANvc\"\nC;Y2;X3;K1\nC;Y2;X4;K\"ground,structure,notself\"\nC;Y2;X5;K0\n"
    "C;Y2;X6;K800\nC;Y2;X7;K1\nC;Y2;X8;K1\nC;Y2;X9;K500\nC;Y2;X10;K%u\nC;Y2;X11;K2\nC;Y2;X12;K4\nC;Y2;X13;K3\n"
    "C;Y2;X14;K40\nC;Y2;X15;K0.25\nC;Y2;X16;K\"BNvc,BNva\"\nE\n";
static UnitBalance_t const vr_unit = { .maxHealth = 500, .healthRegenType = "none" };
static UnitBalance_t const vr_hero = { .maxHealth = 500, .strength = 20, .healthRegenType = "none" };
static UnitBalance_t const vr_building = { .maxHealth = 500, .isBuilding = true, .healthRegenType = "none" };

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *caster;
} vrFix_t;

static edict_t *vr_spawn(uint32_t class_id, uint32_t player, float x, float y, UnitBalance_t const *bal) {
    edict_t *ent = alloc_test_unit(class_id, x, y);
    ent->svflags |= SVF_MONSTER; ent->s.player = player;
    ent->targtype = bal->isBuilding ? TARG_STRUCTURE : TARG_GROUND;
    ent->health.value = ent->health.max_value = VR_LIFE;
    ent->collision = VR_COLLISION;
    ent->data.UnitBalance = (UnitBalance_t *)bal;
    return ent;
}

/* Installs Volcano with `rings` as DataA and a Firelord stand-in for player 0 at (0, -700). */
static void vr_setup(vrFix_t *fix, uint32_t rings) {
    char slk[sizeof(vr_format) + 16];
    snprintf(slk, sizeof(slk), vr_format, rings);
    fix->rows = parse_slk_string(slk), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    reset_entities(); setup_test_world(); level.time = VR_START; memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman; /* players 0 and 1 are enemies */
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    fix->caster = vr_spawn(MAKEFOURCC('H','p','a','l'), 0, 0, -700, &vr_hero);
    fix->caster->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','N','v','c'), .level = 1);
}

static void vr_done(vrFix_t *fix) {
    reset_entities();
    G_SetSLKRows("AbilityData", fix->old); free_slk_rows(fix->rows);
}

static uint32_t vr_rocks(edict_t **out, uint32_t max) {
    uint32_t n = 0;
    FILTER_EDICTS(ent, ent->think == volcano_rock_launch) { if (n < max) out[n] = ent; n++; }
    return n;
}

static void vr_frame(void) { level.time += FRAMETIME, level.framenum++, G_RunEntities(); }

/* DataA 0 is the centre rock alone: around where it lands, DataE out to 70 plus the unit's collision, DataE x DataF
 * out to 140 plus it, DataD times that on a building, and nothing beyond; it leaves within the launch window. */
TEST(wc3_volcano_rocks, one_rock_full_near_half_farther) {
    vrFix_t fix;
    edict_t *rock[4], *full, *half, *spared, *bldg;
    uint32_t first = 0;
    vec2_t p;
    vr_setup(&fix, 0);
    T_ASSERT(S_CastPointTargetSpell(fix.caster, MAKEFOURCC('A','N','v','c'), &(vec2_t){ 0, 0 }));
    T_EQ(vr_rocks(rock, 4), 1u);
    p = rock[0]->s.origin2;
    T_ASSERT(Vector2_len(&p) <= 25.0f);
    T_ASSERT(rock[0]->freetime >= VR_START + VR_LAUNCH_FIRST && rock[0]->freetime <= VR_START + VR_LAUNCH_LAST);
    full = vr_spawn(MAKEFOURCC('h','f','o','o'), 1, p.x + 70.0f + VR_COLLISION - 5.0f, p.y, &vr_unit);
    half = vr_spawn(MAKEFOURCC('h','f','o','o'), 1, p.x, p.y + 140.0f + VR_COLLISION - 5.0f, &vr_unit);
    spared = vr_spawn(MAKEFOURCC('h','f','o','o'), 1, p.x - 140.0f - VR_COLLISION - 5.0f, p.y, &vr_unit);
    bldg = vr_spawn(MAKEFOURCC('h','b','a','r'), 1, p.x, p.y - 60.0f, &vr_building);
    T_FEQ(full->health.value, VR_LIFE, 0.001f); /* nothing lands at the cast */
    while (level.time < VR_START + VR_LAUNCH_LAST + FRAMETIME) {
        vr_frame();
        if (!first && full->health.value < VR_LIFE) first = level.time;
    }
    T_ASSERT(first >= VR_START + VR_LAUNCH_FIRST);
    T_FEQ(full->health.value, VR_LIFE - VR_FULL, 0.001f);
    T_FEQ(half->health.value, VR_LIFE - VR_HALF, 0.001f);
    T_FEQ(spared->health.value, VR_LIFE, 0.001f);
    T_FEQ(bldg->health.value, VR_LIFE - VR_FULL * VR_BUILDING, 0.001f);
    T_ASSERT(unit_findstatus(full, FS_SLKKey("BNva")) != NULL);
    T_ASSERT(!unit_findstatus(spared, FS_SLKKey("BNva")));
    vr_done(&fix);
}

/* Stock DataA 3: a centre rock and 5, 6 and 10 rocks on rings about 145, 290 and 435 from the point (Area 500),
 * every one leaving inside the launch window. */
TEST(wc3_volcano_rocks, stock_rings) {
    vrFix_t fix;
    edict_t *rock[64];
    uint32_t n, ring[4] = {0};
    vr_setup(&fix, 3);
    T_ASSERT(S_CastPointTargetSpell(fix.caster, MAKEFOURCC('A','N','v','c'), &(vec2_t){ 0, 0 }));
    n = vr_rocks(rock, 64);
    T_EQ(n, 22u);
    FOR_LOOP(i, MIN(n, 64u)) {
        float const d = Vector2_len(&rock[i]->s.origin2);
        T_ASSERT(rock[i]->freetime >= VR_START + VR_LAUNCH_FIRST && rock[i]->freetime <= VR_START + VR_LAUNCH_LAST);
        if (d <= 25.0f) ring[0]++;
        else if (fabsf(d - 145.0f) <= 30.5f) ring[1]++;
        else if (fabsf(d - 290.0f) <= 30.5f) ring[2]++;
        else if (fabsf(d - 435.0f) <= 30.5f) ring[3]++;
    }
    T_EQ(ring[0], 1u); T_EQ(ring[1], 5u); T_EQ(ring[2], 6u); T_EQ(ring[3], 10u);
    vr_done(&fix);
}

/* A packed crowd near the point: rocks overlap, but each unit takes one rock in the wave, and then carries BNva. */
TEST(wc3_volcano_rocks, one_rock_a_wave) {
    vrFix_t fix;
    edict_t *crowd[25];
    float life[25];
    uint32_t hits[25] = {0};
    vr_setup(&fix, 3);
    FOR_LOOP(i, 25) crowd[i] = vr_spawn(MAKEFOURCC('h','f','o','o'), 1, -120.0f + 60.0f * (i % 5), -120.0f + 60.0f * (i / 5), &vr_unit);
    FOR_LOOP(i, 25) life[i] = VR_LIFE;
    T_ASSERT(S_CastPointTargetSpell(fix.caster, MAKEFOURCC('A','N','v','c'), &(vec2_t){ 0, 0 }));
    while (level.time < VR_START + VR_INTERVAL) {
        vr_frame();
        FOR_LOOP(i, 25) {
            if (crowd[i]->health.value < life[i] - 0.01f) {
                float const lost = life[i] - crowd[i]->health.value;
                hits[i]++;
                T_ASSERT(fabsf(lost - VR_FULL) < 0.01f || fabsf(lost - VR_HALF) < 0.01f);
            }
            life[i] = crowd[i]->health.value;
        }
    }
    FOR_LOOP(i, 25) {
        T_EQ(hits[i], 1u); /* every unit of the crowd is in some rock's reach */
        T_ASSERT(unit_findstatus(crowd[i], FS_SLKKey("BNva")) != NULL);
    }
    vr_done(&fix);
}

/* The channel lasts DataB x DataC after EFFECT: the last wave throws its rocks, and the channel ends one interval
 * after that wave starts. */
TEST(wc3_volcano_rocks, the_channel_outlasts_the_last_wave) {
    vrFix_t fix;
    edict_t *rock[4];
    uint32_t waves = 0, ended = 0, before = 0;
    vr_setup(&fix, 0);
    T_ASSERT(S_CastPointTargetSpell(fix.caster, MAKEFOURCC('A','N','v','c'), &(vec2_t){ 0, 0 }));
    before = vr_rocks(rock, 4), waves = before;
    while (level.time < VR_START + VR_WAVES * VR_INTERVAL + 1000u) {
        uint32_t const now = (vr_frame(), vr_rocks(rock, 4));
        if (now > before) waves++;
        before = now;
        if (!ended && (!G_GetChannel(fix.caster) || !G_GetChannel(fix.caster)->code)) ended = level.time;
    }
    T_EQ(waves, VR_WAVES);
    T_EQ(ended, VR_START + VR_WAVES * VR_INTERVAL);
    vr_done(&fix);
}

/* A save keeps a waiting rock: its callback, launch time, point, level and the wave it waits on. (The fixture's
 * hand-set unit data is not saved, so the loaded world is not played on.) */
TEST(wc3_volcano_rocks, a_save_keeps_the_rocks) {
    cstring_t path = Test_TempPath("volcano-rocks.bin");
    vrFix_t fix;
    edict_t *rock[4], *wave;
    edict_t saved;
    vr_setup(&fix, 0);
    T_ASSERT(S_CastPointTargetSpell(fix.caster, MAKEFOURCC('A','N','v','c'), &(vec2_t){ 0, 0 }));
    T_EQ(vr_rocks(rock, 4), 1u);
    saved = *rock[0], wave = rock[0]->goalentity;
    T_NOT_NULL(wave);
    T_ASSERT(WriteGame(path));
    rock[0]->freetime = 0, rock[0]->goalentity = NULL, rock[0]->think = NULL;
    T_ASSERT(ReadGame(path));
    T_EQ(vr_rocks(rock, 4), 1u);
    T_EQ(rock[0]->freetime, saved.freetime);
    T_EQ(rock[0]->goalentity, wave);
    T_EQ(rock[0]->resources, wave ? wave->serial : 0u);
    T_EQ(rock[0]->damage, saved.damage);
    T_FEQ(rock[0]->s.origin2.x, saved.s.origin2.x, 0.001f);
    T_FEQ(rock[0]->s.origin2.y, saved.s.origin2.y, 0.001f);
    T_EQ(rock[0]->owner, fix.caster);
    remove(path);
    vr_done(&fix);
}

#endif
