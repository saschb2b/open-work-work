#ifdef BZ_TESTS

/* When a computer's or a creep's hero raises corpses with Resurrection or Animate Dead (#581). 1.29.2, measured with
 * tools/parity/probes/ai-cast-left-out-2.j (a creep Paladin and a creep Death Knight, level 10): each cast 2 s in
 * beside six corpses, in a fight and out of one, and never beside one to five, in 20 s. Six is what each raises (DataA):
 * the hero waits until the spell can raise its whole count. Each test lays the corpses beside the hero and runs
 * simulation frames through the ordinary thinkers. */

#include "test.h"
#include "../skills/s_skills.h"

#define ARZ(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define ARZ_RESURRECT ARZ('A', 'H', 'r', 'e')
#define ARZ_ANIMATE ARZ('A', 'U', 'a', 'n')
#define ARZ_FOE 1 // player slot; the human enemy
#define ARZ_MANA 500.0f // mana; every unit's pool
#define ARZ_LIFE 5000.0f // hit points; nothing dies of 10-damage attacks while a test runs
#define ARZ_RAISED 6 // corpses; 1.29.2's DataA of both spells, what one cast raises
#define ARZ_WAIT 40 // frames; 4 s, past retail's 2 s

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Both spells as 1.29.2's AbilityData.slk has them at rank 1, except the costs. */
static char const arz_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"Dur1\"\nC;X10;K\"HeroDur1\"\n"
    "C;X1;Y2;K\"AHre\"\nC;X2;K\"AHre\"\nC;X3;K\"air,ground,dead,friend\"\n"
    "C;X4;K190\nC;X5;K240\nC;X6;K900\nC;X7;K6\nC;X8;K0\nC;X9;K0\nC;X10;K0\n"
    "C;X1;Y3;K\"AUan\"\nC;X2;K\"AUan\"\nC;X3;K\"air,ground,dead\"\n"
    "C;X4;K170\nC;X5;K180\nC;X6;K900\nC;X7;K6\nC;X8;K1\nC;X9;K40\nC;X10;K40\n"
    "E\n";

static UnitWeapons_t const arz_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const arz_stats = { .strength = 20, .agility = 10, .intelligence = 15 };
static UnitData_t const arz_dead = { .deathType = 3 };

typedef struct { slkTestData_t *rows, *old; } arzWorld_t;

static arzWorld_t arz_begin(void) {
    arzWorld_t w = { parse_slk_string(arz_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[ARZ_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void arz_end(arzWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live armed ground unit on the ordinary thinker. */
static edict_t *arz_unit(uint32_t class_id, float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = ARZ_LIFE;
    unit->mana.value = unit->mana.max_value = ARZ_MANA;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = &arz_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* `count` raisable Footman corpses of Neutral Hostile in a row 200 behind the origin. */
static void arz_corpses(uint32_t count) {
    FOR_LOOP(i, count) {
        edict_t *corpse = alloc_test_unit(ARZ('h', 'f', 'o', 'o'), -200, -150.0f + 60.0f * (float)i);
        corpse->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
        corpse->data.UnitData = &arz_dead;
        corpse->health.value = 0;
        corpse->health.max_value = 100;
        corpse->svflags |= SVF_MONSTER | SVF_DEADMONSTER;
        gi.LinkEntity(corpse);
    }
}

/* A creep hero `class_id` with `code` at the origin beside `corpses` corpses, fighting an armed enemy Footman when
 * `fight`; runs ARZ_WAIT frames or until its mana drops. True when it cast. */
static bool arz_scene(uint32_t class_id, uint32_t code, uint32_t corpses, bool fight) {
    edict_t *hero;
    arz_corpses(corpses);
    hero = arz_unit(class_id, 0, 0, PLAYER_NEUTRAL_AGGRESSIVE);
    hero->data.UnitBalance = &arz_stats;
    unit_learnability(hero, code);
    G_CreepGuardInit(hero);
    if (fight) arz_unit(ARZ('h', 'f', 'o', 'o'), 90, 0, ARZ_FOE);
    FOR_LOOP(i, ARZ_WAIT) {
        if (hero->mana.value < ARZ_MANA - 0.5f) break;
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
    return hero->mana.value < ARZ_MANA - 0.5f;
}

/* The live Footmen of Neutral Hostile: the raised corpses. */
static uint32_t arz_raised(void) {
    uint32_t count = 0;
    FILTER_EDICTS(unit, unit->inuse && unit->class_id == ARZ('h', 'f', 'o', 'o') && !M_IsDead(unit) &&
                  unit->s.player != ARZ_FOE)
        count++;
    return count;
}

/* Five corpses in a fight: no Resurrection. */
TEST(wc3_ai_cast_raise, no_resurrection_beside_five_corpses) {
    arzWorld_t w = arz_begin();
    T_ASSERT(!arz_scene(ARZ('H', 'p', 'a', 'l'), ARZ_RESURRECT, ARZ_RAISED - 1, true));
    T_EQ(arz_raised(), 0);
    arz_end(w);
}

/* Six corpses in a fight: Resurrection raises all six. */
TEST(wc3_ai_cast_raise, resurrection_beside_six_corpses_in_a_fight) {
    arzWorld_t w = arz_begin();
    T_ASSERT(arz_scene(ARZ('H', 'p', 'a', 'l'), ARZ_RESURRECT, ARZ_RAISED, true));
    T_EQ(arz_raised(), ARZ_RAISED);
    arz_end(w);
}

/* Six corpses and no enemy near: Resurrection all the same. */
TEST(wc3_ai_cast_raise, resurrection_beside_six_corpses_out_of_a_fight) {
    arzWorld_t w = arz_begin();
    T_ASSERT(arz_scene(ARZ('H', 'p', 'a', 'l'), ARZ_RESURRECT, ARZ_RAISED, false));
    T_EQ(arz_raised(), ARZ_RAISED);
    arz_end(w);
}

/* Animate Dead keeps the same count: none beside five, all six beside six, out of a fight too. */
TEST(wc3_ai_cast_raise, animate_dead_waits_for_six_corpses) {
    arzWorld_t w = arz_begin();
    T_ASSERT(!arz_scene(ARZ('U', 'd', 'e', 'a'), ARZ_ANIMATE, ARZ_RAISED - 1, false));
    arz_end(w);
    w = arz_begin();
    T_ASSERT(arz_scene(ARZ('U', 'd', 'e', 'a'), ARZ_ANIMATE, ARZ_RAISED, false));
    T_EQ(arz_raised(), ARZ_RAISED);
    arz_end(w);
}

#endif
