#ifdef BZ_TESTS

/* Which wounded friend a computer's or a creep's heal goes to (#804). 1.29.2, measured with
 * tools/parity/probes/ai-heal-pick*.j (a creep Paladin with Holy Light or a creep Shadow Hunter with Healing Wave in a
 * fight, two paused friends of its camp): the first heal of the fight went to the friend created first, near or far,
 * more or less wounded, the caster after every other; each later one to the friend an enemy had hit last, the caster
 * among them, when it was worth the heal and the spell could take it, and otherwise again to the friend created first.
 * The engine healed the friend with the least life. Each test puts the caster into a fight with an unarmed enemy, so
 * that only the hits the test deals wound anyone, and runs simulation frames through the ordinary thinkers. */

#include "test.h"
#include "../skills/s_skills.h"

#define PK(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define PK_LIGHT PK('A', 'H', 'h', 'b')
#define PK_WAVE PK('A', 'O', 'h', 'w')
#define PK_FOE 1 // player slot; the human enemy the caster fights
#define PK_MANA 500.0f // mana; every unit's pool
#define PK_LIFE 1000.0f // hit points; every unit's maximum
#define PK_FIGHT 64 // frames; 6.4 s, the probes' first heal came within a second of the fight's start

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Holy Light and Healing Wave as 1.29.2's AbilityData.slk has them at rank 1, except the costs and the heals; the
 * wave does not bounce, so that only its target is healed. Both heal 150, not the stock 200 and 130. */
static char const pk_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\n"
    "C;X1;Y2;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X4;K60\nC;X5;K5\nC;X6;K800\nC;X8;K150\n"
    "C;X1;Y3;K\"AOhw\"\nC;X2;K\"AOhw\"\nC;X3;K\"air,ground,friend,self,vuln,invu,organic\"\n"
    "C;X4;K80\nC;X5;K9\nC;X6;K700\nC;X7;K500\nC;X8;K150\nC;X9;K0\nC;X10;K0\n"
    "E\n";

static UnitWeapons_t const pk_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const pk_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; } pkWorld_t;

static pkWorld_t pk_begin(void) {
    pkWorld_t w = { parse_slk_string(pk_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[PK_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void pk_end(pkWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker with `share` of its life, with a melee attack when `armed`. */
static edict_t *pk_unit(uint32_t class_id, float x, float y, uint32_t player, bool armed, float share) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.max_value = PK_LIFE;
    unit->health.value = PK_LIFE * share;
    unit->mana.value = unit->mana.max_value = PK_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (armed) unit->data.UnitWeapons = &pk_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE, .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* The probes' scene: two unarmed friends of a creep camp, X created first 400 south and Y 400 north with `xs` and
 * `ys` of their life, then the creep caster (a Paladin with Holy Light, or a Shadow Hunter with Healing Wave) with
 * `cs` of its life between them, and an unarmed enemy Footman beside it, which he fights. */
typedef struct { edict_t *x, *y, *caster, *foe; } pkScene_t;

static pkScene_t pk_scene(uint32_t spell, float xs, float ys, float cs) {
    pkScene_t s = { pk_unit(PK('n', 'o', 'g', 'r'), 0, -400, PLAYER_NEUTRAL_AGGRESSIVE, false, xs) };
    s.y = pk_unit(PK('n', 'o', 'g', 'r'), 0, 400, PLAYER_NEUTRAL_AGGRESSIVE, false, ys);
    s.caster = pk_unit(spell == PK_LIGHT ? PK('H', 'p', 'a', 'l') : PK('O', 's', 'h', 'd'), 0, 0, PLAYER_NEUTRAL_AGGRESSIVE, true, cs);
    s.caster->data.UnitBalance = &pk_stats;
    unit_learnability(s.caster, spell);
    G_CreepGuardInit(s.caster);
    s.foe = pk_unit(PK('h', 'f', 'o', 'o'), 90, 0, PK_FOE, false, 1.0f);
    return s;
}

#define PK_LANDING 500 // ms; at most this long after the cast for the first heal: a wave's bolt lands at 250 (#3185)

static void pk_frame(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
    CM_ProcessPathJobs(65536);
}

static edict_t *pk_risen(edict_t *const units[3], float const life[3]) {
    FOR_LOOP(i, 3)
        if (units[i]->health.value > life[i] + 0.5f) return units[i];
    return NULL;
}

/* Runs PK_FIGHT frames or until the caster's mana drops, then until the first heal lands: the unit whose life rose
 * (no fixture unit regenerates), or NULL. */
static edict_t *pk_healed(pkScene_t const *s) {
    edict_t *const units[] = { s->x, s->y, s->caster };
    float life[3];
    FOR_LOOP(i, 3) life[i] = units[i]->health.value;
    FOR_LOOP(i, PK_FIGHT) {
        if (s->caster->mana.value < PK_MANA - 0.5f) break;
        pk_frame();
    }
    for (uint32_t const end = level.time + PK_LANDING; !pk_risen(units, life) && level.time < end;) pk_frame();
    return pk_risen(units, life);
}

static int pk_number(edict_t const *unit) { return unit ? unit->s.number : -1; }

/* The first light of a fight goes to the friend created first, though the other has less life. */
TEST(wc3_ai_heal_pick, first_light_goes_to_the_friend_created_first) {
    pkWorld_t w = pk_begin();
    pkScene_t s = pk_scene(PK_LIGHT, 0.5f, 0.3f, 1.0f);
    T_EQ(pk_number(pk_healed(&s)), s.x->s.number);
    pk_end(w);
}

/* The first wave too, and the caster comes after every friend, though it has the least life. */
TEST(wc3_ai_heal_pick, first_wave_goes_to_a_friend_before_the_caster) {
    pkWorld_t w = pk_begin();
    pkScene_t s = pk_scene(PK_WAVE, 0.5f, 1.0f, 0.4f);
    T_EQ(pk_number(pk_healed(&s)), s.x->s.number);
    pk_end(w);
}

/* With no friend wounded the caster takes its own wave. */
TEST(wc3_ai_heal_pick, wave_on_the_caster_when_no_friend_is_wounded) {
    pkWorld_t w = pk_begin();
    pkScene_t s = pk_scene(PK_WAVE, 1.0f, 1.0f, 0.4f);
    T_EQ(pk_number(pk_healed(&s)), s.caster->s.number);
    pk_end(w);
}

/* A friend an enemy hit last takes the light, though it has more life than the one created first. */
TEST(wc3_ai_heal_pick, light_goes_to_the_friend_hit_last) {
    pkWorld_t w = pk_begin();
    pkScene_t s = pk_scene(PK_LIGHT, 0.4f, 0.7f, 1.0f);
    T_Damage(s.y, s.foe, 10);
    T_EQ(pk_number(pk_healed(&s)), s.y->s.number);
    pk_end(w);
}

/* The wave goes to the caster when an enemy hit it last, though both friends have less life. */
TEST(wc3_ai_heal_pick, wave_goes_to_the_caster_hit_last) {
    pkWorld_t w = pk_begin();
    pkScene_t s = pk_scene(PK_WAVE, 0.4f, 0.6f, 1.0f);
    T_Damage(s.y, s.foe, 10);
    level.time += FRAMETIME; /* a frame later: hits in one frame do not say which came last */
    T_Damage(s.caster, s.foe, 10);
    T_EQ(pk_number(pk_healed(&s)), s.caster->s.number);
    pk_end(w);
}

/* Holy Light cannot take the caster: hit last himself, the Paladin lights the friend created first, not the one hit
 * before him (the probes' X at 50% and Y at 57%). */
TEST(wc3_ai_heal_pick, light_on_the_first_friend_when_the_caster_was_hit_last) {
    pkWorld_t w = pk_begin();
    pkScene_t s = pk_scene(PK_LIGHT, 0.5f, 0.6f, 1.0f);
    T_Damage(s.y, s.foe, 30);
    level.time += FRAMETIME; /* a frame later: hits in one frame do not say which came last */
    T_Damage(s.caster, s.foe, 10);
    T_EQ(pk_number(pk_healed(&s)), s.x->s.number);
    pk_end(w);
}

/* A friend hit last that is not worth the light (it lacks less than the heal) leaves it to the one created first. */
TEST(wc3_ai_heal_pick, light_on_the_first_friend_when_the_one_hit_last_is_nearly_whole) {
    pkWorld_t w = pk_begin();
    pkScene_t s = pk_scene(PK_LIGHT, 0.5f, 0.92f, 1.0f);
    T_Damage(s.y, s.foe, 10);
    T_EQ(pk_number(pk_healed(&s)), s.x->s.number);
    pk_end(w);
}

#endif
