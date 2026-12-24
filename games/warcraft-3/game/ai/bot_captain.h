#ifndef BOT_CAPTAIN_H
#define BOT_CAPTAIN_H

#include "g_local.h"
#include "skills/s_skills.h" // returnResource_t

/* A computer's captains, between the sources that share one. The natives' entry points are in g_local.h. */

/* 1.29.2's captain is `range` from a place when the distance squared is 2 * range * range + 5000 or less (0xad2210): 500 for
 * its home, where it answered yes 688 to 704 away and no from 711, and 200 for its goal, yes 239 to 286 and no from 297. */
#define BOT_CAPTAIN_HOME_RANGE 710.6f // world units; CaptainIsHome
#define BOT_CAPTAIN_GOAL_RANGE 291.5f // world units; CaptainAtGoal
#define BOT_CAPTAIN_REST 500.0f // world units; how near its home it stops on the way back: 487 to 498
#define BOT_CAPTAIN_LOOK 500 // ms of game time between two decisions for its group, and between two looks at both sides
#define BOT_CAPTAIN_ROUND 1000 // ms of game time between two rounds of its group: who is near, and who has nothing to do
#define BOT_CAPTAIN_TURN 300 // ms of game time; a hit so soon after it took an enemy or turned home changes nothing (about 0.3 s)
#define BOT_CAPTAIN_THERE 300.0f // world units; so near its captain's goal a member has arrived: past any place in a grid of 12
#define BOT_CAPTAIN_PACE 522.0f // world units a second; without a group, and running home from a fight

/* Which of a captain's group an order is for. */
typedef enum {
    BOT_CAPTAIN_ALL,
    BOT_CAPTAIN_FREE, /* those who do not fight */
} botCaptainWho_t;

typedef struct {
    uint32_t id; /* order id: "AImove", "attack" or "move" */
    vec2_t to;
    botCaptainWho_t who;
} botCaptainOrder_t;

/* The computer whose captain this is, and which of its two. */
static inline bot_t *G_BotCaptainBot(botCaptain_t const *captain) {
    return level.bots + ((char const *)captain - (char const *)level.bots) / (ptrdiff_t)sizeof(*level.bots);
}
static inline bool G_BotCaptainDefends(botCaptain_t const *captain) {
    return captain == G_BotCaptainBot(captain)->captains + BOT_CAPTAIN_DEFENSE;
}
/* Where it goes now. */
static inline vec2_t const *G_BotCaptainPlace(botCaptain_t const *captain) {
    return captain->called ? &captain->call : &captain->goal;
}

/* ai/g_bot_assault.c: who they lead */
void G_BotClearCaptains(bot_t *bot);
void G_BotCaptainAdd(botCaptain_t *captain, edict_t *unit);
void G_BotCaptainDrop(botCaptain_t *captain, uint32_t index);
void G_BotCaptainPrune(bot_t *bot);
uint32_t G_BotCaptainSize(botCaptain_t const *captain);

/* ai/g_bot_captain_home.c: where they are at home */
void G_BotTownHome(bot_t *bot);
void G_BotHallLost(edict_t const *lost);

/* ai/g_bot_captain_orders.c: what a captain's group is told */
edict_t *G_BotCaptainLead(botCaptain_t const *captain);
edict_t *G_BotCaptainMemberFoe(edict_t *unit);
bool G_BotCaptainOffMap(edict_t const *unit);
bool G_BotCaptainMemberCalled(edict_t const *unit);
void G_BotCaptainOrder(botCaptain_t *captain, botCaptainOrder_t const *order);
void G_BotCaptainOrderOne(botCaptain_t *captain, edict_t *unit, botCaptainOrder_t const *order);
void G_BotCaptainMarch(botCaptain_t *captain, botCaptainWho_t who);
uint32_t G_BotCaptainLastOrder(botCaptain_t const *captain);
void G_BotCaptainJoin(botCaptain_t *captain);
void G_BotCaptainCall(botCaptain_t *captain, edict_t *unit);
void G_BotCaptainRecall(botCaptain_t const *captain, edict_t *unit, uint32_t order);
void G_BotCaptainNext(botCaptain_t *captain, edict_t *unit);
void G_BotCaptainGather(botCaptain_t const *captain);

/* ai/g_bot_captain_stray.c: who of a captain's group is not near it */
bool G_BotCaptainAwait(botCaptain_t *captain, edict_t *unit);
void G_BotCaptainForget(botCaptain_t *captain, edict_t const *unit);
bool G_BotCaptainMisses(botCaptain_t const *captain, edict_t const *unit);
uint32_t G_BotCaptainMissing(botCaptain_t const *captain);
float G_BotCaptainReach(botCaptain_t const *captain);
void G_BotCaptainKeep(botCaptain_t *captain);

/* ai/g_bot_captain.c: its fight */
void G_BotCaptainStrike(botCaptain_t *captain);
void G_BotCaptainLook(botCaptain_t *captain);
void G_BotCaptainLetGo(botCaptain_t *captain);
void G_BotCaptainRejoin(botCaptain_t *captain);
botCaptain_t *G_BotCaptainOf(edict_t const *unit);
edict_t *G_BotCaptainFoe(botCaptain_t const *captain);
void G_BotCaptainSetFoe(botCaptain_t *captain, edict_t *foe);
bool G_BotCaptainCanHit(botCaptain_t const *captain, edict_t *foe);

/* ai/g_bot_captain_odds.c: whether it is strong enough for that fight and to go on */
void G_BotCaptainWeigh(botCaptain_t *captain);
uint32_t G_BotCaptainFighters(botCaptain_t const *captain);
bool G_BotCaptainGivesUp(botCaptain_t const *captain);
void G_BotCaptainReconsider(botCaptain_t *captain);

/* ai/g_bot_captain_walk.c: where it is and what it goes for */
void G_BotCaptainWalk(bot_t *bot);
bool G_BotCaptainAway(botCaptain_t const *captain);
edict_t *G_BotCaptainTarget(botCaptain_t const *captain);
void G_BotCaptainSetOut(botCaptain_t *captain, vec2_t const *goal, edict_t *target);
void G_BotCaptainSend(botCaptain_t *captain, vec2_t const *goal, edict_t *target);
void G_BotCaptainGoTo(botCaptain_t *captain, vec2_t const *goal);
void G_BotCaptainReturn(botCaptain_t *captain, botCaptainState_t state);

/* ai/g_bot_home_army.c: what is the defence captain's alone */
bool G_BotArmyLed(bot_t const *bot);
bool G_BotTakePost(edict_t *unit);
void G_BotEnlist(edict_t *unit);
void G_BotEnlistAll(bot_t *bot);
void G_BotArmyBack(edict_t *unit);
void G_BotCallGhouls(bot_t *bot);
bool G_BotKeepsGhoul(bot_t const *bot, edict_t const *unit);
void G_BotArmyOrdered(edict_t *unit, uint32_t order);
void G_BotArmyArrive(botCaptain_t *captain, botHoming_t *it);
void G_BotArmyGoOn(botCaptain_t *captain);
void G_BotArmyReturn(botCaptain_t *captain);

/* ai/g_bot_flee_step.c */
void G_BotStepEnded(botCaptain_t *captain, botHoming_t *it);

/* ai/g_bot_home.c */
botHoming_t *G_BotHomingOf(edict_t const *unit);
botHoming_t *G_BotTrackHome(edict_t *unit);
bool G_BotOwnStep(botHoming_t const *it);
void G_BotWalkHome(edict_t *unit, botCaptain_t const *captain);
void G_BotHomeTaken(edict_t const *unit);
void G_BotBringLumber(edict_t *unit);
bool G_BotHarvesting(edict_t *unit, returnResource_t resource);
void G_BotWorkAgain(edict_t *unit);
void G_BotMoveWidgets(bot_t *bot);

#endif
