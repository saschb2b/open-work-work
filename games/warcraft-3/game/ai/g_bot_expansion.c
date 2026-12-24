/*
 * g_bot_expansion.c -- a computer's next expansion: which Gold Mine it takes, who goes there and where the hall goes.
 *
 * The choice (#3392) is read in 1.29.2's code (0xac78d0) and measured with tools/parity/probes/ai-next-expansion.j;
 * docs/games/warcraft-3/player-ai-expansion.md has the rows. Ours took the mine nearest as the crow flies and passed over
 * those of its enemies. On Twisted Meadows two computers sent their armies at the guards of a mine nobody can walk to, and
 * stood there for the rest of the game.
 */
#include "ai/bot_enemy.h"
#include "ai/bot_expansion.h"
#include "ai/bot_hit.h"
#include "ai/bot_route.h"
#include "ai/bot_spawn_guard.h"
#include "ai/bot_units.h"
#include "skills/s_skills.h"

#define BEXP_GOLD 600 // gold; a site that holds no more is none (0xac7a46)
#define BEXP_LOOK 10000 // ms from one look for a site to the next, also when none was found (0x112d7e4)
#define BEXP_FARTHEST 20000.0f // world units as the crow flies from the computer's home to a site (the root of 0x11b4abc)
#define BEXP_HALL_REACH 1200.0f // world units from the mine to a hall of the computer's side, which takes it (0x112d7fc)
#define BEXP_HELD_REACH 1500.0f // world units from the mine to a unit of an enemy player, who holds it then (0x11b4ab8)
#define BEXP_TOWN_REACH 80 // half path cells, 2560 units; a computer's hall farther than this on foot from a mine works none
#define BEXP_TOWN_POPS 150 // queue pops for the way from a mine to such a hall (0xac7467)
#define BEXP_TOWN_SPARE 50 // queue pops the way from the next mine gets beyond what the last one took (0xac7518)
#define BEXP_PAIR_REACH 70 // half path cells, 2240 units; a mine nearer than this on foot to an older one shares its site
#define BEXP_CUT 200.0f // world units; a way comes out at most this much shorter than the crow flies, as it is cut to whole
                        // half cells at every square it crosses. Whatever lies farther than that is not searched for
#define BEXP_FACE_REACH 2.0f // ratio to a mine's nearest ground; BZ_COMPAT_GUESS: a square footprint's face is up to
                             // sqrt(2) as far, plus cell rounding; tells the mine's own face from ground past trees

/* What a computer has to do for a site, the least first: it takes the nearest of the first kind it finds any of. */
typedef enum {
    BEXP_FREE, /* walk there; creeps do not count */
    BEXP_HELD, /* fight an enemy player for it */
    BEXP_SHUT, /* nobody can walk there */
    BEXP_KINDS,
} bexpKind_t;

/* One place for an expansion. */
typedef struct {
    edict_t *mine; /* the oldest there */
    uint32_t gold; /* what it holds, together with a younger one close by */
    bool taken; /* a hall of the computer's side works it */
} bexpSite_t;

/* Scratch lists. The game runs on one thread. */
static edict_t *bexp_mines[MAX_ENTITIES];
static bexpSite_t bexp_sites[MAX_ENTITIES];

/* A Gold Mine, whether it lies open or under a Haunted or an Entangled one. */
static bool bexp_is_mine(edict_t const *mine) {
    return mine->inuse && !M_IsDead(mine) && S_GoldMineIsMine(mine) && !S_GoldMineIsOverlay(mine);
}

static float bexp_far(edict_t const *a, edict_t const *b) { return Vector2_distance(&a->s.origin2, &b->s.origin2); }

/* Whether no way between the two can be shorter than `reach` half path cells. */
static bool bexp_beyond(edict_t const *a, edict_t const *b, int32_t reach) {
    return bexp_far(a, b) > reach * WC3_BUILD_CELL + BEXP_CUT;
}

static int bexp_older(void const *a, void const *b) {
    uint32_t const x = (*(edict_t *const *)a)->serial, y = (*(edict_t *const *)b)->serial;
    return (x > y) - (x < y);
}

/* The site of `count` a younger mine belongs to, or NULL for one of its own (0xac7550). */
static bexpSite_t *bexp_shares(edict_t *mine, uint32_t count) {
    botWalk_t walk = { .hall = mine, .limit = BOT_WALK_POPS };
    int32_t nearest = BEXP_PAIR_REACH;
    bexpSite_t *site = NULL;
    FOR_LOOP(i, count) {
        walk.to = bexp_sites[i].mine;
        if (bexp_beyond(mine, walk.to, BEXP_PAIR_REACH)) continue;
        int32_t const steps = G_BotWalk(&walk);
        if (steps < 0 || steps >= nearest) continue;
        nearest = steps;
        site = &bexp_sites[i];
    }
    return site;
}

/* The map's sites in the order their mines were made, which numbers them for the scripts. Returns how many. */
static uint32_t bexp_list(void) {
    uint32_t mines = 0, count = 0;
    FILTER_BOT_UNITS(mine, bexp_is_mine(mine)) bexp_mines[mines++] = mine;
    qsort(bexp_mines, mines, sizeof(*bexp_mines), bexp_older);
    FOR_LOOP(i, mines) {
        edict_t *mine = bexp_mines[i];
        bexpSite_t *site = bexp_shares(mine, count);
        if (site) site->gold += mine->resources;
        else bexp_sites[count++] = MAKE(bexpSite_t, .mine = mine, .gold = mine->resources);
    }
    return count;
}

/* Whether the hall is a finished one of the computer or of another one that comes to its help. */
static bool bexp_is_town(player_t *player, edict_t const *hall) {
    bot_t const *owner = G_BotState(hall->s.player);
    return owner && owner->vm && !G_GetConstruction(hall) && (hall->s.player == PLAYER_NUM(player) ||
        G_GetPlayerAlliance(G_GetPlayerByNumber(hall->s.player), player, ALLIANCE_HELP_RESPONSE));
}

/* The sites of the computer's side: every one near a hall or a Haunted Mine of its own or of a player it is at peace with,
 * once that is begun, and the one that a computer's finished hall works, which may lie farther off (0xac7450, 0xac7390). */
static void bexp_take(player_t *player, uint32_t count) {
    FILTER_BOT_UNITS(hall, G_BotUnitAlive(hall) && G_BotIsSeat(hall)) {
        bool const peace = !G_BotIsHostile(player, hall), town = bexp_is_town(player, hall);
        botWalk_t walk = { .to = hall, .limit = BEXP_TOWN_POPS };
        int32_t nearest = BEXP_TOWN_REACH;
        bexpSite_t *works = NULL;
        FOR_LOOP(i, count) {
            bexpSite_t *site = &bexp_sites[i];
            if (peace && bexp_far(site->mine, hall) <= BEXP_HALL_REACH) site->taken = true;
            if (!town || bexp_beyond(site->mine, hall, BEXP_TOWN_REACH)) continue;
            uint32_t const limit = walk.limit;
            walk.hall = site->mine;
            int32_t const steps = G_BotWalk(&walk);
            walk.limit = MIN(limit, walk.used + BEXP_TOWN_SPARE);
            if (steps < 0 || steps >= nearest) continue;
            nearest = steps;
            works = site;
        }
        if (works) works->taken = true;
    }
}

/* Whether the town can work the mine. 1.29.2 gives a finished hall the mine with the shortest way on foot, if that is under
 * 2560, and no other one once that is empty (0xac7450). Ours held every mine of the map for the nearest town's: on Twisted
 * Meadows a computer whose own was empty sent its Peasants at one 2978 away that nobody can walk to, counted that gold for its
 * own and never expanded. A mine at the hall's side stays the town's, whatever is built round it later, and so does one that
 * the computer has haunted or entangled. */
bool G_BotTownReaches(botTown_t const *town, edict_t const *mine) {
    float const far = Vector2_distance(&town->origin, &mine->s.origin2);
    if (far <= BEXP_HALL_REACH) return true;
    if (far > BEXP_TOWN_REACH * WC3_BUILD_CELL + BEXP_CUT) return false;
    if (S_GoldMineIsOverlay(mine)) return true;
    botWalk_t walk = { .to = mine, .hall = town->hall, .from = town->origin, .limit = BEXP_TOWN_POPS };
    int32_t const steps = G_BotWalk(&walk);
    return steps >= 0 && steps < BEXP_TOWN_REACH;
}

/* Whether any unit or building of an enemy player is there. Creeps hold no mine: GetExpansionFoe names them. */
static bool bexp_is_held(player_t *player, edict_t const *mine) {
    FILTER_BOT_UNITS(unit, unit->s.player < PLAYER_NEUTRAL_AGGRESSIVE && G_BotUnitAlive(unit) &&
                     !(unit->s.renderfx & RF_HIDDEN) && G_BotIsHostile(player, unit) &&
                     bexp_far(unit, mine) <= BEXP_HELD_REACH) return true;
    return false;
}

/* The number of the site, or -1. The way there starts at the computer's home, or for a player whose AI has not started yet
 * at the main hall. */
static int32_t bexp_choose(player_t *player) {
    botHome_t const *home = &G_BotState(PLAYER_NUM(player))->home;
    botWalk_t walk = { .from = home->at, .limit = BOT_WALK_POPS };
    int32_t best[BEXP_KINDS] = { -1, -1, -1 };
    float length[BEXP_KINDS] = { 0 };
    if (!home->valid) {
        if (!(walk.hall = G_BotMainHall(player))) return -1;
        walk.from = walk.hall->s.origin2;
    }
    uint32_t const count = bexp_list();
    bexp_take(player, count);
    FOR_LOOP(i, count) {
        bexpSite_t const *site = &bexp_sites[i];
        float far = Vector2_distance(&walk.from, &site->mine->s.origin2);
        if (site->taken || site->gold <= BEXP_GOLD || far > BEXP_FARTHEST) continue;
        uint32_t const limit = walk.limit;
        walk.to = site->mine;
        int32_t const steps = G_BotWalk(&walk);
        bexpKind_t const kind = steps < 0 ? BEXP_SHUT : bexp_is_held(player, site->mine) ? BEXP_HELD : BEXP_FREE;
        /* Only the way to a free site shortens the search for the next one. */
        if (kind != BEXP_FREE) walk.limit = limit;
        if (steps >= 0) far = steps;
        if (best[kind] >= 0 && far >= length[kind]) continue;
        best[kind] = i;
        length[kind] = far;
    }
    FOR_LOOP(kind, BEXP_KINDS) if (best[kind] >= 0) return best[kind];
    return -1;
}

/* The mine of the next expansion, or NULL. Every native here asks this one, and the answer stands for ten seconds as long
 * as the mine itself is worth it. */
edict_t *G_BotExpansionMine(player_t *player) {
    bot_t *bot = player ? G_BotState(PLAYER_NUM(player)) : NULL;
    if (!bot) return NULL;
    botExpansion_t *next = &bot->expansion;
    edict_t *mine = next->mine.unit;
    bool const good = !mine || (mine->serial == next->mine.serial && bexp_is_mine(mine) && mine->resources > BEXP_GOLD);
    if (good && next->until && level.time <= next->until) return mine;
    next->site = bexp_choose(player);
    next->until = level.time + BEXP_LOOK;
    mine = next->site < 0 ? NULL : bexp_sites[next->site].mine;
    next->mine = MAKE(botUnit_t, mine, mine ? mine->serial : 0);
    return mine;
}

int32_t G_BotNextExpansion(player_t *player) {
    return G_BotExpansionMine(player) ? G_BotState(PLAYER_NUM(player))->expansion.site : -1;
}

/* common.ai's ExpansionAttack goes where this is not -1. Ours said (0, 0) and sent its army to the middle of the map. */
vec2_t G_BotExpansionPosition(player_t *player) {
    edict_t const *mine = G_BotExpansionMine(player);
    return mine ? mine->s.origin2 : MAKE(vec2_t, -1.0f, -1.0f);
}

/* A worker free to found an expansion: one that gathers gold by any race's ability class (S_HarvestGathers) and
 * builds something, standing in the open. It was an Ahar worker, so an Undead or Night Elf computer had none:
 * common.ai's StartExpansion gives GetExpansionPeon to SetExpansion with the race's hall or UNDEAD_MINE. A Wisp
 * inside its Entangled Mine is hidden cargo and takes no build order. */
static bool bexp_is_worker(player_t *player, edict_t *worker) {
    return G_BotUnitAlive(worker) && worker->s.player == PLAYER_NUM(player) && !G_GetConstruction(worker) &&
        !G_UnitHasFlag(worker, UNIT_FLAG_TRAINING) && !(worker->orders ? worker->orders->build_project : 0) &&
        !S_GoldMineWorkerIsInside(worker) && !(worker->s.renderfx & RF_HIDDEN) && !G_BotGuardRemoved(worker) && !G_BuildingUpgradeActive(worker) &&
        S_HarvestGathers(worker, RETURN_RESOURCE_GOLD) && worker->data.UnitProfile && worker->data.UnitProfile->builds;
}

/* The walkable region the worker shares with the mine, or 0: it gets there by its own routing. */
static uint32_t bexp_region(edict_t const *worker, edict_t const *mine) {
    float const radius = MAX(0.0f, worker->collision);
    uint32_t const region = CM_StaticRegionForRadius(&worker->s.origin2, radius);
    return region && CM_StaticRegionForRadius(&mine->s.origin2, radius) == region ? region : 0;
}

/* The worker nearest the mine of those who can walk there. For a mine nobody gets to 1.29.2 names none, and its script
 * goes on with its list. Ours named one, and SetExpansion's false for him ended the list every time. */
edict_t *G_BotExpansionPeon(player_t *player) {
    edict_t *mine = G_BotExpansionMine(player), *best = NULL;
    float nearest = 0;
    if (!mine) return NULL;
    FILTER_BOT_UNITS(worker, bexp_is_worker(player, worker)) {
        float const far = bexp_far(mine, worker);
        if ((best && far >= nearest) || !bexp_region(worker, mine)) continue;
        best = worker;
        nearest = far;
    }
    return best;
}

/* A hall serves its mine only from a site its workers walk straight to the mine from: stepping from the mine's centre
 * toward the site, the first ground a worker can stand on, within `reach`, is the mine's face on that side, and the
 * line from there to the site must be walkable. A site in the worker's walkable region can still be behind a tree line
 * from the mine; past `reach` the first ground is beyond trees that hug the mine. */
static bool bexp_faces_mine(vec2_t const *mine, vec2_t const *site, float radius, float reach) {
    float const len = Vector2_distance(mine, site);
    for (float t = 0.0f; t <= MIN(len, reach); t += WC3_BUILD_CELL * 0.5f) {
        vec2_t const face = Vector2_lerp(mine, site, t / len);
        if (CM_PointIsPathableForRadius(&face, radius)) return CM_LineIsWalkableForRadius(&face, site, radius);
    }
    return false;
}

bool G_BotSetExpansion(player_t *player, edict_t *worker, uint32_t hall_id) {
    edict_t *mine = G_BotExpansionMine(player);
    UnitBalance_t const *balance = hall_id ? G_UnitBalance(hall_id) : NULL;
    UnitProfile_t const *profile = hall_id ? G_UnitProfile(hall_id) : NULL;
    float const radius = MAX(0.0f, worker ? worker->collision : 0.0f);
    uint32_t region, count;
    float reach;
    vec2_t center, face;
    vec2_t const *sites;
    if (!mine || !worker || !bexp_is_worker(player, worker) || !balance || !profile ||
        !G_UnitIsBuilding(hall_id) || !G_WorkerCanBuild(worker, hall_id) ||
        player->stats[PLAYERSTATE_RESOURCE_GOLD] < balance->goldCost ||
        player->stats[PLAYERSTATE_RESOURCE_LUMBER] < balance->lumberCost) return false;
    center = mine->s.origin2;
    /* Fix: a site was taken only on a straight walkable line from the worker, in the main base thousands of units
     * away. On Lost Temple there was none, and SetExpansion's false ends every pass of common.ai's OneBuildLoop before
     * the House, Keep and army it asks for after the expansion (#585). A line from beside the mine failed as well:
     * the pathable point nearest a mine backed by trees is behind it, out of sight of the open side. The site and the
     * mine must be in the worker's walkable region (it gets there by its own routing), and the site must face the
     * mine. */
    if (!(region = bexp_region(worker, mine)) || !CM_ClosestPathablePointForRadius(&center, radius, &face)) return false;
    reach = BEXP_FACE_REACH * Vector2_distance(&center, &face);
    /* undead.ai expands with UNDEAD_MINE: a building made on a mine (isBuildOn) goes on the mine itself, as the
     * player's own Haunt order and Blizzard.j's IssueBuildOrderByIdLocBJ put it. The ring search below never
     * reaches a mine's centre, so the Acolyte never left. */
    if (G_UnitData(hall_id)->isBuildOn) return G_IssueBuildOrder(worker, hall_id, &center);
    /* Fix (#1605): 1.29.2's Peasant went to the build-grid site nearest the mine (G_BotExpansionSites); the first
     * site of 32-unit rings from 544 out stood (-544,-544) and (384,544) off Plunder Isle's mines where 1.29.2's
     * stood (-576,-512) and (512,576). A hall that takes no gold (Necropolis, Tree of Life) starts beside the mine,
     * where a Tree of Life can entangle it. */
    sites = G_BotExpansionSites(&center, hall_id, &count);
    FOR_LOOP(i, count) {
        vec2_t const point = sites[i];
        if (CM_StaticRegionForRadius(&point, radius) != region || !bexp_faces_mine(&center, &point, radius, reach))
            continue;
        if (G_IssueBuildOrder(worker, hall_id, &point)) {
            G_BotState(PLAYER_NUM(player))->town_spot_valid = false;
            G_BotTrace(PLAYER_NUM(player), NULL, "expansion_ordered", "worker=%d hall=%.4s point=(%.1f,%.1f)",
                worker->s.number, (cstring_t)&hall_id, point.x, point.y);
            return true;
        }
    }
    G_BotTrace(PLAYER_NUM(player), NULL, "expansion_no_site", "worker=%d hall=%.4s mine=(%.1f,%.1f)",
        worker->s.number, (cstring_t)&hall_id, center.x, center.y);
    return false;
}
