#ifdef BZ_TESTS

/* Which creep healers heal their camp with no enemy near (#904). 1.29.2, measured with
 * tools/parity/probes/ai-heal-pick-4.j and ai-heal-timing.j (a creep healer beside paused wounded creeps of its camp,
 * no enemy on that part of the map, 12 s each): a Shadow Hunter's Healing Wave and a Furbolg Shaman's Rejuvenation
 * were never cast; a Paladin lit the wounded with Holy Light 3.008 s in. The engine gave every creep healer the idle
 * turn of a computer player's army, so the Shadow Hunter waved at once. Each test stands the camp up through the
 * ordinary thinkers. */

#include "test.h"
#include "../skills/s_skills.h"

#define IH(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define IH_WAVE IH('A', 'O', 'h', 'w')
#define IH_LIGHT IH('A', 'H', 'h', 'b')
#define IH_MANA 500.0f // mana; every unit's pool
#define IH_LIFE 1000.0f // hit points; every unit's maximum
#define IH_LIGHT_COST 67.0f // mana; the fixture's Holy Light, not the stock 65
#define IH_REGEN 10.0f // hit points; more than a fixture unit's own regeneration over IH_QUIET
#define IH_QUIET 120 // frames; the probes' 12 s scenes

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Healing Wave and Holy Light as 1.29.2's AbilityData.slk has them at rank 1, except Holy Light's cost (67, not 65)
 * and the heals (150, not 130; 210, not 200); the wave does not bounce. */
static char const ih_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"levels\"\n"
    "C;X1;Y2;K\"AOhw\"\nC;X2;K\"AOhw\"\nC;X3;K\"air,ground,friend,self,vuln,invu,organic\"\n"
    "C;X4;K90\nC;X5;K9\nC;X6;K700\nC;X7;K500\nC;X8;K150\nC;X9;K0\nC;X10;K0\nC;X11;K3\n"
    "C;X1;Y3;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X4;K67\nC;X5;K5\nC;X6;K800\nC;X7;K0\nC;X8;K210\nC;X9;K0\nC;X11;K3\n"
    "E\n";

static UnitWeapons_t const ih_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const ih_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; } ihWorld_t;

static ihWorld_t ih_begin(void) {
    ihWorld_t w = { parse_slk_string(ih_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void ih_end(ihWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live Neutral Hostile ground unit on the ordinary thinker with `share` of its life and a melee attack. */
static edict_t *ih_creep(uint32_t class_id, float x, float y, float share) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.max_value = IH_LIFE;
    unit->health.value = IH_LIFE * share;
    unit->mana.value = unit->mana.max_value = IH_MANA;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = &ih_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* The probes' camp: a creep hero `class_id` with `code` learned at the origin, a camp mate 400 south at `share`. */
static edict_t *ih_camp(uint32_t class_id, uint32_t code, float share, edict_t **mate) {
    edict_t *hero = ih_creep(class_id, 0, 0, 1.0f);
    *mate = ih_creep(IH('n', 'o', 'g', 'r'), 0, -400, share);
    hero->data.UnitBalance = &ih_stats;
    unit_learnability(hero, code);
    G_CreepGuardInit(hero);
    return hero;
}

static void ih_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* A creep Shadow Hunter beside a camp mate at half its life sends no Healing Wave in 12 s. */
TEST(wc3_ai_creep_idle_heal, shadow_hunter_sends_no_wave_out_of_a_fight) {
    ihWorld_t w = ih_begin();
    edict_t *mate, *hunter = ih_camp(IH('O', 's', 'h', 'd'), IH_WAVE, 0.5f, &mate);
    ih_run(IH_QUIET);
    T_FEQ(hunter->mana.value, IH_MANA, 0.001f);
    T_FEQ(mate->health.value, IH_LIFE * 0.5f, IH_REGEN);
    ih_end(w);
}

/* A creep Paladin beside a camp mate at 40% lights it. Retail's lit it once, to 50%, and not again in the 6 s left
 * after the cooldown; the engine may light it again (#946). */
TEST(wc3_ai_creep_idle_heal, paladin_lights_a_wounded_camp_mate) {
    ihWorld_t w = ih_begin();
    edict_t *mate, *paladin = ih_camp(IH('H', 'p', 'a', 'l'), IH_LIGHT, 0.4f, &mate);
    ih_run(IH_QUIET);
    T_ASSERT(paladin->mana.value < IH_MANA - IH_LIGHT_COST + 0.5f);
    T_ASSERT(mate->health.value > IH_LIFE * 0.4f + 200.0f);
    ih_end(w);
}

#endif
