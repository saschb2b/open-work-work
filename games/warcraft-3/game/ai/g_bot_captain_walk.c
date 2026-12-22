/*
 * g_bot_captain_walk.c -- where a computer's attack captain is: its own walk, the orders its group gets with it and the
 * answers its script gets (#2139).
 *
 * 1.29.2, measured on Plunder Isle (docs/games/warcraft-3/player-ai-captain-walk.md): the attack captain is no unit. It
 * walks from its home to its goal, to the enemy its group fights and home again by itself, with or without units, and
 * CaptainIsHome, CaptainAtGoal and CaptainRetreating ask where it is. Ours had no place of its own and asked for every
 * member within 128 of the home instead, so a captain without units was never home: AMAI, which ends a retreat only
 * once its captain is, stayed in its first one for the rest of the game.
 */
#include "ai/bot_captain.h"
#include "core/g_event_order.h"
#include "skills/s_skills.h"

#define BOT_CAPTAIN_HOME_RANGE 700.0f // world units; CaptainIsHome in 1.29.2: yes 688 to 704 from the home, no from 710
#define BOT_CAPTAIN_GOAL_RANGE 300.0f // world units; CaptainAtGoal: yes 239 to 286 from the goal, no at 297 and beyond
#define BOT_CAPTAIN_ARRIVE 200.0f // world units; how near its goal or its group's enemy it stops: 193 to 198
#define BOT_CAPTAIN_REST 500.0f // world units; how near its home it stops on the way back: 487 to 498
#define BOT_CAPTAIN_JOIN_RANGE 600.0f // world units; sent out, it comes to a group standing 625 away and not to one 575
#define BOT_CAPTAIN_TAKE 470.0f // world units; the enemies that hold it, a building too: 438 to 470 away, none from 478
#define BOT_CAPTAIN_FOLLOW 800.0f // world units; it went along to the Rifleman its group fought 765 away
#define BOT_CAPTAIN_PACE 522.0f // world units a second; without a group, and running home from a fight
#define BOT_CAPTAIN_SIZE 16.0f // world units; its collision without a unit to take it from, one path cell
#define BOT_CAPTAIN_STEP 16.0f // world units; half a path cell, so that it turns a corner where the flow field does
#define BOT_CAPTAIN_END 128.0f // world units; four path cells before the flow field's end it goes straight on
#define BOT_CAPTAIN_LOOK 500 // ms of game time between two decisions for its group

static botCaptain_t *captain_of(player_t *player) {
    bot_t *bot = player ? G_BotState(PLAYER_NUM(player)) : NULL;
    return bot ? &bot->captains[BOT_CAPTAIN_ATTACK] : NULL;
}

/* The first living member, whose ground and size the captain walks with, so that both share one flow field. */
static edict_t *captain_lead(botCaptain_t const *captain) {
    FOR_EACH_ARRAY(edict_t *const, member, captain->units) if (G_BotUnitAlive(*member)) return *member;
    return NULL;
}

/* The foe the captain goes to: the nearest of those its members fight. */
static edict_t *captain_foe(botCaptain_t const *captain) {
    edict_t *best = NULL;
    float nearest = BOT_CAPTAIN_FOLLOW;
    FOR_EACH_ARRAY(edict_t *const, member, captain->units) {
        if (!G_BotUnitAlive(*member) || !unit_affectingcombat(*member)) continue;
        float const dist = Vector2_distance(&(*member)->combatentity->s.origin2, &captain->at);
        if (dist < nearest) best = (*member)->combatentity, nearest = dist;
    }
    return best;
}

/* The nearest enemy that 1.29.2's captain would take from where it stands, a building or a paused unit too. One that no
 * member can see or hit does not hold it, nor an invulnerable one: 1.29.2's left such a Farm at its goal at once. */
static edict_t *captain_prey(botCaptain_t const *captain) {
    edict_t *best = NULL, *lead = captain_lead(captain);
    float nearest = BOT_CAPTAIN_TAKE;
    if (!lead) return NULL;
    FILTER_EDICTS(ent, (ent->svflags & SVF_MONSTER) && G_BotUnitAlive(ent) && !G_IsDeferredFree(ent)) {
        float const dist = Vector2_distance(&ent->s.origin2, &captain->at);
        bool prey = false;
        if (dist > nearest || !S_SpellIsEnemy(lead, ent) || S_UnitInvulnerable(ent) ||
            S_UnitIsHiddenFromPlayer(ent, lead->s.player)) continue;
        FOR_EACH_ARRAY(edict_t *const, member, captain->units)
            prey |= G_BotUnitAlive(*member) && S_AttackCanTarget(*member, ent);
        if (prey) best = ent, nearest = dist;
    }
    return best;
}

/* The living unit the captain goes for (AttackMoveKill, a suicide wave), or NULL. */
static edict_t *captain_target(botCaptain_t const *captain) {
    edict_t *target = captain->target;
    return target && target->spawn_time == captain->born && G_BotUnitAlive(target) && !G_IsDeferredFree(target) ?
        target : NULL;
}

/* Whether the captain still has somebody to fight or to go for where it is. */
bool G_BotCaptainHasFoe(botCaptain_t const *captain) {
    return captain_target(captain) || captain_foe(captain) || captain_prey(captain);
}

/* Whether the captain had `foe`, alive or just killed: near it, or fought by a member not too far off. 1.29.2's walked
 * on when a trigger killed its target 1370 away, and past a Farm that died about 500 ahead of it with a Ghoul on it
 * already (ai-captain-pass.j): it had not taken either. */
bool G_BotCaptainNear(botCaptain_t const *captain, edict_t const *foe) {
    float const dist = Vector2_distance(&foe->s.origin2, &captain->at);
    if (!captain->engaged || dist > BOT_CAPTAIN_FOLLOW || !captain_lead(captain)) return false;
    FOR_EACH_ARRAY(edict_t *const, member, captain->units)
        if (G_BotUnitAlive(*member) && ((*member)->combatentity == foe || (*member)->goalentity == foe)) return true;
    return dist <= BOT_CAPTAIN_TAKE;
}

/* Whether the captain is on its way to the free cell nearest `to`, where the flow field ends. Beside that cell the
 * field's directions swing to and fro, and nothing leads on from it. */
static bool captain_before_end(botCaptain_t const *captain, vec2_t const *to, float size, uint8_t flags) {
    vec2_t end;
    return CM_ClosestPathablePointForRadiusFlags(to, size, flags, &end) &&
        Vector2_distance(&captain->at, &end) > BOT_CAPTAIN_END &&
        Vector2_distance(&captain->at, to) > Vector2_distance(&end, to) + CM_PathCellWorldSize();
}

/* One frame's walk toward `to`; true once the captain stands within `stop` of it. Straight to a foe and over open
 * ground, else along the flow field its units walk by, which takes a few frames to build. From the field's end, or off
 * the field, 1.29.2's captain walks on through the trees: it reached a goal inside a wood that its Footmen could not. */
static bool captain_step(botCaptain_t *captain, vec2_t const *to, float stop, bool foe) {
    edict_t const *lead = captain_lead(captain);
    float const size = lead ? lead->collision : BOT_CAPTAIN_SIZE;
    uint8_t const flags = lead ? M_UnitStaticPathingFlags(lead) : CM_PATHING_UNWALKABLE;
    uint32_t field = 0;
    if (!foe && !CM_LineIsPathableForRadiusFlags(&captain->at, to, size, flags) &&
        captain_before_end(captain, to, size, flags) &&
        !(field = CM_RequestHeatmapForPointFlags(NULL, to, size, flags))) return false;
    for (float left = captain->pace * FRAMETIME / 1000.0f; left > 0; left -= BOT_CAPTAIN_STEP) {
        float const off = Vector2_distance(&captain->at, to) - stop;
        if (off <= 0) return true;
        vec2_t way = field ? get_flow_direction(field, captain->at.x, captain->at.y) : MAKE(vec2_t, 0, 0);
        if (Vector2_len(&way) <= 0) way = Vector2_sub(to, &captain->at);
        Vector2_normalize(&way);
        captain->at = Vector2_mad(&captain->at, MIN(MIN(left, BOT_CAPTAIN_STEP), off + 1.0f), &way);
    }
    return Vector2_distance(&captain->at, to) <= stop;
}

/* 1.29.2's captain goes at its slowest member's speed and keeps that pace when the last one leaves it on the way. */
static void captain_set_pace(botCaptain_t *captain) {
    float slowest = 0.0f;
    FOR_EACH_ARRAY(edict_t *, member, captain->units) {
        float const speed = G_BotUnitAlive(*member) ? S_UnitMoveSpeed(*member) : 0.0f;
        if (speed > 0.0f && (slowest == 0.0f || speed < slowest)) slowest = speed;
    }
    if (captain->state == BOT_CAPTAIN_RETREATING) captain->pace = BOT_CAPTAIN_PACE;
    else if (slowest > 0.0f) captain->pace = slowest;
}

/* A member that no order of the captain's reaches: at work inside the mine, or hidden by the script, which 1.29.2's
 * captain left where it was. */
static bool captain_member_away(edict_t const *unit) {
    return S_GoldMineWorkerIsInside(unit) || G_UnitHasFlag(unit, UNIT_FLAG_SCRIPT_HIDDEN);
}

/* A member that no order may move now: it would also break off its spell. */
static bool captain_member_held(edict_t *unit) { return S_SpellIsChanneling(unit) || captain_member_away(unit); }

/* Choose a reachable per-unit waypoint for AI orders without changing authored movement masks.
 * BZ_COMPAT_GUESS: partial destinations can finish an order short of the common goal. */
static vec2_t captain_member_point(bot_t const *bot, edict_t const *unit, vec2_t const *goal) {
    vec2_t reachable;
    if (!(bot->flags & BOT_AMPHIBIOUS) || (bot->flags & BOT_DISABLE_PATHING)) return *goal;
    /* BZ_COMPAT_GUESS: no navigable candidate leaves the member where it stands instead of walking at the water. */
    return CM_ClosestReachablePointForRadiusFlags(&unit->s.origin2, goal, unit->collision, M_UnitStaticPathingFlags(unit),
                                                  &reachable) ? reachable : unit->s.origin2;
}

/* AImove, an attack-move, to `to` for the captain's whole group, or only for those who are not on one there yet. */
static void captain_order_out(bot_t *bot, vec2_t const *to, bool newcomers) {
    botCaptain_t *captain = &bot->captains[BOT_CAPTAIN_ATTACK];
    uint32_t const aimove = G_OrderId("AImove");
    bool published = false;
    FOR_EACH_ARRAY(edict_t *, member, captain->units) {
        edict_t *unit = *member;
        if (!G_BotUnitAlive(unit) || captain_member_held(unit)) continue;
        vec2_t const point = captain_member_point(bot, unit, to);
        if (newcomers && unit->orders->attackmove_waypoint &&
            Vector2_distance(&unit->orders->attackmove_origin, &point) <= 1.0f) continue;
        order_attackmove(unit, Waypoint_addShared(&point));
        /* 1.29.2 fires AImove for each member and reads it as the current order (#1623). */
        G_PublishIssuedPointOrder(unit, aimove, &point, unit->s.player, "AImove");
        published = true;
    }
    /* Retail runs the triggers before the AI call returns (#1734). Dispatch after walking the mutable roster. */
    if (published) G_RunEventsNow();
}

/* A member's walk home. */
static void captain_member_home(bot_t const *bot, edict_t *member) {
    botCaptain_t const *captain = &bot->captains[BOT_CAPTAIN_ATTACK];
    if (!captain->home_valid || captain_member_away(member)) return;
    vec2_t const point = captain_member_point(bot, member, &captain->home);
    unit_leavecombat(member);
    order_move(member, Waypoint_addShared(&point));
    G_PublishIssuedPointOrder(member, G_OrderId("move"), &point, member->s.player, "move"); /* #1623 */
}

/* The captain itself is on its way to `goal`, for `target` if it goes for a unit. Sent out from its home or its way back,
 * 1.29.2's comes to a group that stands far off. One that is out already keeps its place: common.ai repeats
 * AttackMoveKill every three seconds, and a member left at home would pull it back to the middle each time. */
void G_BotCaptainSetOut(botCaptain_t *captain, vec2_t const *goal, edict_t *target) {
    bool const out = captain->state == BOT_CAPTAIN_ACTIVE;
    vec2_t middle = { 0, 0 };
    uint32_t count = 0;
    captain->goal = *goal;
    captain->target = target;
    captain->born = target ? target->spawn_time : 0;
    captain->state = BOT_CAPTAIN_ACTIVE;
    captain->called = captain->fresh = false;
    captain->engaged &= out;
    captain->pace = BOT_CAPTAIN_PACE;
    captain_set_pace(captain);
    FOR_EACH_ARRAY(edict_t *, member, captain->units)
        if (G_BotUnitAlive(*member)) middle = Vector2_add(&middle, &(*member)->s.origin2), count++;
    if (out || !count) return;
    middle = Vector2_scale(&middle, 1.0f / (float)count);
    if (Vector2_distance(&captain->at, &middle) > BOT_CAPTAIN_JOIN_RANGE) captain->at = middle;
}

/* Send the captain out with its group. A retreat ends with it: AttackMoveKill, AttackMoveXY, CaptainAttack and
 * SuicidePlayer all turned 1.29.2's captain and its group round in the middle of one. */
void G_BotCaptainSend(bot_t *bot, vec2_t const *goal, edict_t *target) {
    G_BotCaptainSetOut(&bot->captains[BOT_CAPTAIN_ATTACK], goal, target);
    captain_order_out(bot, goal, false);
}

/* The captain turns home with its whole group, or with the members named in `returning`, one entry for each, when the
 * others have orders of their own. Without a group 1.29.2's is at its home at once. */
void G_BotCaptainReturn(bot_t *bot, edict_t *const *returning, botCaptainState_t state) {
    botCaptain_t *captain = &bot->captains[BOT_CAPTAIN_ATTACK];
    captain->goal = captain->home;
    captain->target = NULL;
    captain->fresh = false;
    captain->state = captain_lead(captain) ? state : BOT_CAPTAIN_IDLE;
    if (captain->state == BOT_CAPTAIN_IDLE) captain->at = captain->home_widget;
    FOR_LOOP(i, ARRAY_COUNT(captain->units))
        if (G_BotUnitAlive(captain->units[i]) && (!returning || returning[i] == captain->units[i]))
            captain_member_home(bot, captain->units[i]);
}

/* 1.29.2 ignores CaptainGoHome while the captain is near its home, on its way out too, and while it retreats. */
void G_BotCaptainGoHome(player_t *player) {
    if (player && G_BotState(PLAYER_NUM(player)) && !G_BotCaptainIsHome(player) && !G_BotCaptainRetreating(player))
        G_BotCaptainReturn(G_BotState(PLAYER_NUM(player)), NULL, BOT_CAPTAIN_RETURNING);
}

void G_BotCaptainAttack(player_t *player, float x, float y) {
    bot_t *bot = player ? G_BotState(PLAYER_NUM(player)) : NULL;
    if (bot && isfinite(x) && isfinite(y)) G_BotCaptainSend(bot, &MAKE(vec2_t, x, y), NULL);
}

/* AttackMoveKill, which common.ai repeats every three seconds while its target lives: an attack-move of the whole group
 * to where the target stands now. The captain waits there until the target is dead. */
void G_BotAttackMoveKill(player_t *player, edict_t *target) {
    bot_t *bot = player ? G_BotState(PLAYER_NUM(player)) : NULL;
    if (bot && G_BotUnitAlive(target)) G_BotCaptainSend(bot, &target->s.origin2, target);
}

/* A unit new to the group. 1.29.2 gives it 851974 and "move" on the captain itself, which walks no unit into a fight,
 * and the whole group "move" home at one of its next looks (#1623). One that fights stays in its fight until then, and
 * one the script has hidden only stops, whatever it was on (ai-assault-released.j). */
void G_BotCaptainCall(botCaptain_t *captain, edict_t *unit) {
    bool const hidden = G_UnitHasFlag(unit, UNIT_FLAG_SCRIPT_HIDDEN);
    captain->called = true;
    if (!captain->home_valid || unit_affectingcombat(unit) || (!hidden && captain_member_held(unit))) return;
    G_PublishIssuedImmediateOrder(unit, ORDER_ID_NAMELESS, unit->s.player, "");
    if (hidden) {
        G_EndCurrentOrder(unit);
        order_stop(unit);
        return;
    }
    edict_t *place = Waypoint_addShared(&captain->at);
    G_PublishIssuedTargetOrder(unit, G_OrderId("move"), place, unit->s.player, "move");
    order_move(unit, place);
}

/* BZ_COMPAT_GUESS: the captain lets go of AttackMoveKill's unit and walks on to where that stood. 1.29.2's changed
 * nothing about a CaptainAttack, and after an AttackMoveKill its group attacked the target at once from 950 away. */
void G_BotClearCaptainTargets(player_t *player) {
    botCaptain_t *captain = captain_of(player);
    if (captain) captain->target = NULL;
}

bool G_BotCaptainRetreating(player_t *player) {
    botCaptain_t const *captain = captain_of(player);
    return captain && captain->state == BOT_CAPTAIN_RETREATING;
}

bool G_BotCaptainIsHome(player_t *player) {
    botCaptain_t const *captain = captain_of(player);
    return captain && Vector2_distance(&captain->at, &captain->home) < BOT_CAPTAIN_HOME_RANGE;
}

/* Only a captain that was sent out has a goal, and a new one: the home CreateCaptains gave it. After its first trip
 * 1.29.2's answers as CaptainIsHome does at home and on its way there. */
bool G_BotCaptainAtGoal(player_t *player) {
    botCaptain_t const *captain = captain_of(player);
    if (!captain || (captain->state != BOT_CAPTAIN_ACTIVE && !captain->fresh)) return G_BotCaptainIsHome(player);
    return Vector2_distance(&captain->at, &captain->goal) < BOT_CAPTAIN_GOAL_RANGE;
}

/* The captain's look at its group each half second. After an AddAssault the new members of one that is out get its goal.
 * One at rest goes up to its home with the whole group: on AImove for a new captain, which 1.29.2 sent to its first
 * home, and on "move" after a trip. On the way home nobody stays behind: a member's own step back from a hit
 * (G_BotFleeStep) ends somewhere on it. */
static void captain_look(bot_t *bot) {
    botCaptain_t *captain = &bot->captains[BOT_CAPTAIN_ATTACK];
    bool const called = captain->called, rests = captain->state <= BOT_CAPTAIN_GATHERING;
    captain->called = false;
    captain->engaged = captain->state == BOT_CAPTAIN_ACTIVE &&
        (captain_prey(captain) || (captain->engaged && captain_foe(captain)));
    if (!called && rests) return;
    if (rests) captain->state = BOT_CAPTAIN_GATHERING;
    if (captain->state == BOT_CAPTAIN_ACTIVE || captain->fresh) {
        if (called) captain_order_out(bot, &captain->goal, true);
        return;
    }
    captain->goal = captain->home;
    FOR_EACH_ARRAY(edict_t *, member, captain->units) {
        edict_t *unit = *member;
        if (!G_BotUnitAlive(unit)) continue;
        if (called ? !captain_member_held(unit) && !unit_affectingcombat(unit) : !G_GetCurrentOrderId(unit) &&
            Vector2_distance(&unit->s.origin2, &captain->home) > BOT_CAPTAIN_REST) captain_member_home(bot, unit);
    }
}

/* The captain reached its goal and its group fights nobody there: on to a target that has walked off or that a suicide
 * wave's stage lay on the way to, its group at the nearest enemy in reach, or home by itself with CaptainRetreating
 * false (1.29.2).
 * TODO: 1.29.2 takes such an enemy at any look on the way and sends its group with "attack" (#1734). */
static void captain_arrive(bot_t *bot) {
    botCaptain_t *captain = &bot->captains[BOT_CAPTAIN_ATTACK];
    edict_t *target = captain_target(captain), *prey = target ? NULL : captain_prey(captain);
    if (prey) captain_order_out(bot, &prey->s.origin2, true);
    else if (!target) G_BotCaptainReturn(bot, NULL, BOT_CAPTAIN_RETURNING);
    else if (Vector2_distance(&target->s.origin2, &captain->at) > BOT_CAPTAIN_ARRIVE)
        G_BotCaptainSend(bot, &target->s.origin2, target);
}

/* One frame of the attack captain, before its script asks (G_BotRunFrame). */
void G_BotCaptainWalk(bot_t *bot) {
    botCaptain_t *captain = &bot->captains[BOT_CAPTAIN_ATTACK];
    bool const look = level.time % BOT_CAPTAIN_LOOK < FRAMETIME;
    if (look) captain_look(bot);
    if (captain->state == BOT_CAPTAIN_IDLE) return;
    captain_set_pace(captain);
    if (captain->state != BOT_CAPTAIN_ACTIVE) {
        float const stop = captain->state == BOT_CAPTAIN_GATHERING ? BOT_CAPTAIN_ARRIVE : BOT_CAPTAIN_REST;
        if (captain_step(captain, &captain->goal, stop, false)) captain->state = BOT_CAPTAIN_IDLE;
        return;
    }
    edict_t const *foe = captain->engaged ? captain_foe(captain) : NULL, *lead = captain_lead(captain);
    /* Alone, it is home in the instant its target is gone (1.29.2). */
    bool const lost = !lead && captain->target && !captain_target(captain);
    if (lost || (captain_step(captain, foe ? &foe->s.origin2 : &captain->goal, BOT_CAPTAIN_ARRIVE, foe) && !foe &&
        (look || !lead))) captain_arrive(bot);
}
