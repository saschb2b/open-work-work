#ifdef BZ_TESTS

/* When a computer's wounded unit steps back from its attacker (#868). 1.29.2, measured on Plunder Isle splices
 * (build/probe fightfleeA and fightfleeB, docs/games/warcraft-3/ai-unit-flee.md): units held at one life each
 * while a Peasant hit them stepped 189 straight away from it in the frame of each hit taken under 150 life (148
 * yes, 150 no), whatever their maximum life (Footmen with 200, 420 and 1000, a Rifleman, a Knight, a Mortar Team), and
 * never between hits; Heroes moved 1200 away from a third of their life (32% yes, 34% no). The engine stepped every
 * unit under 30% of its maximum life on a 250 ms scan. */

#include "test.h"
#include "t_utils.h"

#define BFH(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define BFH_BOT 2 // player slot; the computer whose units flee
#define BFH_FOE 1 // player slot; the enemy hitting them
#define BFH_X 500.0f // distance; the wounded unit's place east of the origin
#define BFH_GAP 60.0f // distance; the attacker stands this far west of it
#define BFH_HIT 5 // hit points; a Peasant's hit
#define BFH_NOWHERE ((vec2_t){ -1.0f, -1.0f }) // a point no flee goes to: the test's answer for "no move order"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);

static UnitBalance_t const bfh_hero_balance = { .strength = 20 }; /* a Hero is a unit with attributes */

/* An armed live unit of `player` with `max` life. */
static edict_t *bfh_unit(uint32_t class_id, float x, uint32_t player, float max) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = max; unit->stand = unit_stand;
    unit->unit_state->attack1.type = ATK_NORMAL;
    unit->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    unit->targtype = TARG_GROUND;
    G_InitUnitOrders(unit);
    return unit;
}

/* Where the unit was sent, or BFH_NOWHERE. */
static vec2_t bfh_goal(edict_t const *unit) {
    if (!unit->currentmove || unit->currentmove->proc != CAbilityMove || !unit->goalentity) return BFH_NOWHERE;
    return unit->goalentity->s.origin2;
}

/* A computer's `class_id` with `max` life at `life`, BFH_X east of the origin, and an enemy Peasant BFH_GAP west of it;
 * `flags` its flee policy. */
static edict_t *bfh_setup(uint32_t class_id, float max, float life, uint32_t flags, edict_t **foe) {
    edict_t *unit;
    reset_entities();
    memset(level.bots + BFH_BOT, 0, sizeof(level.bots[BFH_BOT]));
    unit = bfh_unit(class_id, BFH_X, BFH_BOT, max);
    unit->health.value = life;
    if (flags & BOT_HEROES_FLEE) unit->data.UnitBalance = &bfh_hero_balance;
    *foe = bfh_unit(BFH('h', 'p', 'e', 'a'), BFH_X - BFH_GAP, BFH_FOE, 20000);
    G_SetPlayerAlliance(&game.clients[BFH_BOT].ps, &game.clients[BFH_FOE].ps, ALLIANCE_PASSIVE, false);
    level.bots[BFH_BOT].flags = flags;
    level.time = 1000;
    return unit;
}

/* The Peasant hits the unit once; where was it sent? */
static vec2_t bfh_hit(float max, float life) {
    edict_t *foe, *unit = bfh_setup(BFH('h', 'f', 'o', 'o'), max, life, BOT_UNITS_FLEE, &foe);
    T_DamageEx(unit, foe, BFH_HIT, true); /* an attack's hit */
    return bfh_goal(unit);
}

/* No hit, one flee scan; where was the unit sent? */
static vec2_t bfh_scan(uint32_t class_id, float max, float life, uint32_t flags) {
    edict_t *foe, *unit = bfh_setup(class_id, max, life, flags, &foe);
    G_BotUpdateIndividualFlee(&game.clients[BFH_BOT].ps);
    return bfh_goal(unit);
}

/* A Footman of 1000 life hit at 148 (15%) steps 189 east, away from the Peasant. */
TEST(wc3_bot_flee_hit, a_hit_under_150_life_steps_the_unit_back) {
    vec2_t const to = bfh_hit(1000, 148);
    T_FEQ(to.x, BFH_X + 189.0f, 1.0f);
    T_FEQ(to.y, 0.0f, 1.0f);
}

/* A Footman of 420 life hit at 150 fights on, and one of 200 life hit at 160 (80%) as well. */
TEST(wc3_bot_flee_hit, a_hit_from_150_life_leaves_it_fighting) {
    vec2_t const at150 = bfh_hit(420, 150), at160 = bfh_hit(200, 160);
    T_FEQ(at150.x, BFH_NOWHERE.x, 0.01f);
    T_FEQ(at160.x, BFH_NOWHERE.x, 0.01f);
}

/* A Footman at 100 of 420 life (24%) with the Peasant beside it is not sent anywhere until a hit lands. */
TEST(wc3_bot_flee_hit, no_hit_no_step) {
    vec2_t const to = bfh_scan(BFH('h', 'f', 'o', 'o'), 420, 100, BOT_UNITS_FLEE);
    T_FEQ(to.x, BFH_NOWHERE.x, 0.01f);
}

/* A Mountain King at 32% of his life moves 1200 away; at 34% he stays. */
TEST(wc3_bot_flee_hit, a_hero_flees_from_a_third_of_its_life) {
    vec2_t const low = bfh_scan(BFH('H', 'm', 'k', 'g'), 1000, 320, BOT_HEROES_FLEE);
    vec2_t const high = bfh_scan(BFH('H', 'm', 'k', 'g'), 1000, 340, BOT_HEROES_FLEE);
    T_FEQ(low.x, BFH_X + 1200.0f, 1.0f);
    T_FEQ(high.x, BFH_NOWHERE.x, 0.01f);
}

#endif
