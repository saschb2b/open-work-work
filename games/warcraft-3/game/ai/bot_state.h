/* Parts of bot_t (g_local.h) with their own sources in ai/. Included by g_local.h once its entity types stand. */
#ifndef BOT_STATE_H
#define BOT_STATE_H

#include "common/shared.h"

struct edict_s;

/* AI captain role selecting attack versus defense force ownership. */
typedef enum {
    BOT_CAPTAIN_ATTACK,
    BOT_CAPTAIN_DEFENSE,
    BOT_CAPTAIN_COUNT,
} botCaptainType_t;

/* What a captain is at; its own walk follows from it (ai/g_bot_captain_walk.c). Only BOT_CAPTAIN_RETREATING answers
 * CaptainRetreating, and InitAssault changes none of them (1.29.2). The defence captain knows the first three: turning
 * home it is there at once. */
typedef enum {
    BOT_CAPTAIN_IDLE, /* at rest, at its home or where a script put it */
    BOT_CAPTAIN_GATHERING, /* the same, but going up to its home with a group that has new members */
    BOT_CAPTAIN_ACTIVE, /* sent out to its goal */
    BOT_CAPTAIN_RETURNING, /* on its way home: CaptainGoHome, or a goal with nothing to fight */
    BOT_CAPTAIN_RETREATING, /* running home from a fight, won or lost, ahead of its group */
} botCaptainState_t;

/* A member of an attack captain's group that is not near the captain (ai/g_bot_captain_stray.c). */
typedef struct {
    struct edict_s *unit;
    bool lost; /* it was so far off that the captain has called it, or it is new: no second call until it was near */
} botStray_t;

/* Player AI force membership, goal and own place of one captain. 1.29.2's captains are no units but walk the map by
 * themselves, and CaptainIsHome and CaptainAtGoal ask where the attack captain is, not where its units are
 * (docs/games/warcraft-3/player-ai-captain-walk.md). The defence captain leads whoever is at home, and its goal is where
 * they gather (player-ai-home-army.md). */
typedef struct {
    ARRAY(struct edict_s *, units); /* the first `claimed` are those AddAssault counted since InitAssault */
    ARRAY(botStray_t, strays); /* those of them it waits for; a member without an entry was near at the last round */
    uint32_t claimed, desired; /* units counted and asked for since InitAssault */
    bool full; /* CaptainIsFull: InitAssault ran, and every AddAssault since got as many as it asked for */
    bool home_valid; /* home is the town's (G_BotTownHome) or a script's SetCaptainHome, not the unset (0, 0) */
    bool fresh; /* not out yet since CreateCaptains: its goal is the home it got then, whatever SetCaptainHome said */
    bool apart; /* sent on or home by its script in the middle of a fight: it walks there alone and then back to `foe` */
    bool homeward; /* it has turned home and taken no enemy since: its group's order is "move", at rest too, else "AImove" */
    bool suicide; /* a suicide native sent it: no trouble at home calls it back */
    bool called; /* it goes to `call` first: the town's attacker, or its target where that has walked to */
    vec2_t home, goal, call; /* world; the goal outlasts a call, so a wave goes on to it and the home army gathers there */
    vec2_t home_widget; /* the free cell at the home, where the captain stands and new units walk */
    vec2_t at; /* where the captain itself stands */
    float pace; /* world units a second; its slowest member's, and still that once the last one has left it */
    struct edict_s *target; /* the unit it goes for, or NULL; held with `born` as botHoming_t.unit is */
    uint32_t born; /* the target's spawn_time */
    /* Its fight (ai/g_bot_captain.c), from the enemy it takes until its group has nobody left to fight: CaptainInCombat. */
    struct edict_s *foe; /* the enemy it goes to, NULL at peace; held with `foe_born`, and no longer alive for a while */
    uint32_t foe_born; /* the foe's spawn_time */
    vec2_t foe_at; /* the point of the group's "attack": the foe's place at the last look at which one of them fought him */
    uint32_t blow; /* ms, game time of its group's last blow at an enemy or of their first meeting, 0 until one takes him up */
    uint32_t turned; /* ms, game time at which it last took an enemy or turned home: hits right after that count nothing */
    uint32_t late; /* ms, game time until which it still stands where its units were at rest round it: they set out first */
    bool weak; /* what stood round it at its last look outweighed its side (ai/g_bot_captain_odds.c): a hit sends it home */
    bool early; /* it fought this enemy before he struck the town: his last place becomes its goal even if he is removed */
    bool immune; /* nobody could hurt this enemy when it took him from its town, or since: that does not end the fight */
    botCaptainState_t state;
} botCaptain_t;

/* Where a computer's unit stands with its AI's gathering (g_bot_home.c): sent home and not yet gathered, gathered
 * with AImove and on its way, or home (or ordered elsewhere after the AImove), which is never gathered again; or
 * answering a hit taken on its walk home until that attacker is gone (G_BotHomeHit). One of the defence captain's
 * (ai/g_bot_home_army.c) is out until its first order, then on a walk for the captain or home: BOT_HOMING_LED together with
 * others, BOT_HOMING_GATHERED sent alone, the end of whose walk is told twice. */
typedef enum {
    BOT_HOMING_OUT,
    BOT_HOMING_GATHERED,
    BOT_HOMING_HOME,
    BOT_HOMING_FIGHT,
    BOT_HOMING_STEP,
    BOT_HOMING_LED,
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
    vec2_t own_point; /* of the step or the captain's order: tells it from an order of a script's */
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

/* What TownThreatened answers for (ai/g_bot_threat.c): the enemy the captains go for since a hit on the town, and how long
 * the defence captain keeps to an enemy it gets no hold of. */
typedef struct {
    struct edict_s *unit; /* the attacker, NULL when no hit counts; held with `born` as botHoming_t.unit is */
    uint32_t born; /* the attacker's spawn_time */
    uint32_t beat; /* ms, game time of CreateCaptains: the defence captain looks at its enemy each second from here */
    uint32_t hold; /* looks left before it lets that enemy go */
    bool told; /* the captains have heard of a hit since the last even second: the next ones change nothing */
    bool captains; /* CreateCaptains ran: without it 1.29.2 never answers true */
    bool melee; /* SetMeleeAI ran last; StartMeleeAI alone leaves the campaign's shorter answer */
    bool leads; /* StopGathering ran: every unit made since is the army's, not only what a captain took */
} botThreat_t;

/* A unit kept across frames. */
typedef struct {
    struct edict_s *unit;
    uint32_t serial; /* the unit's, so a freed and reused edict is never taken for it */
} botUnit_t;

/* Where the computer itself is at home (ai/g_bot_captain_home.c): between its main hall and that hall's mine as its AI
 * starts, at another hall once that one is lost. Its ways to an expansion begin there. SetCaptainHome does not change it. */
typedef struct {
    vec2_t at;
    bool valid; /* its AI has started */
} botHome_t;

/* The Gold Mine the computer's expansion natives speak of (ai/g_bot_expansion.c). */
typedef struct {
    botUnit_t mine; /* NULL for none */
    int32_t site; /* the number of its site as GetNextExpansion gives it, -1 for none */
    uint32_t until; /* ms, last game time at which this answer stands, also the one that there is none; 0 before the first */
} botExpansion_t;

/* What a computer's script is told of its enemies (ai/g_bot_enemy.c). */
typedef struct {
    ARRAY(botUnit_t, left); /* StartGetEnemyBase's enemies, the newest first; freed once the search is through them */
    uint32_t next; /* the one of them whose way is measured next */
    bool search; /* WaitGetEnemyBase: the search is not through yet */
    int32_t walk; /* half path cells, how far on foot `base` is from the computer's nearest hall */
    botUnit_t base; /* GetEnemyBase: the nearest found so far */
    botUnit_t mega; /* GetMegaTarget, from its last look */
} botEnemies_t;

#endif
