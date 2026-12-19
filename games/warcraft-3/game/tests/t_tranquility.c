#ifdef BZ_TESTS
/*
 * t_tranquility.c - how Tranquility's life comes, to whom and for how long (#3129).
 *
 * 1.29.2 (tools/parity/probes/heal-steps.j, tranquility-area.j): DataA / DataB life a second in every step of the clock
 * while the unit carries the row's buff. The spell looks for units every half second and takes its buff off at the
 * channel's end. Ours gave DataA at once, then again every DataB seconds.
 */
#include "t_utils.h"
#include "../skills/s_skills.h"

#define TRQ_START 1000u // milliseconds; level.time at the cast
#define TRQ_LIFE 100.0f // hit points a target starts with, of 2000
#define TRQ_STEP (40.0f * FRAMETIME / 1000.0f) // hit points; one frame of DataA 40 at DataB 1

/* No stock Dur and Area. The last row's DataA is for every half second, so it heals 200 a second. */
static char const trq_rows[] =
    "ID;PWXL;N;E\nB;X10;Y4;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Dur1\"\nC;X6;K\"HeroDur1\"\nC;X7;K\"Area1\"\n"
    "C;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"BuffID1\"\n"
#define TRQ_ROW(Y, CODE, A, B, BUFF) \
    "C;Y" #Y ";X1;K\"" CODE "\"\nC;X2;K\"AEtq\"\nC;X3;K1\nC;X4;K\"air,ground,friend,self,vuln,invu,neutral\"\nC;X5;K6\nC;X6;K6\n" \
    "C;X7;K400\nC;X8;K" #A "\nC;X9;K" #B "\n" BUFF
    TRQ_ROW(2, "AEtq", 40, 1, "C;X10;K\"AEtr\"\n")
    TRQ_ROW(3, "XTqa", 100, 0.5, "C;X10;K\"AEtr\"\n")
    TRQ_ROW(4, "XTqb", 40, 2, "") "E\n";

static UnitBalance_t const trq_still = { .healthRegenType = "none" };
static UnitAbilities_t const trq_skills = { .abilList = "AEtq,XTqa,XTqb" }, trq_immune = { .abilList = "Amim" };
static slkTestData_t *trq_old, *trq_new;

static edict_t *trq_unit(uint32_t player, float x) {
    edict_t *unit = alloc_test_unit(FS_SLKKey("hfoo"), x, 0.0f);
    unit->s.player = player, unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->stand = unit_stand;
    unit->data.UnitBalance = &trq_still;
    unit->health.max_value = 2000.0f, unit->health.value = TRQ_LIFE;
    unit->mana.value = unit->mana.max_value = 1000.0f;
    unit->collision = 31.0f, unit->unit_state->weaps_on = WC3_WEAPS_ON_SET; /* nobody fights */
    unit_stand(unit);
    unit->think = monster_think;
    return unit;
}

static edict_t *trq_caster(void) {
    edict_t *unit = trq_unit(0, 0.0f);
    unit->data.UnitAbilities = &trq_skills;
    return unit;
}

static void trq_begin(void) {
    reset_entities(); setup_test_world(); level.time = TRQ_START;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 3) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    trq_new = parse_slk_string(trq_rows), trq_old = G_SetSLKRows("AbilityData", trq_new);
}

static void trq_end(void) {
    reset_entities();
    G_SetSLKRows("AbilityData", trq_old); free_slk_rows(trq_new);
}

static void trq_run_to(uint32_t ms) {
    while (level.time < TRQ_START + ms) {
        level.time += FRAMETIME, level.framenum++;
        G_RunTimers(); G_RunEntities(); G_RunEvents();
    }
}

static float trq_gain(edict_t const *unit) { return unit->health.value - TRQ_LIFE; }
static bool trq_buffed(edict_t *unit) { return unit_findstatus(unit, FS_SLKKey("AEtr")) != NULL; }

/* The issue: 51 life in the first two seconds of an order whose effect came after 0.7, where two pulses gave 80. */
TEST(wc3_tranquility, the_life_comes_in_small_steps_for_as_long_as_it_lasts) {
    trq_begin();
    edict_t *caster = trq_caster(), *foot = trq_unit(0, 200.0f);
    T_ASSERT(S_CastNoTargetSpell(caster, FS_SLKKey("AEtq")));
    T_ASSERT(trq_buffed(foot));
    T_ASSERT(trq_gain(foot) <= TRQ_STEP + 0.01f);
    for (uint32_t ms = FRAMETIME; ms <= 2000; ms += FRAMETIME) {
        float const before = foot->health.value;
        trq_run_to(ms);
        T_FEQ(foot->health.value - before, TRQ_STEP, 0.01f);
    }
    trq_run_to(8000);
    T_FEQ(trq_gain(foot), 6 * 40.0f, TRQ_STEP + 0.01f);
    T_ASSERT(!trq_buffed(foot));
    T_ASSERT(!S_SpellIsChanneling(caster));
    trq_end();
}

/* A map's timer between two frames reads the life it has until then. */
TEST(wc3_tranquility, timers_read_the_life_as_it_comes) {
    trq_begin();
    edict_t *foot = trq_unit(0, 200.0f);
    T_ASSERT(S_CastNoTargetSpell(trq_caster(), FS_SLKKey("AEtq")));
    trq_run_to(1000);
    float const before = foot->health.value;
    level.time += FRAMETIME, level.framenum++;
    G_RunTimers();
    T_FEQ(foot->health.value - before, TRQ_STEP, 0.01f);
    G_RunEntities();
    T_FEQ(foot->health.value - before, TRQ_STEP, 0.01f);
    trq_end();
}

/* XTqa, XTqb: 1.29.2 gave 200 and 20 a second. The second row has no buff to carry the heal. */
TEST(wc3_tranquility, the_rate_is_the_life_over_its_interval) {
    static struct { cstring_t code; float rate; } const rows[] = { { "XTqa", 200.0f }, { "XTqb", 20.0f } };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        trq_begin();
        edict_t *foot = trq_unit(0, 200.0f);
        T_ASSERT(S_CastNoTargetSpell(trq_caster(), FS_SLKKey(rows[i].code)));
        trq_run_to(8000);
        T_FEQ(trq_gain(foot), 6 * rows[i].rate, rows[i].rate * FRAMETIME / 1000.0f + 0.01f);
        trq_end();
    }
}

/* The Faerie Dragon, the Siege Engine, the passive player's and the invulnerable Knight of tranquility-area.j, healed
 * there, and the Farm, the Healing Ward, the hostile Knight and the one out of reach, not healed. */
TEST(wc3_tranquility, the_row_says_whom_it_heals) {
    enum { IMMUNE, MACHINE, PASSIVE, SAFE, EDGE, BUILDING, WARD, HOSTILE, FAR, COUNT };
    edict_t *units[COUNT];
    trq_begin();
    FOR_LOOP(i, COUNT) units[i] = trq_unit(0, i == EDGE ? 425.0f : i == FAR ? 440.0f : 60.0f + 35.0f * i);
    units[IMMUNE]->data.UnitAbilities = &trq_immune;
    units[MACHINE]->targtype = TARG_MECHANICAL;
    units[PASSIVE]->s.player = 2, units[HOSTILE]->s.player = 1;
    level.alliances[0][2] = level.alliances[2][0] = 1u << ALLIANCE_PASSIVE;
    G_SetUnitFlag(units[SAFE], UNIT_FLAG_INVULNERABLE, true);
    units[BUILDING]->targtype = TARG_STRUCTURE, units[BUILDING]->s.flags |= EF_BUILDING;
    units[WARD]->targtype = TARG_WARD;
    T_ASSERT(S_CastNoTargetSpell(trq_caster(), FS_SLKKey("AEtq")));
    trq_run_to(1000);
    FOR_LOOP(i, BUILDING) T_FEQ(trq_gain(units[i]), 40.0f, TRQ_STEP + 0.01f);
    for (uint32_t i = BUILDING; i < COUNT; i++) T_FEQ(trq_gain(units[i]), 0.0f, 0.001f);
    trq_end();
}

/* Put in at 1.1 s and out at 2.1 s: healed from the beat at 1.5 to the one at 2.5. */
TEST(wc3_tranquility, a_unit_that_comes_or_goes_waits_for_the_next_beat) {
    trq_begin();
    edict_t *foot = trq_unit(0, 900.0f);
    T_ASSERT(S_CastNoTargetSpell(trq_caster(), FS_SLKKey("AEtq")));
    trq_run_to(1100);
    foot->s.origin2.x = foot->s.origin.x = 200.0f;
    trq_run_to(1400);
    T_FEQ(trq_gain(foot), 0.0f, 0.001f);
    trq_run_to(2100);
    T_FEQ(trq_gain(foot), 0.6f * 40.0f, TRQ_STEP + 0.01f);
    foot->s.origin2.x = foot->s.origin.x = 900.0f;
    trq_run_to(2400);
    T_ASSERT(trq_buffed(foot));
    trq_run_to(4000);
    T_ASSERT(!trq_buffed(foot));
    T_FEQ(trq_gain(foot), 40.0f, TRQ_STEP + 0.01f);
    trq_end();
}

/* Two Keepers heal as one, and when one is stopped the other goes on without a gap. */
TEST(wc3_tranquility, two_do_not_add_up_and_a_stop_ends_it) {
    trq_begin();
    edict_t *foot = trq_unit(0, 200.0f), *first = trq_caster(), *second = trq_caster();
    T_ASSERT(S_CastNoTargetSpell(first, FS_SLKKey("AEtq")));
    trq_run_to(300);
    T_ASSERT(S_CastNoTargetSpell(second, FS_SLKKey("AEtq")));
    trq_run_to(2000);
    T_FEQ(trq_gain(foot), 80.0f, TRQ_STEP + 0.01f);
    S_SpellCancelChannel(first);
    trq_run_to(3000);
    T_FEQ(trq_gain(foot), 120.0f, TRQ_STEP + 0.01f);
    S_SpellCancelChannel(second);
    trq_run_to(3100);
    float const last = foot->health.value;
    T_ASSERT(!trq_buffed(foot));
    trq_run_to(5000);
    T_FEQ(foot->health.value, last, 0.001f);
    trq_end();
}

/* Banish's victim regained 416.8 where the Knight beside it got 251.3. */
TEST(wc3_tranquility, an_ethereal_unit_regains_more) {
    trq_begin();
    edict_t *foot = trq_unit(0, 200.0f);
    heroabilitystatus_t *banish = unit_applystatus(foot, &MAKE(status_application_t, .buff = "BHbn", .level = 1));
    banish->state_mask |= WC3_STATUS_STATE_ETHEREAL;
    T_ASSERT(S_CastNoTargetSpell(trq_caster(), FS_SLKKey("AEtq")));
    trq_run_to(8000);
    T_FEQ(trq_gain(foot), 6 * 40.0f * 1.66f, 1.66f * TRQ_STEP + 0.01f);
    trq_end();
}
#endif
