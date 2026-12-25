#ifdef BZ_TESTS

/* A creep's or a computer's own cast issues its spell's order first, as a player's does (#872). 1.29.2, measured with
 * tools/parity/probes/ai-cast-wind-walk.j: each Wind Walk of a creep Blademaster came as `order windwalk` followed by
 * `cast Wind Walk` at the same instant (t=24.414, 44.906, 70.883); the engine published the spell's events alone, so
 * a map's trigger on GetIssuedOrderId missed it. Each test puts the caster into a fight through the ordinary thinkers,
 * runs simulation frames until it casts and reads the event queue. */

#include "test.h"
#include "../skills/s_skills.h"

#define ACO(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define ACO_WALK ACO('A', 'O', 'w', 'k')
#define ACO_LIGHT ACO('A', 'H', 'h', 'b')
#define ACO_SNOW ACO('A', 'H', 'b', 'z')
#define ACO_FOE 1 // player slot; the human enemy the caster fights
#define ACO_MANA 500.0f // mana; every unit's pool
#define ACO_LIFE 5000.0f // hit points; every unit's maximum
#define ACO_FIGHT 64 // frames; 6.4 s, longer than either cast takes to come

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Wind Walk, Holy Light and Blizzard as 1.29.2's AbilityData.slk has them at rank 1. */
static char const aco_abilities[] =
    "ID;PWXL;N;E\nB;X14;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"BuffID1\"\nC;X12;K\"Rng1\"\n"
    "C;X13;K\"Area1\"\nC;X14;K\"Cast1\"\n"
    "C;X1;Y2;K\"AOwk\"\nC;X2;K\"AOwk\"\nC;X3;K\"air,ground,enemy,neutral\"\n"
    "C;X4;K75\nC;X5;K5\nC;X6;K20\nC;X7;K20\nC;X8;K0.6\nC;X9;K0.1\nC;X10;K40\nC;X11;K\"BOwk\"\n"
    "C;X1;Y3;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X4;K65\nC;X5;K5\nC;X8;K200\nC;X12;K800\n"
    "C;X1;Y4;K\"AHbz\"\nC;X2;K\"AHbz\"\nC;X3;K\"_\"\n"
    "C;X4;K75\nC;X5;K12\nC;X8;K6\nC;X9;K15\nC;X11;K\"BHbd,BHbz\"\nC;X12;K800\nC;X13;K200\nC;X14;K1\n"
    "E\n";

static UnitWeapons_t const aco_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const aco_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; } acoWorld_t;

static acoWorld_t aco_begin(void) {
    acoWorld_t w = { parse_slk_string(aco_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[ACO_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void aco_end(acoWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker, with a melee attack when `armed`. */
static edict_t *aco_unit(uint32_t class_id, float x, float y, uint32_t player, bool armed) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->spawn_time = level.time; /* its looks round count from here */
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = ACO_LIFE;
    unit->mana.value = unit->mana.max_value = ACO_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (armed) unit->data.UnitWeapons = &aco_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE, .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* A creep hero of `class_id` at the origin with `code` learned, fighting an armed enemy Footman. */
static edict_t *aco_hero(uint32_t class_id, uint32_t code) {
    edict_t *hero = aco_unit(class_id, 0, 0, PLAYER_NEUTRAL_AGGRESSIVE, true);
    hero->data.UnitBalance = &aco_stats;
    unit_learnability(hero, code);
    G_CreepGuardInit(hero);
    aco_unit(ACO('h', 'f', 'o', 'o'), 90, 0, ACO_FOE, true);
    return hero;
}

/* Runs ACO_FIGHT frames or until the caster's mana drops: whether it cast. */
static bool aco_cast(edict_t *caster) {
    FOR_LOOP(i, ACO_FIGHT) {
        if (caster->mana.value < ACO_MANA - 0.5f) break;
        level.time += FRAMETIME;
        level.framenum++;
        G_BotRunFrame(); /* the look for who comes near */
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
    return caster->mana.value < ACO_MANA - 0.5f;
}

/* The queue index of the first event of `type` `unit` fired from `from` on, or UINT32_MAX for none. */
static uint32_t aco_event(edict_t const *unit, EVENTTYPE type, uint32_t from) {
    for (uint32_t i = from; i < level.events.write; i++)
        if (G_QueuedEvent(i)->edict == unit && G_QueuedEvent(i)->type == type) return i;
    return UINT32_MAX;
}

/* The creep Blademaster under a third of his life walks away: `windwalk` is issued, before the spell's effect. */
TEST(wc3_ai_cast_order_event, wind_walk_issues_its_order_before_the_effect) {
    acoWorld_t w = aco_begin();
    edict_t *master = aco_hero(ACO('O', 'b', 'l', 'a'), ACO_WALK);
    uint32_t const from = level.events.write;
    uint32_t order, effect;
    master->health.value = ACO_LIFE * 0.3f;
    T_ASSERT(aco_cast(master));
    order = aco_event(master, EVENT_PLAYER_UNIT_ISSUED_ORDER, from);
    effect = aco_event(master, EVENT_PLAYER_UNIT_SPELL_EFFECT, from);
    T_ASSERT(order != UINT32_MAX);
    T_ASSERT(order < effect);
    T_EQ(G_GetIssuedOrderId(master), G_OrderId("windwalk"));
    aco_end(w);
}

/* The creep Paladin's Holy Light on a wounded friend issues `holybolt` at that friend before it is cast. */
TEST(wc3_ai_cast_order_event, holy_light_issues_its_target_order_before_the_effect) {
    acoWorld_t w = aco_begin();
    edict_t *friend = aco_unit(ACO('h', 'f', 'o', 'o'), 0, 300, PLAYER_NEUTRAL_AGGRESSIVE, false);
    edict_t *paladin = aco_hero(ACO('H', 'p', 'a', 'l'), ACO_LIGHT);
    uint32_t const from = level.events.write;
    uint32_t order, effect;
    friend->health.value = ACO_LIFE - 1000.0f;
    T_ASSERT(aco_cast(paladin));
    order = aco_event(paladin, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, from);
    effect = aco_event(paladin, EVENT_PLAYER_UNIT_SPELL_EFFECT, from);
    T_ASSERT(order != UINT32_MAX);
    T_ASSERT(order < effect);
    T_EQ(G_QueuedEvent(order)->source, friend);
    T_EQ(G_GetIssuedOrderId(paladin), G_OrderId("holybolt"));
    aco_end(w);
}

/* A creep Archmage's Blizzard over two enemies issues `blizzard` at its point before the channel's effect. */
TEST(wc3_ai_cast_order_event, blizzard_issues_its_point_order_before_the_effect) {
    acoWorld_t w = aco_begin();
    edict_t *caster = aco_hero(ACO('H', 'a', 'm', 'g'), ACO_SNOW);
    uint32_t const from = level.events.write;
    uint32_t order, effect;
    vec2_t at;
    aco_unit(ACO('h', 'f', 'o', 'o'), 0, 90, ACO_FOE, true); /* both stand and strike: nobody storms who walks */
    T_ASSERT(aco_cast(caster));
    order = aco_event(caster, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, from);
    effect = aco_event(caster, EVENT_PLAYER_UNIT_SPELL_EFFECT, from);
    T_ASSERT(order != UINT32_MAX);
    T_ASSERT(order < effect);
    T_ASSERT(G_GetIssuedOrderPoint(caster, &at));
    T_ASSERT(Vector2_distance(&at, &MAKE(vec2_t, 0, 0)) > 50.0f); /* among the enemies, not at the caster */
    T_EQ(G_GetIssuedOrderId(caster), G_OrderId("blizzard"));
    aco_end(w);
}

#endif
