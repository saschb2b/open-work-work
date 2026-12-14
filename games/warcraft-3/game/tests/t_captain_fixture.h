#ifndef T_CAPTAIN_FIXTURE_H
#define T_CAPTAIN_FIXTURE_H
#ifdef BZ_TESTS

/* Armed Footmen for the attack-captain tests (t_captain_retreat.c, t_captain_goal_cleared.c): a computer's captain
 * of four sent with CaptainAttack, in the stock script's order, at Footmen standing at its goal. */
#include "t_utils.h"

#define CAPT_FOOT MAKEFOURCC('h', 'f', 'o', 'o')
#define CAPT_BOT 2 // player slot; the computer whose captain attacks
#define CAPT_FOE 1 // player slot; the Footmen standing at the goal
#define CAPT_LIFE 420.0f // hit points; a Footman's
#define CAPT_GOAL 600.0f // distance; the captain's goal east of its Footmen, where the enemy stands
#define CAPT_HOME -1500.0f // distance; the attack captain's home west of its Footmen

static UnitWeapons_t const capt_weapons = { .attacksEnabled = 1 };

/* A Footman of `player` at (x, y) that acquires and fights under the scheduler. */
static edict_t *capt_unit(float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(CAPT_FOOT, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = CAPT_LIFE;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->runtime.acquisition_range = 500.0f;
    unit->data.UnitWeapons = &capt_weapons;
    /* A Footman's weapon from 1.29.2's UnitWeapons.slk: 12-13 damage every 1.35 s at melee range. */
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 11, .numberOfDice = 1, .sidesPerDie = 2, .cooldown = 1.35f, .damagePoint = 0.5f, .range = 90.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    G_InitUnitOrders(unit);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* The computer's four Footmen near the origin, hostile to CAPT_FOE, sent at the goal: SetGroupsFlee, CreateCaptains,
 * SetCaptainHome, InitAssault, AddAssault and CaptainAttack, as the probe script calls them. */
static void capt_attack(void) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    FOR_LOOP(i, 4) capt_unit(-32.0f * (i % 2), 32.0f * (i / 2), CAPT_BOT);
    G_SetPlayerAlliance(player, &game.clients[CAPT_FOE].ps, ALLIANCE_PASSIVE, false);
    G_SetPlayerAlliance(&game.clients[CAPT_FOE].ps, player, ALLIANCE_PASSIVE, false);
    T_ASSERT(G_BotStart(player, "test_idle.ai", BOT_CAMPAIGN));
    level.bots[CAPT_BOT].flags |= BOT_GROUPS_FLEE;
    G_BotCreateCaptains(player);
    G_BotSetCaptainHome(player, 1, CAPT_HOME, 0);
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 4, CAPT_FOOT));
    G_BotCaptainAttack(player, CAPT_GOAL, 0);
}

/* One scheduler frame, as the server runs it. */
static void capt_frame(void) {
    level.time += FRAMETIME;
    G_BotRunFrame();
    G_RunEntities();
    CM_ProcessPathJobs(65536);
}

#endif
#endif
