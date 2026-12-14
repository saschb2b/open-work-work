#ifdef BZ_TESTS

/* When an idle unit acquires (#1201). 1.29.2, measured with build/probe/scan.py (three scanners, a new Peasant 300 in
 * front of each every 1.537 s, 40 acquisitions each): every unit scanned once every 0.50 s, each at a phase of its own
 * that it kept (0.06, 0.21 and 0.34 s into the cycle), so a Peasant acquired 0 to 0.50 s after it came into range. The
 * engine scanned every 300 ms on a stagger by entity index: an enemy in range for 0.4 s was always caught. */

#include "test.h"
#include "t_utils.h"

#define ASC_FOE 1 // player slot; the enemy that comes into range
#define ASC_TRIALS 200 // creeps; enough that each of the five phases holds a share near a fifth
#define ASC_STAY 4 // frames; how long the enemy stands in range, 0.4 s: shorter than a cycle, longer than 300 ms

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

static UnitWeapons_t const asc_weapons = { .attacksEnabled = 1 };

/* An idle armed creep on the ordinary thinker, made at the current time as SP_SpawnAtLocation makes units. */
static edict_t *asc_creep(void) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('n', 'f', 't', 'b'), 0, 0);
    unit->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    unit->spawn_time = level.time;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->targtype = TARG_GROUND;
    unit->data.UnitWeapons = &asc_weapons;
    unit->runtime.acquisition_range = 500.0f;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

static void asc_frame(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
}

/* One trial: a creep made at `born`, then an enemy Peasant that stands in its range for ASC_STAY frames from `come`
 * and leaves. Writes the creep's phase; true when the creep acquired the Peasant. */
static bool asc_trial(uint32_t born, uint32_t come, uint32_t *phase) {
    reset_entities();
    setup_test_world();
    ((mapInfo_t *)level.mapinfo)->players[ASC_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    level.time = born;
    edict_t *creep = asc_creep(), *foe = alloc_test_unit(MAKEFOURCC('h', 'p', 'e', 'a'), 2000, 0);
    foe->s.player = ASC_FOE;
    foe->targtype = TARG_GROUND;
    foe->svflags |= SVF_MONSTER;
    foe->health.value = foe->health.max_value = 220;
    gi.LinkEntity(foe);
    *phase = G_AcquirePhase(creep);
    while (level.time < come) asc_frame();
    foe->s.origin.x = foe->s.origin2.x = 300;
    gi.LinkEntity(foe);
    FOR_LOOP(i, ASC_STAY) asc_frame();
    return creep->goalentity == foe;
}

/* A unit scans on one frame in every AI_ACQUIRE_INTERVAL, the same frame of the cycle all its life. */
TEST(wc3_acquire_scan_phase, each_unit_scans_once_a_cycle_on_its_own_phase) {
    reset_entities();
    setup_test_world();
    level.time = 1700;
    edict_t *creep = asc_creep();
    uint32_t scans = 0, last = 0;
    FOR_LOOP(i, 10 * AI_ACQUIRE_INTERVAL / FRAMETIME) {
        level.time += FRAMETIME;
        if (!G_ShouldAcquireThisFrame(creep)) continue;
        if (scans++) T_EQ(level.time - last, AI_ACQUIRE_INTERVAL);
        last = level.time;
        T_EQ((level.time + G_AcquirePhase(creep)) % AI_ACQUIRE_INTERVAL, 0u);
    }
    T_EQ(scans, 10u);
}

/* An enemy in range for 0.4 s escapes a creep whose scan falls outside those four frames: one creep in five, as each of
 * the five phases holds about a fifth of the creeps. Under the 300 ms stagger none escaped. The same game gives the
 * same creeps the same phases: a second pass over the same births and arrivals matches the first exactly. */
TEST(wc3_acquire_scan_phase, a_fifth_of_brief_enemies_escape_and_the_same_game_plays_the_same) {
    uint32_t phases[AI_ACQUIRE_INTERVAL / FRAMETIME] = { 0 }, escaped = 0;
    bool caught[ASC_TRIALS];
    FOR_LOOP(i, ASC_TRIALS) {
        uint32_t phase, born = 1000 + i * 1300, come = born + 2000 + i % 7 * FRAMETIME;
        caught[i] = asc_trial(born, come, &phase);
        T_EQ(phase % FRAMETIME, 0u);
        T_ASSERT(phase < AI_ACQUIRE_INTERVAL);
        phases[phase / FRAMETIME]++;
        escaped += !caught[i];
    }
    FOR_LOOP(p, AI_ACQUIRE_INTERVAL / FRAMETIME) T_ASSERT(phases[p] >= ASC_TRIALS / 10 && phases[p] <= ASC_TRIALS * 3 / 10);
    T_ASSERT(escaped >= ASC_TRIALS / 10 && escaped <= ASC_TRIALS * 3 / 10);
    FOR_LOOP(i, ASC_TRIALS) {
        uint32_t phase, born = 1000 + i * 1300, come = born + 2000 + i % 7 * FRAMETIME;
        T_EQ(asc_trial(born, come, &phase), caught[i]);
    }
}

#endif
