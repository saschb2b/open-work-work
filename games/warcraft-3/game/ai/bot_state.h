/* Parts of bot_t (g_local.h) with their own sources in ai/. Included by g_local.h once its entity types stand. */
#ifndef BOT_STATE_H
#define BOT_STATE_H

#include "common/shared.h"

struct edict_s;

/* Where a computer's unit stands with its AI's gathering (g_bot_home.c): sent home and not yet gathered, gathered
 * with AImove and on its way, or home (or ordered elsewhere after the AImove), which is never gathered again; or
 * answering a hit taken on its walk home until that attacker is gone (G_BotHomeHit); or sent to an ally's attacked
 * building until its order there ends (ai/g_bot_defend.c). */
typedef enum {
    BOT_HOMING_OUT,
    BOT_HOMING_GATHERED,
    BOT_HOMING_HOME,
    BOT_HOMING_FIGHT,
    BOT_HOMING_STEP,
    BOT_HOMING_DEFEND,
} botHomingState_t;

/* A computer's unit that came into play while its AI ran (G_BotSendHome), until RemoveGuardPosition, its death or
 * the AI's end. */
typedef struct {
    struct edict_s *unit;
    uint32_t spawn_time; /* the unit's, so a reused edict is never taken for it */
    uint32_t idle_order; /* the Hero's own cast to resume from, cleared by a different order */
    botHomingState_t state;
    struct edict_s *foe; /* BOT_HOMING_FIGHT: the attacker answered, NULL otherwise; held with foe_born as `unit` is */
    uint32_t foe_born; /* the attacker's spawn_time, so a freed and reused edict is never taken for it */
    vec2_t foe_at; /* where the attacker last stood, the point of the attack issued once it is gone */
    vec2_t flee_point; /* BOT_HOMING_STEP: distinguish the fight's step from a replacement move */
} botHoming_t;

#define BOT_TOWN_TREES 8 // trees; 1.29.2's woodcutting list of a computer town held 8 in every probe (#1226); bounds botTown_t.trees

/* One slot of a town's woodcutting list (g_bot_tree.c). A slot whose tree is gone keeps its place and its trip until
 * a tree takes it, and one that never held a tree has the trip 0 and so sorts first (#2725). */
typedef struct {
    struct edict_s *tree;
    uint32_t spawn_time; /* the tree's, so a freed and reused edict is never taken for it */
    int32_t trip; /* G_BotTreeRoute's score when the tree joined: 1.29.2 never measures a listed tree again (#2725) */
} botTree_t;

/* One AI town of a player (bot_t.towns; g_bot.c and the town natives of api_ai.h). Its index is the town id of
 * common.ai and never changes. A town is the place a hall stood on first and outlives that hall: the site keeps its
 * mine, its units and its build centre, so the script can ask for a hall there again after loading. */
typedef struct {
    vec2_t origin; /* the hall's position, as last seen standing */
    struct edict_s *hall; /* the standing hall; NULL once it is lost, until a hall stands at the site again */
    uint32_t spawn_time; /* the hall's, so a recycled edict is not taken for it */
    /* The woodcutting list (G_BotNextTree): filled at the town's first wood pass and kept, its woodcutters sent to
     * its slots in turn. */
    botTree_t trees[BOT_TOWN_TREES];
    uint32_t nexttree; /* the slot the next woodcutter goes to */
} botTown_t;

/* What TownThreatened answers for (ai/g_bot_threat.c): the enemy whose hit began it and when the answer ends. */
typedef struct {
    struct edict_s *unit; /* the attacker, NULL when no hit counts; held with `born` as botHoming_t.unit is */
    uint32_t born; /* the attacker's spawn_time */
    uint32_t beat; /* ms, game time of CreateCaptains: a SetMeleeAI script looks at its threat each second from here */
    uint32_t hold; /* looks left before the answer ends, 0 before the first one */
    bool captains; /* CreateCaptains ran: without it 1.29.2 never answers true */
    bool melee; /* SetMeleeAI ran last; StartMeleeAI alone leaves the campaign's shorter answer */
    bool leads; /* StopGathering ran: every unit made since is the army's, not only what a captain took */
} botThreat_t;

#endif
