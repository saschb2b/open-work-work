#ifdef BZ_TESTS

/* A creep's or a computer's Holy Light out of a fight comes on a 3 s beat (#946). 1.29.2, measured on Lost Temple with
 * a creep Paladin at full mana beside a paused creep Ogre at 40% of 2000 life and no enemy near (ai-heal-beat-2.j and
 * -3.j, in the AI workers' notes): the light was ordered 3.008 s after both were made, 3.008 s too when the Ogre was
 * wounded only at 1.5 s and when a script ordered the Paladin to stop at 1.5 s, and, its mana kept full, at 9.008,
 * 15.008 and 21.008 s, past each 5 s cooldown; a Paladin paused until 4 s lit at 7.008 s. The engine lit at its first
 * acquisition scan. */

#include "test.h"
#include "../skills/s_skills.h"

#define IB(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define IB_LIGHT IB('A', 'H', 'h', 'b')
#define IB_MANA 500.0f // mana; the Paladin's pool
#define IB_LIFE 1000.0f // hit points; every unit's maximum
#define IB_HEAL 210.0f // hit points; the fixture's Holy Light, not the stock 200
#define IB_REGEN 10.0f // hit points; more than a fixture unit's own regeneration over a scene

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Holy Light as 1.29.2's AbilityData.slk has it at rank 1, except its cost (67, not 65) and its heal (210, not 200). */
static char const ib_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"levels\"\n"
    "C;X1;Y2;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X4;K67\nC;X5;K5\nC;X6;K800\nC;X7;K0\nC;X8;K210\nC;X9;K3\n"
    "E\n";

static UnitWeapons_t const ib_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const ib_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; } ibWorld_t;

static ibWorld_t ib_begin(void) {
    ibWorld_t w = { parse_slk_string(ib_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void ib_end(ibWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live Neutral Hostile ground unit on the ordinary thinker with `share` of its life and a melee attack. */
static edict_t *ib_creep(uint32_t class_id, float x, float y, float share) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    unit->spawn_time = level.time;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.max_value = IB_LIFE;
    unit->health.value = IB_LIFE * share;
    unit->mana.value = unit->mana.max_value = IB_MANA;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = &ib_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* The probe's camp, made now: a creep Paladin with Holy Light at the origin, an Ogre 300 south at `share`. */
static edict_t *ib_camp(float share, edict_t **mate) {
    edict_t *paladin = ib_creep(IB('H', 'p', 'a', 'l'), 0, 0, 1.0f);
    *mate = ib_creep(IB('n', 'o', 'g', 'r'), 0, -300, share);
    paladin->data.UnitBalance = &ib_stats;
    unit_learnability(paladin, IB_LIGHT);
    G_CreepGuardInit(paladin);
    return paladin;
}

static void ib_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* Has the Paladin been ordered to light anyone yet: its order or its spent mana. */
static bool ib_lit(edict_t const *paladin) {
    return G_GetIssuedOrderId(paladin) == G_OrderId("holybolt") || paladin->mana.value < IB_MANA - 1.0f;
}

/* Made beside a mate at 40%, the Paladin lights it on the beat 3 s after it was made, not before. */
TEST(wc3_ai_idle_beat, paladin_lights_three_seconds_after_it_was_made) {
    ibWorld_t w = ib_begin();
    edict_t *mate, *paladin = ib_camp(0.4f, &mate);
    ib_run(29);
    T_ASSERT(!ib_lit(paladin));
    ib_run(4);
    T_ASSERT(ib_lit(paladin));
    ib_run(20);
    T_FEQ(mate->health.value, IB_LIFE * 0.4f + IB_HEAL, IB_REGEN);
    ib_end(w);
}

/* Wounded 1.5 s after it was made, the mate waits for the same beat. */
TEST(wc3_ai_idle_beat, a_mate_wounded_later_waits_for_the_beat) {
    ibWorld_t w = ib_begin();
    edict_t *mate, *paladin = ib_camp(1.0f, &mate);
    ib_run(15);
    mate->health.value = IB_LIFE * 0.4f;
    ib_run(14);
    T_ASSERT(!ib_lit(paladin));
    ib_run(4);
    T_ASSERT(ib_lit(paladin));
    ib_end(w);
}

/* Its mana kept full, it lights again on the beat after the cooldown: 9 s after it was made, not 8. */
TEST(wc3_ai_idle_beat, paladin_lights_again_on_the_beat_after_the_cooldown) {
    ibWorld_t w = ib_begin();
    edict_t *mate, *paladin = ib_camp(0.4f, &mate);
    ib_run(40);
    T_ASSERT(ib_lit(paladin));
    paladin->mana.value = IB_MANA;
    mate->health.value = IB_LIFE * 0.4f;
    ib_run(49);
    T_FEQ(paladin->mana.value, IB_MANA, 1.0f);
    ib_run(4);
    T_ASSERT(paladin->mana.value < IB_MANA - 1.0f || G_GetIssuedOrderId(paladin) == G_OrderId("holybolt"));
    ib_end(w);
}

/* Paused by a script until 4 s, the Paladin's beat counts from its release: it lights 3 s later, at 7 s, not at 6. */
TEST(wc3_ai_idle_beat, a_paused_paladin_counts_from_its_release) {
    ibWorld_t w = ib_begin();
    edict_t *mate, *paladin = ib_camp(0.4f, &mate);
    G_PauseUnit(paladin, true);
    ib_run(40);
    G_PauseUnit(paladin, false);
    ib_run(29);
    T_ASSERT(!ib_lit(paladin));
    ib_run(4);
    T_ASSERT(ib_lit(paladin));
    ib_end(w);
}

/* The release time is the unit's own and survives a save (version 208). */
TEST(wc3_ai_idle_beat, the_release_time_round_trips_a_save) {
    cstring_t filename = Test_TempPath("wc3-ai-idle-beat-save.bin");
    ibWorld_t w = ib_begin();
    edict_t *mate, *paladin = ib_camp(0.4f, &mate);
    uint32_t const index = (uint32_t)(paladin - g_edicts);
    G_PauseUnit(paladin, true);
    level.time += 4000;
    G_PauseUnit(paladin, false);
    T_EQ(paladin->unit_state->unpaused, level.time);
    T_ASSERT(WriteGame(filename));
    paladin->unit_state->unpaused = 0; /* only the save can bring it back */
    T_ASSERT(ReadGame(filename));
    T_EQ(g_edicts[index].unit_state->unpaused, level.time);
    remove(filename);
    ib_end(w);
}

#endif
