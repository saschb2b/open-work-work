#ifdef BZ_TESTS

/* A creep Paladin's Holy Light out of a fight waits for its full mana (#946). 1.29.2, measured on Lost Temple with a
 * creep Paladin (Holy Light rank 1, 255 mana) beside a paused creep Ogre of 2000 life and no enemy near
 * (ai-heal-mana.j, in the AI workers' notes): at full mana it lit the Ogre at 40% to 70% 3.008 s in; at 229, 190 or
 * 127 mana it lit nothing in 10 s; after its first light it lit the Ogre, wounded again, only once its mana was set
 * full again. The engine lit the mate again after the cooldown while it stayed wounded. Each test stands the camp up
 * through the ordinary thinkers. */

#include "test.h"
#include "../skills/s_skills.h"

#define IM(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define IM_LIGHT IM('A', 'H', 'h', 'b')
#define IM_MANA 500.0f // mana; the Paladin's pool
#define IM_LIFE 1000.0f // hit points; every unit's maximum
#define IM_COST 67.0f // mana; the fixture's Holy Light, not the stock 65
#define IM_HEAL 210.0f // hit points; the fixture's Holy Light, not the stock 200
#define IM_REGEN 10.0f // hit points or mana; more than a fixture unit's own regeneration over IM_QUIET
#define IM_QUIET 120 // frames; 12 s, the probes' scenes and more than two Holy Light cooldowns

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Holy Light as 1.29.2's AbilityData.slk has it at rank 1, except its cost (67, not 65) and its heal (210, not 200). */
static char const im_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"levels\"\n"
    "C;X1;Y2;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X4;K67\nC;X5;K5\nC;X6;K800\nC;X7;K0\nC;X8;K210\nC;X9;K3\n"
    "E\n";

static UnitWeapons_t const im_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const im_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; } imWorld_t;

static imWorld_t im_begin(void) {
    imWorld_t w = { parse_slk_string(im_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void im_end(imWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live Neutral Hostile ground unit on the ordinary thinker with `share` of its life and a melee attack. */
static edict_t *im_creep(uint32_t class_id, float x, float y, float share) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.max_value = IM_LIFE;
    unit->health.value = IM_LIFE * share;
    unit->mana.value = unit->mana.max_value = IM_MANA;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = &im_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* The probe's camp: a creep Paladin with Holy Light and `mana` at the origin, an Ogre 300 south at 40%. */
static edict_t *im_camp(float mana, edict_t **mate) {
    edict_t *paladin = im_creep(IM('H', 'p', 'a', 'l'), 0, 0, 1.0f);
    *mate = im_creep(IM('n', 'o', 'g', 'r'), 0, -300, 0.4f);
    paladin->data.UnitBalance = &im_stats;
    paladin->mana.value = mana;
    unit_learnability(paladin, IM_LIGHT);
    G_CreepGuardInit(paladin);
    return paladin;
}

static void im_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* At nine tenths of its mana the Paladin lights nobody in 12 s. */
TEST(wc3_ai_creep_idle_mana, paladin_short_of_full_mana_lights_nobody) {
    imWorld_t w = im_begin();
    edict_t *mate, *paladin = im_camp(IM_MANA * 0.9f, &mate);
    im_run(IM_QUIET);
    T_ASSERT(paladin->mana.value > IM_MANA * 0.9f - 0.5f);
    T_FEQ(mate->health.value, IM_LIFE * 0.4f, IM_REGEN);
    im_end(w);
}

/* At full mana it lights the mate once, and not again in the 12 s, though the mate is still wounded enough. */
TEST(wc3_ai_creep_idle_mana, paladin_lights_once_then_waits_for_its_mana) {
    imWorld_t w = im_begin();
    edict_t *mate, *paladin = im_camp(IM_MANA, &mate);
    im_run(IM_QUIET);
    T_FEQ(paladin->mana.value, IM_MANA - IM_COST, IM_REGEN);
    T_FEQ(mate->health.value, IM_LIFE * 0.4f + IM_HEAL, IM_REGEN);
    im_end(w);
}

/* Its mana full again after the cooldown, it lights the mate, wounded again, a second time. */
TEST(wc3_ai_creep_idle_mana, paladin_with_its_mana_full_again_lights_again) {
    imWorld_t w = im_begin();
    edict_t *mate, *paladin = im_camp(IM_MANA, &mate);
    im_run(IM_QUIET / 2);
    T_FEQ(mate->health.value, IM_LIFE * 0.4f + IM_HEAL, IM_REGEN);
    paladin->mana.value = IM_MANA;
    mate->health.value = IM_LIFE * 0.4f;
    im_run(IM_QUIET / 2);
    T_FEQ(paladin->mana.value, IM_MANA - IM_COST, IM_REGEN);
    T_FEQ(mate->health.value, IM_LIFE * 0.4f + IM_HEAL, IM_REGEN);
    im_end(w);
}

#endif
