#ifdef BZ_TESTS

/* Cluster Rockets' waves and its channel (issue #1386). 1.29.2 (build/retail/crock*.j, a Tinker ordered by script to
 * rocket a paused enemy Footman): with DataB (the interval) 0.25 s and DataF (the duration) 1.01 s the Footman lost
 * DataA at 0.81, 1.06, 1.31 and 1.56 s after EFFECT and ENDCAST came at 2.29 s; 189 or 700 away, the same within a
 * tick. With DataB 0.5, two waves (DataF / DataB, rounded down) and ENDCAST at 2.29 s; with DataF 2, eight waves and
 * ENDCAST at 3.28 s. So, as Healing Spray (whose class derives from it), wave k lands at EFFECT + 0.79 + k * DataB and
 * the channel ends at EFFECT + 1.27 + waves * DataB. A stop 0.47 s after EFFECT ended the cast at once (ENDCAST, no
 * FINISH) and no wave landed. The engine ended the cast 0.5 s after EFFECT and its waves went on regardless. */

#include "t_utils.h"

#define CRWT_START 1000u // milliseconds; level.time when the test orders
#define CRWT_LIFE 400.0f // hit points; the target's, well above every wave's damage
#define CRWT_DAMAGE 10.0f // hit points; DataA, each wave's damage
#define CRWT_INTERVAL 0.5f // seconds; DataB, non-stock (stock 0.25) so the interval is read from the data
#define CRWT_WAVES 3u // waves; DataF 1.6 / DataB 0.5, rounded down
#define CRWT_FRAMES 60u // frames; 6 s, past the channel's end
#define CRWT_STOP_MS 400u // milliseconds; after EFFECT, before the first wave (retail's stop came 0.47 s after it)

static char const crwt_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Rng1\"\n"
    "C;Y1;X6;K\"Area1\"\nC;Y1;X7;K\"DataA1\"\nC;Y1;X8;K\"DataB1\"\nC;Y1;X9;K\"DataC1\"\nC;Y1;X10;K\"DataD1\"\n"
    "C;Y1;X11;K\"DataE1\"\nC;Y1;X12;K\"DataF1\"\nC;Y1;X13;K\"Cost1\"\nC;Y1;X14;K\"BuffID1\"\n"
    "C;Y2;X1;K\"ANcs\"\nC;Y2;X2;K\"ANcs\"\nC;Y2;X3;K1\nC;Y2;X4;K\"air,ground,enemy,neutral,structure\"\nC;Y2;X5;K800\n"
    "C;Y2;X6;K200\nC;Y2;X7;K10\nC;Y2;X8;K0.5\nC;Y2;X9;K6\nC;Y2;X10;K105\nC;Y2;X11;K1\nC;Y2;X12;K1.6\n"
    "C;Y2;X13;K70\nC;Y2;X14;K\"BNcs\"\nE\n";
static char const crwt_profile[] = "[ANcs]\nOrder=clusterrockets\n";
static UnitAbilities_t const crwt_spells = { .abilList = "ANcs" };
static UnitBalance_t crwt_balance = { .maxHealth = 400, .healthRegenType = "none" }; /* only the waves change life */

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *caster, *foe;
    uint32_t from, times[512];
} crwtFix_t;

static edict_t *crwt_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ent->spawn_time = G_Time(); ent->svflags |= SVF_MONSTER; ent->s.player = player; ent->targtype = TARG_GROUND;
    ent->health.max_value = ent->health.value = CRWT_LIFE;
    ent->data.UnitBalance = &crwt_balance;
    ent->mana.value = ent->mana.max_value = 500.0f;
    ent->stand = unit_stand; ent->die = unit_die; unit_stand(ent);
    return ent;
}

/* Orders the rockets at a paused-still enemy and stamps the events the order published with its level.time. */
static void crwt_setup(crwtFix_t *fix) {
    reset_entities(); setup_test_world(); level.time = CRWT_START;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman; /* players 0 and 1 are enemies */
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(crwt_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(crwt_profile));
    fix->caster = crwt_unit(0, 0), fix->foe = crwt_unit(1, 300);
    fix->caster->data.UnitAbilities = &crwt_spells;
    fix->from = level.events.write;
    T_ASSERT(unit_issueorder(fix->caster, "clusterrockets", &fix->foe->s.origin2));
    for (uint32_t i = fix->from; i < level.events.write && i - fix->from < 512; i++) fix->times[i - fix->from] = level.time;
}

/* Runs one frame and stamps the events it published. */
static void crwt_frame(crwtFix_t *fix) {
    uint32_t const before = level.events.write;
    level.time += FRAMETIME, level.framenum++;
    G_RunEntities();
    for (uint32_t i = before; i < level.events.write && i - fix->from < 512; i++) fix->times[i - fix->from] = level.time;
}

/* The first queued event of `type` for `unit` since the order, as a level.time, or 0. */
static uint32_t crwt_event_time(crwtFix_t const *fix, EVENTTYPE type) {
    for (uint32_t i = fix->from; i < level.events.write; i++)
        if (G_QueuedEvent(i)->type == type && G_QueuedEvent(i)->edict == fix->caster) return fix->times[i - fix->from];
    return 0;
}

static void crwt_done(crwtFix_t *fix) {
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
}

TEST(wc3_cluster_rockets_waves, waves_land_late_by_the_interval_and_the_channel_outlasts_them) {
    crwtFix_t fix = {0};
    uint32_t hits[8] = {0}, nhit = 0, effect, endcast;
    float life;

    crwt_setup(&fix);
    life = fix.foe->health.value;
    T_FEQ(life, CRWT_LIFE, 0.001f); /* nothing lands at the cast */
    FOR_LOOP(f, CRWT_FRAMES) {
        crwt_frame(&fix);
        if (fix.foe->health.value < life - CRWT_DAMAGE * 0.5f && nhit < 8) hits[nhit++] = level.time;
        life = fix.foe->health.value;
    }
    effect = crwt_event_time(&fix, EVENT_PLAYER_UNIT_SPELL_EFFECT);
    endcast = crwt_event_time(&fix, EVENT_PLAYER_UNIT_SPELL_ENDCAST);
    T_ASSERT(effect != 0);
    T_EQ(nhit, CRWT_WAVES);
    FOR_LOOP(k, MIN(nhit, CRWT_WAVES)) {
        /* wave k at EFFECT + 0.79 + k * DataB, on the first frame at or after it */
        uint32_t const due = effect + 790u + (uint32_t)(k * CRWT_INTERVAL * 1000.0f);
        T_ASSERT(hits[k] >= due && hits[k] < due + FRAMETIME);
    }
    {
        uint32_t const due = effect + 1270u + (uint32_t)(CRWT_WAVES * CRWT_INTERVAL * 1000.0f);
        T_ASSERT(endcast >= due && endcast < due + FRAMETIME);
    }
    T_FEQ(fix.foe->health.value, CRWT_LIFE - CRWT_WAVES * CRWT_DAMAGE, 0.5f);
    crwt_done(&fix);
}

TEST(wc3_cluster_rockets_waves, a_stop_ends_the_channel_and_its_waves) {
    crwtFix_t fix = {0};
    uint32_t effect = 0, stop = 0, endcast;

    crwt_setup(&fix);
    FOR_LOOP(f, CRWT_FRAMES) {
        crwt_frame(&fix);
        if (!effect) effect = crwt_event_time(&fix, EVENT_PLAYER_UNIT_SPELL_EFFECT);
        if (effect && !stop && level.time >= effect + CRWT_STOP_MS) {
            stop = level.time;
            T_ASSERT(unit_issueimmediateorder(fix.caster, "stop"));
            for (uint32_t i = fix.from; i < level.events.write && i - fix.from < 512; i++)
                if (!fix.times[i - fix.from]) fix.times[i - fix.from] = level.time;
        }
    }
    endcast = crwt_event_time(&fix, EVENT_PLAYER_UNIT_SPELL_ENDCAST);
    T_ASSERT(stop != 0);
    T_EQ(endcast, stop);
    T_EQ(crwt_event_time(&fix, EVENT_PLAYER_UNIT_SPELL_FINISH), 0u);
    T_FEQ(fix.foe->health.value, CRWT_LIFE, 0.001f); /* no wave after the stop */
    crwt_done(&fix);
}

#endif
