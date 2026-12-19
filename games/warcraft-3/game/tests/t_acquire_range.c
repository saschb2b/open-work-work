#ifdef BZ_TESTS
/*
 * t_acquire_range.c — SetUnitAcquireRange, GetUnitAcquireRange and GetUnitDefaultAcquireRange.
 *
 * Every retail melee map's war3map.j calls SetUnitAcquireRange(u, 200.0) on its placed creeps, so a camp attacks at
 * 200 and not at its UnitWeapons acquire (500 or 600). The natives wrote and read a field nothing consumed. Covered:
 * the setter moves the range the idle scan uses (ignores at 300, attacks at 150, through the scheduler), a hit from
 * outside the range is still answered, the Default getter returns the type's acquire cell, and the set range
 * survives a save.
 */
#include "test.h"
#include "../skills/s_skills.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *);
void free_slk_rows(slkTestData_t *);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

/* A camp creep c of Neutral Hostile with a non-stock acquire of 450, set to 200 the way a melee map's script does,
 * and an unarmed enemy p 300 away that `approach` moves to 150. */
typedef struct { slkTestData_t *rows, *old; edict_t *creep, *enemy; bool ok; } acquireFix_t;

static void acquire_setup(acquireFix_t *fix) {
    static char const weapons[] =
        "ID;PWXL;N;EBB;Y3;X5\n"
        "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"acquire\"\nC;Y1;X3;K\"weapsOn\"\nC;Y1;X4;K\"dice1\"\nC;Y1;X5;K\"atkType1\"\n"
        "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K450\nC;Y2;X3;K1\nC;Y2;X4;K1\nC;Y2;X5;K\"normal\"\n"
        "C;Y3;X1;K\"hpea\"\nC;Y3;X2;K0\nC;Y3;X3;K0\nE\n";
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    fix->rows = parse_slk_string(weapons); fix->old = G_SetSLKRows("UnitWeapons", fix->rows);
    fix->creep = fix->enemy = NULL;
    fix->ok = run_test_jass(
        "globals\n"
        "  unit c = null\n"
        "  unit p = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set c = CreateUnit(Player(24), 'hfoo', 0.0, 0.0, 0.0)\n" /* Neutral Hostile, on every map (#899) */
        "  set p = CreateUnit(Player(0), 'hpea', 300.0, 0.0, 0.0)\n"
        "  call BJassAssert(GetUnitDefaultAcquireRange(c) == 450.0, \"the default is the type's acquire cell\")\n"
        "  call SetUnitAcquireRange(c, 200.0)\n"
        "  call BJassAssert(GetUnitAcquireRange(c) == 200.0, \"the getter returns what the setter stored\")\n"
        "  call BJassAssert(GetUnitDefaultAcquireRange(c) == 450.0, \"the setter leaves the default alone\")\n"
        "endfunction\n"
        "function approach takes nothing returns nothing\n"
        "  call SetUnitPosition(p, 150.0, 0.0)\n"
        "endfunction\n");
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) fix->creep = ent;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','p','e','a')) fix->enemy = ent;
    if (!fix->creep || !fix->enemy) return;
    /* The synthetic weapon rows carry only acquire and weapsOn: give the creep a stock-shaped melee attack. */
    fix->creep->unit_state->attack1.type = ATK_NORMAL;
    fix->creep->unit_state->attack1.range = 90.0f;
    fix->creep->unit_state->attack1.cooldown = 1.0f;
    fix->creep->unit_state->attack1.damageBase = 10;
    fix->creep->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    fix->enemy->targtype = TARG_GROUND;
}

static void acquire_done(acquireFix_t *fix) {
    G_SetSLKRows("UnitWeapons", fix->old); free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

/* One second of the real scheduler: every unit's staggered 300 ms acquisition scan runs at least three times. */
static void acquire_run_second(void) {
    FOR_LOOP(i, 1000 / FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
}

static bool acquire_attacks(acquireFix_t const *fix) {
    return fix->creep->goalentity == fix->enemy && fix->creep->currentmove && fix->creep->currentmove->proc == CAbilityAttack;
}

TEST(wc3_acquire_range, script_range_is_the_range_the_creep_acquires_with) {
    acquireFix_t fix;
    acquire_setup(&fix);
    T_ASSERT(fix.ok);
    T_ASSERT(fix.creep && fix.enemy);
    if (fix.creep && fix.enemy) {
        T_FEQ(G_AcquisitionRange(fix.creep), 200.0f, 0.001f);
        T_ASSERT(fix.creep->orders && fix.creep->orders->creep_guard_enabled);
        acquire_run_second();
        T_ASSERT(!acquire_attacks(&fix)); /* 300 away: inside the type's 450, outside the script's 200 */
        T_ASSERT(fix.creep->aiflags & AI_SLEEPING);
        jass_callbyname(level.vm, "approach", false);
        T_FEQ(fix.enemy->s.origin2.x, 150.0f, 1.0f);
        acquire_run_second();
        T_ASSERT(acquire_attacks(&fix));
        T_EQ(fix.creep->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    }
    acquire_done(&fix);
}

/* Retaliation does not go through acquisition: a hit from 300 away is answered by a creep that acquires at 200. */
TEST(wc3_acquire_range, creep_answers_a_hit_from_outside_its_range) {
    acquireFix_t fix;
    acquire_setup(&fix);
    T_ASSERT(fix.ok && fix.creep && fix.enemy);
    if (fix.creep && fix.enemy) {
        T_Damage(fix.creep, fix.enemy, 5);
        T_ASSERT(acquire_attacks(&fix));
    }
    acquire_done(&fix);
}

/* The range lives in edict_t.runtime, which the save keeps as plain values: a loaded camp still acquires at 200. */
TEST(wc3_acquire_range, script_range_round_trips) {
    cstring_t filename = Test_TempPath("wc3-acquire-range-save.bin");
    acquireFix_t fix;
    acquire_setup(&fix);
    T_ASSERT(fix.ok && fix.creep);
    if (fix.creep) {
        uint32_t const index = (uint32_t)(fix.creep - g_edicts);
        T_ASSERT(WriteGame(filename));
        g_edicts[index].runtime.acquisition_range = 0.0f;
        T_ASSERT(ReadGame(filename));
        T_FEQ(G_AcquisitionRange(g_edicts + index), 200.0f, 0.001f);
        remove(filename);
    }
    acquire_done(&fix);
}

#endif
