#ifndef BOT_CAPTAIN_H
#define BOT_CAPTAIN_H

#include "g_local.h"

/* A computer's captains, between the sources that share one. The natives' entry points are in g_local.h. */

/* 1.29.2's captain is `range` from a place when the distance squared is 2 * range * range + 5000 or less (0xad2210): 500 for
 * its home, where it answered yes 688 to 704 away and no from 711, and 200 for its goal, yes 239 to 286 and no from 297. */
#define BOT_CAPTAIN_HOME_RANGE 710.6f // world units; CaptainIsHome
#define BOT_CAPTAIN_GOAL_RANGE 291.5f // world units; CaptainAtGoal
#define BOT_CAPTAIN_REST 500.0f // world units; how near its home it stops on the way back: 487 to 498
#define BOT_CAPTAIN_LOOK 500 // ms of game time between two decisions for its group, and between two looks at both sides
#define BOT_CAPTAIN_TURN 300 // ms of game time; a hit so soon after it took an enemy or turned home changes nothing (about 0.3 s)

/* Which of the attack captain's group an order is for. */
typedef enum {
    BOT_CAPTAIN_ALL,
    BOT_CAPTAIN_FREE, /* those who do not fight */
} botCaptainWho_t;

typedef struct {
    uint32_t id; /* order id: "AImove", "attack" or "move" */
    vec2_t to;
    botCaptainWho_t who;
} botCaptainOrder_t;

/* ai/g_bot_assault.c: who they lead */
void G_BotClearCaptains(bot_t *bot);
void G_BotCaptainDrop(botCaptain_t *captain, uint32_t index);
void G_BotCaptainPrune(bot_t *bot);

/* ai/g_bot_captain_home.c: where they are at home */
void G_BotTownHome(bot_t *bot);
void G_BotHallLost(edict_t const *lost);

/* ai/g_bot_captain_orders.c: what the attack captain's group is told */
edict_t *G_BotCaptainLead(botCaptain_t const *captain);
edict_t *G_BotCaptainMemberFoe(edict_t *unit);
bool G_BotCaptainOffMap(edict_t const *unit);
void G_BotCaptainOrder(bot_t *bot, botCaptainOrder_t const *order);
void G_BotCaptainOrderOne(bot_t *bot, edict_t *unit, botCaptainOrder_t const *order);
void G_BotCaptainMarch(bot_t *bot, botCaptainWho_t who);
void G_BotCaptainJoin(botCaptain_t *captain);
void G_BotCaptainCall(botCaptain_t *captain, edict_t *unit);
void G_BotCaptainRecall(botCaptain_t const *captain, edict_t *unit, cstring_t name);
void G_BotCaptainGather(botCaptain_t const *captain);

/* ai/g_bot_captain_stray.c: who of them is not near the captain */
bool G_BotCaptainAwait(botCaptain_t *captain, edict_t *unit);
void G_BotCaptainForget(botCaptain_t *captain, edict_t const *unit);
bool G_BotCaptainMisses(botCaptain_t const *captain, edict_t const *unit);
uint32_t G_BotCaptainMissing(botCaptain_t const *captain);
float G_BotCaptainReach(botCaptain_t const *captain);
void G_BotCaptainKeep(bot_t *bot);

/* ai/g_bot_captain.c: its fight */
void G_BotCaptainLook(bot_t *bot);
void G_BotCaptainRejoin(bot_t *bot);
botCaptain_t *G_BotCaptainOf(edict_t const *unit);
edict_t *G_BotCaptainFoe(botCaptain_t const *captain);

/* ai/g_bot_captain_odds.c: whether it is strong enough for that fight and to go on */
void G_BotCaptainWeigh(bot_t *bot);
uint32_t G_BotCaptainFighters(bot_t const *bot);
bool G_BotCaptainGivesUp(bot_t const *bot);
void G_BotCaptainReconsider(bot_t *bot);

/* ai/g_bot_captain_walk.c: where it is and what it goes for */
void G_BotCaptainWalk(bot_t *bot);
bool G_BotCaptainAway(botCaptain_t const *captain);
edict_t *G_BotCaptainTarget(botCaptain_t const *captain);
void G_BotCaptainSetOut(botCaptain_t *captain, vec2_t const *goal, edict_t *target);
void G_BotCaptainSend(bot_t *bot, vec2_t const *goal, edict_t *target);
void G_BotCaptainReturn(bot_t *bot, botCaptainState_t state);

/* ai/g_bot_home.c */
void G_BotHomeTaken(edict_t const *unit);

#endif
