/*
 * g_bot_captain_walk.c -- where a computer's captains are: their own walk and the answers its script gets (#2139, #3391).
 *
 * 1.29.2, measured on Plunder Isle (docs/games/warcraft-3/player-ai-captain-walk.md): the attack captain is no unit. It
 * walks from its home to its goal, to the enemy its group fights and home again by itself, with or without units, and
 * CaptainIsHome, CaptainAtGoal and CaptainRetreating ask where it is. Ours had no place of its own and asked for every
 * member within 128 of the home instead, so a captain without units was never home: AMAI, which ends a retreat only
 * once its captain is, stayed in its first one for the rest of the game. The defence captain walks in the same way from
 * its home to whoever attacks the town (g_bot_home_army.c), and turning home it is there at once.
 */
#include "ai/bot_captain.h"
#include "ai/bot_enemy.h"
#include "ai/bot_threat.h"
#include "skills/s_skills.h"

#define BOT_CAPTAIN_ARRIVE 200.0f // world units; how near its goal or its group's enemy it stops: 193 to 198
#define BOT_CAPTAIN_SLOW 68.0f // units; while somebody is missing it goes at (this + the group's size) /
#define BOT_CAPTAIN_SLOW_OF 92.0f // this of its pace, 208 of 270 for three and 235 for twelve (0xad2757)
#define BOT_CAPTAIN_SIZE 16.0f // world units; its collision without a unit to take it from, one path cell
#define BOT_CAPTAIN_STEP 16.0f // world units; half a path cell, so that it turns a corner where the flow field does
#define BOT_CAPTAIN_END 128.0f // world units; four path cells before the flow field's end it goes straight on
#define BOT_CAPTAIN_LATE 500 // ms; called with its units at rest round it, it sets out so much after them: 0.56 s measured

static botCaptain_t *captain_of(player_t *player) {
    bot_t *bot = player ? G_BotState(PLAYER_NUM(player)) : NULL;
    return bot ? &bot->captains[BOT_CAPTAIN_ATTACK] : NULL;
}

/* The living unit its script sent the captain for (AttackMoveKill, a suicide wave), or NULL. */
static edict_t *captain_own_target(botCaptain_t const *captain) {
    edict_t *target = captain->target;
    return target && target->spawn_time == captain->born && G_BotUnitAlive(target) && !G_IsDeferredFree(target) ?
        target : NULL;
}

/* What the captain goes on to from its goal, with a group or without one. For a melee script's that is first of all whoever
 * attacks the town (0xad21a0): a wave that came to its goal while he was there went on to him (ai-home-army.j, scene 18). */
edict_t *G_BotCaptainTarget(botCaptain_t const *captain) {
    bot_t const *bot = G_BotCaptainBot(captain);
    edict_t *foe = bot->threat.melee ? G_BotThreatFoe(bot) : NULL;
    return foe ? foe : captain_own_target(captain);
}

/* Whether the captain is on its way to the free cell nearest `to`, where the flow field ends. Beside that cell the
 * field's directions swing to and fro, and nothing leads on from it. It asks for the field's own end: the nearest place
 * free of units too lay elsewhere beside a crowd, and to find it a frame copied the whole path map (#3394). */
static bool captain_before_end(botCaptain_t const *captain, vec2_t const *to, float size, uint8_t flags) {
    vec2_t end;
    return CM_FlowEndForRadiusFlags(to, size, flags, &end) &&
        Vector2_distance(&captain->at, &end) > BOT_CAPTAIN_END &&
        Vector2_distance(&captain->at, to) > Vector2_distance(&end, to) + CM_PathCellWorldSize();
}

/* One frame's walk toward `to`; true once the captain stands within `stop` of it. Straight over open ground, else along
 * the flow field its units walk by, which takes a few frames to build; meanwhile one that ends beside its goal leads it on.
 * From the field's end, or off the field, 1.29.2's captain walks on through the trees: it reached a goal inside a wood that
 * its Footmen could not. */
static bool captain_step(botCaptain_t *captain, vec2_t const *to, float stop) {
    edict_t const *lead = G_BotCaptainLead(captain);
    float const size = lead ? lead->collision : BOT_CAPTAIN_SIZE;
    uint8_t const flags = lead ? M_UnitStaticPathingFlags(lead) : CM_PATHING_UNWALKABLE;
    pathAccelParams_t const route = { &captain->at, to, size, flags };
    uint32_t field = 0;
    if (!CM_LineIsPathableForRadiusFlags(&captain->at, to, size, flags) &&
        captain_before_end(captain, to, size, flags) &&
        !(field = CM_RequestHeatmapForPointFlags(NULL, to, size, flags)) && !(field = CM_FlowBeside(&route))) {
        CM_AwaitFlow(&route);
        return false;
    }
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

/* One frame's walk in a fight, to within BOT_CAPTAIN_ARRIVE of its foe; true in the one that brings it there. Behind trees
 * from him 1.29.2's captain went round with its group (ai-captain-stray.j, scene 11); ours went straight through and met
 * other enemies. Now, with no open way to him, it follows the member nearest to him of those it has an open way to, and with
 * none the field its group was sent by: a new field for each step of a foe that walks would hold up everybody else's. */
static bool captain_follow(botCaptain_t *captain) {
    edict_t const *foe = G_BotCaptainFoe(captain), *lead = G_BotCaptainLead(captain);
    vec2_t const at = foe ? foe->s.origin2 : captain->foe_at;
    float const off = Vector2_distance(&captain->at, &at);
    float const size = lead ? lead->collision : BOT_CAPTAIN_SIZE;
    uint8_t const flags = lead ? M_UnitStaticPathingFlags(lead) : CM_PATHING_UNWALKABLE;
    float nearest = FLT_MAX, stop = 0;
    if (off <= BOT_CAPTAIN_ARRIVE) return false;
    /* A walk to a point swings round it by 1: with the point right at BOT_CAPTAIN_ARRIVE it ended 201 off, and never came. */
    vec2_t to = Vector2_lerp(&at, &captain->at, (BOT_CAPTAIN_ARRIVE - 2.0f) / off);
    if (!CM_LineIsPathableForRadiusFlags(&captain->at, &to, size, flags)) {
        to = captain->foe_at, stop = BOT_CAPTAIN_ARRIVE;
        FOR_EACH_ARRAY(edict_t *const, member, captain->units) {
            vec2_t const *place = &(*member)->s.origin2;
            float const dist = G_BotUnitAlive(*member) ? Vector2_distance(place, &at) : FLT_MAX;
            if (dist < nearest && CM_LineIsPathableForRadiusFlags(&captain->at, place, size, flags))
                nearest = dist, to = *place, stop = 0;
        }
    }
    captain_step(captain, &to, stop);
    return Vector2_distance(&captain->at, &at) <= BOT_CAPTAIN_ARRIVE;
}

/* 1.29.2's captain goes at its slowest member's speed and keeps that pace when the last one leaves it on the way. While it
 * waits for somebody on its way out it goes slower than that, a small group the most: 208 for three with a speed of 270.
 * One whose goal is its home does not, so the defence captain hardly ever does. */
static void captain_set_pace(botCaptain_t *captain) {
    bool const out = captain->state == BOT_CAPTAIN_ACTIVE && Vector2_distance(&captain->goal, &captain->home) > 1.0f;
    float slowest = 0.0f;
    uint32_t count = 0;
    FOR_EACH_ARRAY(edict_t *, member, captain->units) {
        float const speed = G_BotUnitAlive(*member) ? S_UnitMoveSpeed(*member) : 0.0f;
        count += G_BotUnitAlive(*member);
        if (speed > 0.0f && (slowest == 0.0f || speed < slowest)) slowest = speed;
    }
    if (out && !captain->foe && G_BotCaptainMissing(captain)) slowest *= (BOT_CAPTAIN_SLOW + count) / BOT_CAPTAIN_SLOW_OF;
    if (captain->state == BOT_CAPTAIN_RETREATING) captain->pace = BOT_CAPTAIN_PACE;
    else if (slowest > 0.0f) captain->pace = slowest;
}

/* The captain itself is on its way to `goal`, for `target` if it goes for a unit. In a fight it goes to the goal alone and
 * comes back, but AttackMoveKill leaves it there. */
void G_BotCaptainSetOut(botCaptain_t *captain, vec2_t const *goal, edict_t *target) {
    captain->goal = *goal;
    captain->target = target;
    captain->born = target ? target->spawn_time : 0;
    captain->state = BOT_CAPTAIN_ACTIVE;
    captain->fresh = captain->homeward = captain->suicide = captain->called = false;
    captain->apart = captain->foe && !target;
    captain->pace = BOT_CAPTAIN_PACE;
    captain_set_pace(captain);
}

/* Send the captain out with its group, which goes on fighting if it does. A retreat ends with it: AttackMoveKill,
 * AttackMoveXY, CaptainAttack and SuicidePlayer all turned 1.29.2's captain and its group round in the middle of one.
 * Retail runs the triggers before the AI call returns (#1734). */
void G_BotCaptainSend(botCaptain_t *captain, vec2_t const *goal, edict_t *target) {
    G_BotCaptainSetOut(captain, goal, target);
    if (captain->foe) return;
    G_BotCaptainMarch(captain, BOT_CAPTAIN_ALL);
    G_RunEventsNow();
}

/* Whether one of its group stands beside a captain at rest. */
static bool captain_hemmed(botCaptain_t const *captain) {
    if (captain->state != BOT_CAPTAIN_IDLE) return false;
    FOR_EACH_ARRAY(edict_t *const, member, captain->units)
        if (G_BotUnitAlive(*member) && !G_GetCurrentOrderId(*member) && !G_BotCaptainMisses(captain, *member)) return true;
    return false;
}

/* The captain goes to `goal` for its town's sake (0xabb930). Its lasting goal and what its script sent it for stay, and one
 * in a fight only comes there after it. Whoever strikes nobody in that fight is told to attack again then (0xacba90;
 * ai-captain-step.j, scene 1). 1.29.2's captain has a body, and with its units at rest round it it sets out after them: 0.56 s
 * in ai-home-late.j, scene 4, more than 0.38 in ally-defend.j, scene 4, less than 0.87 in ai-home-army.j, scene 6. That
 * keeps it near its home for the first three looks after a hit from afar, so that an attack that goes on does not turn the
 * whole army round in the middle of the way (G_BotArmyReturn). The caller runs the events. */
void G_BotCaptainGoTo(botCaptain_t *captain, vec2_t const *goal) {
    if (captain_hemmed(captain)) captain->late = level.time + BOT_CAPTAIN_LATE;
    captain->call = *goal;
    captain->called = true;
    captain->state = BOT_CAPTAIN_ACTIVE;
    captain->fresh = captain->homeward = false;
    if (captain->foe) {
        G_BotCaptainStrike(captain);
        return;
    }
    captain->pace = BOT_CAPTAIN_PACE;
    captain_set_pace(captain);
    G_BotCaptainMarch(captain, BOT_CAPTAIN_ALL);
}

/* The captain turns home with its whole group, which leaves a fight for it. Only its run home (BOT_CAPTAIN_RETREATING)
 * ends that fight: after CaptainGoHome it comes back (G_BotCaptainRejoin). Without a group 1.29.2's is at its home at
 * once, and the defence captain with one as well. */
void G_BotCaptainReturn(botCaptain_t *captain, botCaptainState_t state) {
    bool const alone = !G_BotCaptainLead(captain);
    if (G_BotCaptainDefends(captain)) {
        G_BotArmyReturn(captain);
        return;
    }
    captain->goal = captain->home;
    captain->target = NULL;
    captain->fresh = captain->suicide = captain->called = false;
    captain->homeward = true;
    captain->state = alone ? BOT_CAPTAIN_IDLE : state;
    if (alone) captain->at = captain->home_widget;
    else if (state == BOT_CAPTAIN_RETREATING) captain->turned = level.time;
    if (alone || state == BOT_CAPTAIN_RETREATING) captain->foe = NULL;
    captain->apart = captain->foe != NULL;
    if (captain->home_valid) G_BotCaptainMarch(captain, BOT_CAPTAIN_ALL);
}

/* 1.29.2 ignores CaptainGoHome while the captain is near its home, on its way out too, and while it retreats. */
void G_BotCaptainGoHome(player_t *player) {
    botCaptain_t *captain = captain_of(player);
    if (!captain || G_BotCaptainIsHome(player) || G_BotCaptainRetreating(player)) return;
    G_BotCaptainReturn(captain, BOT_CAPTAIN_RETURNING);
    G_RunEventsNow();
}

void G_BotCaptainAttack(player_t *player, float x, float y) {
    botCaptain_t *captain = captain_of(player);
    if (captain && isfinite(x) && isfinite(y)) G_BotCaptainSend(captain, &MAKE(vec2_t, x, y), NULL);
}

/* AttackMoveKill: the whole group goes where the target stands now, and the captain waits there until it is dead.
 * common.ai repeats the call every three seconds, which changes nothing for a captain that goes for this unit already
 * (0xac9640). Ours sent everybody on each time, also those who were waiting for a straggler. */
void G_BotAttackMoveKill(player_t *player, edict_t *target) {
    botCaptain_t *captain = captain_of(player);
    if (!captain || !G_BotUnitAlive(target) ||
        (captain->state == BOT_CAPTAIN_ACTIVE && captain_own_target(captain) == target)) return;
    G_BotCaptainSend(captain, &target->s.origin2, target);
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

/* The captain's own fight: 1.29.2 answers yes from the moment it takes an enemy until the group's order home or on, at
 * rest and on the way home too, and no while a member alone fights out of its reach. Ours asked whether a member had
 * anything it once fought: a Footman that its own Blood Mage's Flame Strike had burnt fought him for the rest of the
 * game, common.ai's SleepInCombat waited for the end of it and a stock computer never attacked again. The defence captain
 * answers the same way, for a group it does not have too: it goes for whoever attacks the town (ai-home-army.j, scene 21). */
bool G_BotCaptainInCombat(player_t *player, bool attack) {
    bot_t *bot = player ? G_BotState(PLAYER_NUM(player)) : NULL;
    return bot && bot->captains[attack ? BOT_CAPTAIN_ATTACK : BOT_CAPTAIN_DEFENSE].foe;
}

bool G_BotCaptainAway(botCaptain_t const *captain) {
    return Vector2_distance(&captain->at, &captain->home) > BOT_CAPTAIN_HOME_RANGE;
}

bool G_BotCaptainIsHome(player_t *player) {
    botCaptain_t const *captain = captain_of(player);
    return captain && !G_BotCaptainAway(captain);
}

/* Whether the captain is where its last order sent it. For a new one that is the home CreateCaptains gave it, and once it
 * has turned home the one it had then, from as far off as CaptainIsHome says yes. A later SetCaptainHome changes neither
 * (ai-captain-new-home.j). */
bool G_BotCaptainAtGoal(player_t *player) {
    botCaptain_t const *captain = captain_of(player);
    bool const out = captain && (captain->state == BOT_CAPTAIN_ACTIVE || captain->fresh);
    return captain && Vector2_distance(&captain->at, G_BotCaptainPlace(captain)) <=
        (out ? BOT_CAPTAIN_GOAL_RANGE : BOT_CAPTAIN_HOME_RANGE);
}

/* The captain is where it was sent and has found nobody to fight there (0xac9560). It goes on to a target that has walked off
 * or that a suicide wave's stage lay on the way to, and the target's place is its goal from then on. From a call it goes back
 * to the goal it had, with its last order (ai-home-late.j, scenes 4 and 7). At its goal it turns home by itself, with
 * CaptainRetreating false. One that is at home there already stays, and its group gets no order (1.29.2,
 * ai-captain-new-home.j, scene 3). */
static void captain_arrive(botCaptain_t *captain) {
    edict_t const *target = G_BotCaptainTarget(captain);
    bool const on = target ? Vector2_distance(&target->s.origin2, &captain->at) > BOT_CAPTAIN_ARRIVE :
        captain->called && Vector2_distance(&captain->goal, &captain->at) > BOT_CAPTAIN_GOAL_RANGE;
    if (target) captain->goal = target->s.origin2;
    captain->called = false;
    if (on) {
        G_BotCaptainMarch(captain, BOT_CAPTAIN_ALL);
        G_RunEventsNow();
    } else if (!target && (G_BotCaptainDefends(captain) || G_BotCaptainAway(captain))) {
        G_BotCaptainReturn(captain, BOT_CAPTAIN_RETURNING);
    }
}

/* A run home lasts until half of the group is near the captain, of three one (0xace1a0). It is home long before them, and
 * ours stopped retreating there with everybody still on the way. */
static bool captain_half_back(botCaptain_t const *captain) {
    uint32_t const size = G_BotCaptainSize(captain);
    return size - G_BotCaptainMissing(captain) >= size / 2;
}

/* The captain loses an enemy that cannot be hurt any more or has gone over to a friend, before its members let him go by
 * themselves. One that struck the town and could not be hurt then stays its enemy, though nobody can hit him
 * (ai-captain-step.j, scenes 2 and 4): ours lost him in every frame and had its group turn round at each of his hits. */
static void captain_check_foe(botCaptain_t *captain) {
    edict_t *foe = G_BotCaptainFoe(captain);
    if (!foe) return;
    captain->immune &= S_UnitInvulnerable(foe);
    bool const safe = S_UnitInvulnerable(foe) && !captain->immune;
    if (safe || !G_BotIsHostile(G_BotCaptainBot(captain)->player, foe)) G_BotCaptainLost(foe, safe);
}

/* One frame of a captain. */
static void captain_walk(botCaptain_t *captain) {
    bool const guards = G_BotCaptainDefends(captain), look = level.time % BOT_CAPTAIN_LOOK < FRAMETIME;
    uint32_t const from = level.events.write;
    captain_check_foe(captain);
    if (!guards) G_BotCaptainWeigh(captain);
    G_BotCaptainKeep(captain);
    if (look) G_BotCaptainLook(captain);
    if (level.events.write != from) G_RunEventsNow(); /* a listener may change the group before it is walked here */
    /* At rest and alone it sets out for nobody: it only knows of its town's attacker then (0xacd2b0), and whoever is made
     * meanwhile meets it at home. */
    if (captain->state == BOT_CAPTAIN_IDLE && (!captain->foe || !G_BotCaptainLead(captain))) {
        if (look && G_BotCaptainAway(captain)) G_BotCaptainGather(captain);
        return;
    }
    captain_set_pace(captain);
    if (level.time < captain->late) return;
    if (captain->foe && !captain->apart) {
        /* The defence captain can have an enemy nobody was told to attack, the town's: they walk to him with "AImove". Once it
         * stands before him all of them get their "attack", wherever they are (0xac9560, 0xaca2b0; ai-home-army.j, scenes 7,
         * 12 and 22). The attack captain's group has had it since he took its enemy. */
        if (captain_follow(captain) && guards) G_BotCaptainStrike(captain);
        if (guards && level.time % BOT_CAPTAIN_ROUND < FRAMETIME && G_BotCaptainAway(captain)) G_BotCaptainGather(captain);
        return;
    }
    bool const back = captain->state == BOT_CAPTAIN_RETURNING || captain->state == BOT_CAPTAIN_RETREATING;
    bool const there = captain_step(captain, G_BotCaptainPlace(captain), back ? BOT_CAPTAIN_REST : BOT_CAPTAIN_ARRIVE);
    if (captain->apart) {
        if (there) G_BotCaptainRejoin(captain);
    } else if (captain->state != BOT_CAPTAIN_ACTIVE) {
        if (there && (captain->state != BOT_CAPTAIN_RETREATING || captain_half_back(captain))) captain->state = BOT_CAPTAIN_IDLE;
    } else {
        /* Alone, it is home in the instant its target is gone (1.29.2). */
        bool const alone = !G_BotCaptainLead(captain), lost = alone && captain->target && !captain_own_target(captain);
        if (lost || (there && (look || alone))) captain_arrive(captain);
    }
    if (look && !there && !captain->foe && (!guards || G_BotCaptainAway(captain))) G_BotCaptainGather(captain);
}

/* One frame of a computer's captains, before its script asks (G_BotRunFrame). */
void G_BotCaptainWalk(bot_t *bot) { FOR_LOOP(i, BOT_CAPTAIN_COUNT) captain_walk(bot->captains + i); }
