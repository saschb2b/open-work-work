#ifdef BZ_TESTS

/* Where a wounded computer unit flees to (#868). 1.29.2, measured twice on Plunder Isle splices
 * (tools/parity/probes/ai-flee-pickup.j and a second run, player 2 a Human computer whose melee AI sets SetUnitsFlee
 * and SetHeroesFlee; docs/games/warcraft-3/player-ai.md): each wounded unit beside an enemy Peasant was ordered to
 * move straight away from it (cosine 0.99), 189 for a Footman, a Knight or a Rifleman and 1200 for a Mountain King
 * from a third of his life down, whichever way its town hall lay. The engine walked it to the hall. Each test puts the
 * hall on the attacker's side, so home and away are opposite. */

#include "test.h"
#include "t_utils.h"

#define BF(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define BF_BOT 2 // player slot; the computer whose units flee
#define BF_FOE 1 // player slot; the enemy hitting them
#define BF_X 500.0f // distance; the wounded unit's place east of its hall
#define BF_GAP 60.0f // distance; the attacker stands this far west of it, between it and the hall
#define BF_NOWHERE ((vec2_t){ -1.0f, -1.0f }) // a point no flee goes to: the test's answer for "no move order"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);

static UnitAbilities_t const bf_hall_abilities = { .abilList = "Argl" };
static UnitBalance_t const bf_hall_balance = { .type = "TownHall" }; /* the fixture's halls name no classification */
static UnitBalance_t const bf_hero_balance = { .strength = 20 }; /* a Hero is a unit with attributes */

/* An armed live unit of `player`. */
static edict_t *bf_unit(uint32_t class_id, float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 1000; unit->stand = unit_stand;
    unit->unit_state->attack1.type = ATK_NORMAL;
    unit->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    unit->targtype = TARG_GROUND;
    G_InitUnitOrders(unit);
    return unit;
}

/* The computer's hall at the origin, its `class_id` BF_X east of it at 140 of its 1000 life, and an enemy BF_GAP west
 * of the unit; one hit from the enemy for a unit, one flee scan for a Hero (G_BotFleeHit, G_BotUpdateIndividualFlee).
 * Returns where the unit was sent, or BF_NOWHERE when it was sent nowhere. */
static vec2_t bf_flee(uint32_t class_id, uint32_t flags) {
    player_t *player = &game.clients[BF_BOT].ps;
    edict_t *hall, *unit, *foe;
    reset_entities();
    memset(level.bots + BF_BOT, 0, sizeof(level.bots[BF_BOT]));
    hall = bf_unit(BF('h', 't', 'o', 'w'), 0, BF_BOT);
    hall->data.UnitAbilities = &bf_hall_abilities, hall->data.UnitBalance = &bf_hall_balance;
    unit = bf_unit(class_id, BF_X, BF_BOT);
    unit->health.value = 140;
    if (flags & BOT_HEROES_FLEE) unit->data.UnitBalance = &bf_hero_balance;
    foe = bf_unit(BF('h', 'p', 'e', 'a'), BF_X - BF_GAP, BF_FOE);
    G_SetPlayerAlliance(player, &game.clients[BF_FOE].ps, ALLIANCE_PASSIVE, false);
    level.bots[BF_BOT].flags = flags;
    level.time = 1000;
    if (flags & BOT_UNITS_FLEE) T_DamageEx(unit, foe, 5, true);
    else G_BotUpdateIndividualFlee(player);
    if (!unit->currentmove || unit->currentmove->proc != CAbilityMove || !unit->goalentity) return BF_NOWHERE;
    return unit->goalentity->s.origin2;
}

/* A Footman steps 189 east, away from the Peasant, not west to the hall. */
TEST(wc3_bot_flee_away, unit_steps_back_from_its_attacker) {
    vec2_t const to = bf_flee(BF('h', 'f', 'o', 'o'), BOT_UNITS_FLEE);
    T_FEQ(to.x, BF_X + 189.0f, 1.0f);
    T_FEQ(to.y, 0.0f, 1.0f);
}

/* A Mountain King under a third of his life moves 1200 away. */
TEST(wc3_bot_flee_away, hero_moves_far_from_its_attacker) {
    vec2_t const to = bf_flee(BF('H', 'm', 'k', 'g'), BOT_HEROES_FLEE);
    T_FEQ(to.x, BF_X + 1200.0f, 1.0f);
    T_FEQ(to.y, 0.0f, 1.0f);
}

#endif
