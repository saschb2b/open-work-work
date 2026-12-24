#ifndef T_CAPTAIN_FIXTURE_H
#define T_CAPTAIN_FIXTURE_H
#ifdef BZ_TESTS

/* Armed Footmen for the attack-captain tests (t_captain_retreat.c, t_captain_goal_cleared.c): a computer's captain
 * of four sent with CaptainAttack, in the stock script's order, at Footmen standing at its goal. And for those of the
 * captain's own walk (t_captain_walk.c, t_captain_group.c) a wider world with the captain at rest at its home. */
#include "t_utils.h"
#include "../ai/bot_captain.h"

#define CAPT_FOOT MAKEFOURCC('h', 'f', 'o', 'o')
#define CAPT_BOT 2 // player slot; the computer whose captain attacks
#define CAPT_FOE 1 // player slot; the Footmen standing at the goal
#define CAPT_LIFE 420.0f // hit points; a Footman's
#define CAPT_GOAL 600.0f // distance; the captain's goal east of its Footmen, where the enemy stands
#define CAPT_HOME -1500.0f // distance; the attack captain's home west of its Footmen
#define CAPT_CELLS 128 // path cells a side of the walk's open world, 4096 units: room beyond the 700 that count as home
#define CAPT_BASE -1200.0f // distance; the resting captain's home, west of that world's middle
#define CAPT_LASTS 20000.0f // hit points; more than three Footmen take in any of these fights

static UnitWeapons_t const capt_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const capt_balance = { .speed = 270, .level = 2 }; /* a Footman's; a captain weighs him by his level */

/* A Footman's rows, where the fixture archive has none or leaves something out. A loaded game has the archive's again. */
static void capt_rows(edict_t *unit) {
    static UnitData_t data;
    data = *unit->data.UnitData;
    data.canFlee = true;
    unit->data.UnitData = &data;
    unit->data.UnitWeapons = &capt_weapons;
    unit->data.UnitBalance = &capt_balance;
}

/* A Footman of `player` at (x, y) that acquires and fights under the scheduler, and that runs from a hit when it should. */
static edict_t *capt_unit(float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(CAPT_FOOT, x, y);
    capt_rows(unit);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = CAPT_LIFE;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->runtime.acquisition_range = 500.0f;
    /* A Footman's weapon from 1.29.2's UnitWeapons.slk: 12-13 damage every 1.35 s at melee range. */
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 11, .numberOfDice = 1, .sidesPerDie = 2, .cooldown = 1.35f, .damagePoint = 0.5f, .range = 90.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    G_InitUnitOrders(unit);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* Somewhere else at once, as after a trigger's SetUnitPosition. It keeps its order. */
static inline void capt_put(edict_t *unit, float x, float y) {
    unit->s.origin2 = MAKE(vec2_t, x, y);
    gi.LinkEntity(unit);
}

/* Off the map by a script's ShowUnit, and back on it. */
static inline void capt_show(edict_t *unit, bool show) {
    unit->s.renderfx = show ? unit->s.renderfx & ~RF_HIDDEN : unit->s.renderfx | RF_HIDDEN;
    G_SetUnitFlag(unit, UNIT_FLAG_SCRIPT_HIDDEN, !show);
}

/* An enemy that stands where it is and strikes nobody, as the probes' paused ones. */
static inline edict_t *capt_idler(float x, float y) {
    edict_t *foe = capt_unit(x, y, CAPT_FOE);
    G_SetUnitFlag(foe, UNIT_FLAG_PAUSED, true);
    foe->health.value = foe->health.max_value = CAPT_LASTS;
    return foe;
}

static inline botCaptain_t *capt_captain(void) { return level.bots[CAPT_BOT].captains + BOT_CAPTAIN_ATTACK; }

/* Whoever AddAssault took is with the captain and on its order home, as after its next round: until then the captain calls
 * its group together instead of sending it out (t_captain_stray.c). */
static inline void capt_formed(void) {
    botCaptain_t *captain = capt_captain();
    ARRAY_COUNT(captain->strays) = 0;
    G_BotCaptainOrder(captain, &MAKE(botCaptainOrder_t, .id = G_OrderId("move"), .to = captain->home, .who = BOT_CAPTAIN_ALL));
}

/* The computer's four Footmen near the origin with their captain, hostile to CAPT_FOE, sent at the goal: SetGroupsFlee,
 * CreateCaptains, SetCaptainHome, InitAssault, AddAssault and CaptainAttack, as the probe script calls them. */
static inline void capt_attack(void) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    FOR_LOOP(i, 4) capt_unit(-32.0f * (i % 2), 32.0f * (i / 2), CAPT_BOT);
    G_SetPlayerAlliance(player, &game.clients[CAPT_FOE].ps, ALLIANCE_PASSIVE, false);
    G_SetPlayerAlliance(&game.clients[CAPT_FOE].ps, player, ALLIANCE_PASSIVE, false);
    T_ASSERT(G_BotStart(player, "test_idle.ai", BOT_CAMPAIGN));
    level.bots[CAPT_BOT].flags |= BOT_GROUPS_FLEE;
    G_BotCreateCaptains(player);
    G_BotSetCaptainHome(player, 1, CAPT_HOME, 0);
    G_BotTeleportCaptain(player, 0, 0);
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, 4, CAPT_FOOT));
    capt_formed();
    G_BotCaptainAttack(player, CAPT_GOAL, 0);
}

/* One scheduler frame, as the server runs it. */
static void capt_frame(void) {
    level.time += FRAMETIME;
    G_BotRunFrame();
    G_RunEntities();
    CM_ProcessPathJobs(65536);
}

static inline void capt_run(uint32_t ms) { FOR_LOOP(i, ms / FRAMETIME) capt_frame(); }

/* A world of CAPT_CELLS a side with these path cells, or all open without any. */
static inline void capt_world(uint8_t const *cells) {
    static uint8_t const open[CAPT_CELLS * CAPT_CELLS];
    float const half = CAPT_CELLS * 16.0f;
    CM_SetupTestPathmap(CAPT_CELLS, CAPT_CELLS, cells ? cells : open);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-half, -half}, .max = {half, half}));
}

/* Ground nobody walks on, in world units, for the cells of such a world. */
static inline void capt_wall(uint8_t *cells, box2_t box) {
    int32_t const mid = CAPT_CELLS / 2;
    for (int32_t y = mid + (int32_t)box.min.y / 32; y < mid + (int32_t)box.max.y / 32; y++)
        for (int32_t x = mid + (int32_t)box.min.x / 32; x < mid + (int32_t)box.max.x / 32; x++)
            cells[y * CAPT_CELLS + x] = CM_PATHING_UNWALKABLE;
}

/* That world, open, with the computer's captain at rest at (CAPT_BASE, 0), as after a first trip, and `count` Footmen
 * there in its group. */
static inline player_t *capt_camp(int count) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    reset_entities();
    setup_test_world();
    capt_world(NULL);
    level.time = 1000;
    G_SetPlayerAlliance(player, &game.clients[CAPT_FOE].ps, ALLIANCE_PASSIVE, false);
    G_SetPlayerAlliance(&game.clients[CAPT_FOE].ps, player, ALLIANCE_PASSIVE, false);
    FOR_LOOP(i, count) capt_unit(CAPT_BASE - 32.0f * (i % 2), 32.0f * (i / 2), CAPT_BOT);
    T_ASSERT(G_BotStart(player, "test_idle.ai", BOT_CAMPAIGN));
    level.bots[CAPT_BOT].flags |= BOT_GROUPS_FLEE;
    G_BotCreateCaptains(player);
    G_BotSetCaptainHome(player, 1, CAPT_BASE, 0);
    G_BotTeleportCaptain(player, CAPT_BASE, 0);
    capt_captain()->fresh = false;
    capt_captain()->homeward = true;
    G_BotInitAssault(player);
    T_ASSERT(G_BotAddAssault(player, count, CAPT_FOOT));
    capt_formed();
    return player;
}

/* What the script hears of its captain: is it (H)ome, at its (G)oal, (R)etreating. */
static inline cstring_t capt_answers(void) {
    static char text[4];
    player_t *player = &game.clients[CAPT_BOT].ps;
    snprintf(text, sizeof(text), "%c%c%c", G_BotCaptainIsHome(player) ? 'H' : '-',
        G_BotCaptainAtGoal(player) ? 'G' : '-', G_BotCaptainRetreating(player) ? 'R' : '-');
    return text;
}

/* Whether those answers over the next `ms` of game time, each taken once until it changes, are the ones wanted. */
static inline bool capt_tells(cstring_t want, uint32_t ms) {
    char told[256] = "", last[4] = "";
    FOR_LOOP(i, ms / FRAMETIME) {
        capt_frame();
        if (!strcmp(last, capt_answers())) continue;
        strlcpy(last, capt_answers(), sizeof(last));
        if (*told) strlcat(told, " ", sizeof(told));
        strlcat(told, last, sizeof(told));
    }
    if (strcmp(told, want)) fprintf(stderr, "captain told [%s], wanted [%s]\n", told, want);
    return !strcmp(told, want);
}

/* Whether every living member of the captain's group has this order. */
static inline bool capt_all_ordered(cstring_t order) {
    FOR_EACH_ARRAY(edict_t *, member, level.bots[CAPT_BOT].captains[BOT_CAPTAIN_ATTACK].units)
        if (G_BotUnitAlive(*member) && G_GetCurrentOrderId(*member) != G_OrderId(order)) return false;
    return true;
}

/* The orders `unit` got since queue index `from`, by id, each once and with its x or "widget" for one on a widget. */
static inline cstring_t capt_orders(edict_t const *unit, uint32_t from) {
    static char text[128];
    text[0] = '\0';
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        char one[32] = "";
        if (evt->edict != unit) continue;
        if (evt->type == EVENT_UNIT_ISSUED_ORDER) snprintf(one, sizeof(one), "%d ", evt->value);
        if (evt->type == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER)
            snprintf(one, sizeof(one), "%d@%d ", evt->value, (int)evt->point.x);
        if (evt->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER) snprintf(one, sizeof(one), "%d:widget ", evt->value);
        strlcat(text, one, sizeof(text));
    }
    return text;
}

/* Whether the order this member got last is this one, at this point. In a group order each member walks to its own place
 * round the point. */
static inline bool capt_issued(edict_t const *member, cstring_t order, float x, float y) {
    vec2_t at;
    return G_GetIssuedOrderId(member) == G_OrderId(order) && G_GetIssuedOrderPoint(member, &at) &&
        Vector2_distance(&at, &MAKE(vec2_t, x, y)) < 1.0f;
}

#endif
#endif
