#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

/* 1.29.2's area spells hit a unit whose collision circle reaches into the area (#1751, hx_geo probe): Footmen
 * (collision 31) 5, 15 and 25 past the edge were hit and 35 past spared. Each case rings the spell's centre with
 * units at the edge plus an offset; a collision of 16 shows the reach is each unit's own, not a constant. */
static char const aspc_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Rng1\"\nC;Y1;X5;K\"Area1\"\n"
    "C;Y1;X6;K\"Dur1\"\nC;Y1;X7;K\"HeroDur1\"\nC;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataB1\"\nC;Y1;X10;K\"DataC1\"\n"
    "C;Y1;X11;K\"DataD1\"\nC;Y1;X12;K\"DataE1\"\nC;Y1;X13;K\"DataF1\"\nC;Y1;X14;K\"Cast1\"\n"
    "C;Y2;X1;K\"AHtc\"\nC;Y2;X2;K\"AHtc\"\nC;Y2;X3;K\"ground,enemy\"\nC;Y2;X5;K300\nC;Y2;X8;K60\n"
    "C;Y3;X1;K\"AOws\"\nC;Y3;X2;K\"AOws\"\nC;Y3;X3;K\"ground,enemy\"\nC;Y3;X5;K250\nC;Y3;X8;K50\n"
    "C;Y11;X1;K\"AOw2\"\nC;Y11;X2;K\"AOw2\"\nC;Y11;X3;K\"ground,enemy\"\nC;Y11;X5;K250\nC;Y11;X8;K50\n"
    "C;Y4;X1;K\"AUfn\"\nC;Y4;X2;K\"AUfn\"\nC;Y4;X3;K\"air,ground,enemy\"\nC;Y4;X4;K800\nC;Y4;X5;K200\nC;Y4;X8;K50\n"
    "C;Y5;X1;K\"AHbz\"\nC;Y5;X2;K\"AHbz\"\nC;Y5;X3;K\"ground,structure,enemy\"\nC;Y5;X4;K800\nC;Y5;X5;K200\n"
    "C;Y5;X8;K1\nC;Y5;X9;K30\nC;Y5;X14;K1\n"
    "C;Y6;X1;K\"AHfs\"\nC;Y6;X2;K\"AHfs\"\nC;Y6;X3;K\"ground,enemy\"\nC;Y6;X4;K800\nC;Y6;X5;K200\nC;Y6;X6;K9\n"
    "C;Y6;X7;K2.67\nC;Y6;X8;K15\nC;Y6;X9;K0.33\nC;Y6;X10;K4\nC;Y6;X11;K1\nC;Y6;X12;K0.75\nC;Y6;X14;K1.33\n"
    "C;Y7;X1;K\"ANrf\"\nC;Y7;X2;K\"ANrf\"\nC;Y7;X3;K\"ground,structure,enemy\"\nC;Y7;X4;K800\nC;Y7;X5;K200\n"
    "C;Y7;X8;K1\nC;Y7;X9;K30\nC;Y7;X14;K1\n"
    "C;Y8;X1;K\"AUdd\"\nC;Y8;X2;K\"AUdd\"\nC;Y8;X3;K\"ground,structure\"\nC;Y8;X4;K800\nC;Y8;X5;K300\nC;Y8;X6;K5\n"
    "C;Y8;X7;K5\nC;Y8;X8;K0.04\n"
    "C;Y9;X1;K\"ANhs\"\nC;Y9;X2;K\"ANhs\"\nC;Y9;X3;K\"air,ground,friend\"\nC;Y9;X4;K800\nC;Y9;X5;K250\n"
    "C;Y9;X8;K40\nC;Y9;X9;K1\nC;Y9;X13;K1\n"
    "C;Y10;X1;K\"ANvc\"\nC;Y10;X2;K\"ANvc\"\nC;Y10;X3;K\"ground,structure,enemy\"\nC;Y10;X4;K800\nC;Y10;X5;K500\n"
    "C;Y10;X9;K1\nC;Y10;X10;K1\nC;Y10;X12;K50\nC;Y10;X13;K0.5\n"
    "E\n";
static UnitAbilities_t const aspc_abilities = { .abilList = "AHtc,AOws,AOw2,AUfn,AHbz,AHfs,ANrf,AUdd,ANhs,ANvc" };

/* One ring unit: how far past the area's edge it stands, its collision, and whether 1.29.2 hits it. */
typedef struct { float past, coll; bool hit; } acsRing_t;
static acsRing_t const aspc_ring[] = {
    { -5.0f, 31.0f, true }, { 5.0f, 31.0f, true }, { 25.0f, 31.0f, true }, { 35.0f, 31.0f, false },
    { 10.0f, 16.0f, true }, { 25.0f, 16.0f, false },
};
#define ACS_RING_COUNT (sizeof(aspc_ring) / sizeof(aspc_ring[0]))

static edict_t *aspc_unit(uint32_t player, vec2_t at, float life) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h','f','o','o'), at.x, at.y);
    u->spawn_time = G_Time(); u->svflags |= SVF_MONSTER; u->s.player = player; u->targtype = TARG_GROUND;
    u->health.max_value = 1000.0f; u->health.value = life;
    u->mana.value = u->mana.max_value = 1000.0f;
    u->stand = unit_stand; unit_stand(u);
    return u;
}

static edict_t *aspc_setup(slkTestData_t **rows, slkTestData_t **old) {
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    *rows = parse_slk_string(aspc_slk); *old = G_SetSLKRows("AbilityData", *rows);
    edict_t *caster = aspc_unit(0, (vec2_t){ 0.0f, 0.0f }, 1000.0f);
    caster->data.UnitAbilities = &aspc_abilities;
    return caster;
}

/* Rings the centre: one unit per row of aspc_ring, 60 degrees apart. */
static void aspc_place(edict_t **ring, vec2_t centre, float area, uint32_t player, float life) {
    FOR_LOOP(i, ACS_RING_COUNT) {
        float const angle = (float)i * (float)M_PI / 3.0f, dist = area + aspc_ring[i].past;
        ring[i] = aspc_unit(player, (vec2_t){ centre.x + cosf(angle) * dist, centre.y + sinf(angle) * dist }, life);
        ring[i]->collision = aspc_ring[i].coll;
    }
}

/* Runs the spell's thinker through its first wave or pulse. */
static void aspc_run(edict_t *caster, uint32_t code, uint32_t steps) {
    edict_t *th = NULL;
    FILTER_EDICTS(ent, ent->owner == caster && ent->think && ent->class_id == code && ent->collision > 0.0f) th = ent;
    T_NOT_NULL(th);
    FOR_LOOP(i, th ? steps : 0) {
        if (!th->inuse) break;
        level.time = MAX(level.time, th->freetime);
        G_RunEntity(th);
    }
}

static void aspc_check(edict_t **ring, float life, cstring_t spell) {
    FOR_LOOP(i, ACS_RING_COUNT) {
        bool const hit = ring[i]->health.value != life;
        if (hit != aspc_ring[i].hit)
            printf("  %s: unit %+.0f past the edge, collision %.0f: hit %d, 1.29.2 %d\n", spell, aspc_ring[i].past,
                   aspc_ring[i].coll, hit, aspc_ring[i].hit);
        T_EQ(hit, aspc_ring[i].hit);
    }
}

static void aspc_done(edict_t *caster, slkTestData_t *rows, slkTestData_t *old) {
    S_SpellCancelChannel(caster);
    G_RunEntities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

TEST(wc3_area_collision, caster_centred_spells_reach_collision) {
    static char const *const codes[] = { "AHtc", "AOws", "AOw2" };
    static float const areas[] = { 300.0f, 250.0f, 250.0f };
    FOR_LOOP(s, 3) {
        slkTestData_t *rows, *old;
        edict_t *caster = aspc_setup(&rows, &old), *ring[ACS_RING_COUNT];
        aspc_place(ring, caster->s.origin2, areas[s], 1, 1000.0f);
        T_ASSERT(S_CastNoTargetSpell(caster, FS_SLKKey(codes[s])));
        aspc_check(ring, 1000.0f, codes[s]);
        aspc_done(caster, rows, old);
    }
}

TEST(wc3_area_collision, frost_nova_splash_reaches_collision) {
    slkTestData_t *rows, *old;
    edict_t *caster = aspc_setup(&rows, &old), *ring[ACS_RING_COUNT];
    edict_t *target = aspc_unit(1, (vec2_t){ 500.0f, 0.0f }, 1000.0f);
    aspc_place(ring, target->s.origin2, 200.0f, 1, 1000.0f);
    T_ASSERT(S_CastUnitTargetSpell(caster, FS_SLKKey("AUfn"), target));
    aspc_check(ring, 1000.0f, "AUfn");
    aspc_done(caster, rows, old);
}

TEST(wc3_area_collision, point_area_spells_reach_collision) {
    static char const *const codes[] = { "AHbz", "AHfs", "ANrf", "AUdd", "ANvc" };
    static float const areas[] = { 200.0f, 200.0f, 200.0f, 300.0f, 500.0f };
    /* Blizzard and Rain of Fire hit after their fall (#1821), Death and Decay and Volcano as cast */
    static uint32_t const steps[] = { 2, 1, 2, 0, 0 };
    FOR_LOOP(s, 5) {
        slkTestData_t *rows, *old;
        edict_t *caster = aspc_setup(&rows, &old), *ring[ACS_RING_COUNT];
        vec2_t const centre = { 600.0f, 0.0f };
        aspc_place(ring, centre, areas[s], 1, 1000.0f);
        T_ASSERT(S_CastPointTargetSpell(caster, FS_SLKKey(codes[s]), &centre));
        if (steps[s]) aspc_run(caster, FS_SLKKey(codes[s]), steps[s]);
        aspc_check(ring, 1000.0f, codes[s]);
        aspc_done(caster, rows, old);
    }
}

TEST(wc3_area_collision, healing_spray_reaches_collision) {
    slkTestData_t *rows, *old;
    edict_t *caster = aspc_setup(&rows, &old), *ring[ACS_RING_COUNT];
    vec2_t const centre = { 600.0f, 0.0f };
    aspc_place(ring, centre, 250.0f, 0, 500.0f);
    T_ASSERT(S_CastPointTargetSpell(caster, FS_SLKKey("ANhs"), &centre));
    aspc_run(caster, FS_SLKKey("ANhs"), 1);
    aspc_check(ring, 500.0f, "ANhs");
    aspc_done(caster, rows, old);
}
#endif
