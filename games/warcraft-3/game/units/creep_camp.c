/*
 * creep_camp.c - which creeps belong together, and whom a fight calls (#2267).
 *
 * 1.29.2 puts every creep into a camp as it is made or given to Neutral Hostile, a building of the creeps too: into that
 * of the nearest camp leader within CreepCampPathingCellDistance, else into one of its own, which it leads. The leader is
 * a camp's first creep, and once that one is dead the next. When a creep takes an enemy on by itself or is hit, every mate
 * of its camp calls for help, however far it stands, and each call reaches the strangers beside the mate. Measured in
 * docs/games/warcraft-3/neutral-creep-guard.md#camp-assistance-and-target-eligibility (creep-camp.j, ai-creep-camps.j).
 * The engine compared each creep's home with the caller's, so half of a wide camp stayed behind.
 */
#include "creep_camp.h"
#include "units/area_order.h"
#include "units/target_choice.h"
#include "skills/attack_lost.h"
#include "skills/s_skills.h"
#include "skills/s_ai_cast.h"
#include "games/warcraft-3/common/w3_pathing.h"

#define CREEP_ANSWER_RANGE 2000.0f // units between the edges of creep and enemy; at a Footman a Gnoll came from 2060, not 2070
#define CREEP_CALL_PAUSE 500 // ms of game time between two calls of one creep, the same as for a computer's unit (0x67e330)
#define CREEP_NEAR_MAX 256 // creeps one caller can have within CreepCallForHelp; a 1200 square holds fewer of size 32
#define CREEP_CAMP_PLACES 12 // creeps in one camp; 1.29.2's thirteenth at one spot began the next (ai-creep-camps.j)

/* A creep that counts in its camp. One that is dead or was given to a player is out of it. */
bool G_CreepInCamp(edict_t const *creep) {
    return creep->inuse && creep->creep_camp && creep->s.player == PLAYER_NEUTRAL_AGGRESSIVE && !M_IsDead((edict_t *)creep);
}

static bool creep_mates(edict_t const *a, edict_t const *b) { return a->creep_camp && a->creep_camp == b->creep_camp; }

/* The places taken in `camp`, a bit each, without the creep that is about to join. */
static uint32_t creep_camp_places(uint32_t camp, edict_t const *joins) {
    uint32_t taken = 0;
    FILTER_EDICTS(mate, mate != joins && mate->creep_camp == camp && G_CreepInCamp(mate)) taken |= 1u << mate->camp_slot;
    return taken;
}

/* edict_t.creep_camp is the serial of the creep that began the camp, so it stays a name of its own once that one is
 * gone. camp_slot is the creep's place there: it takes the first free one, a dead creep's too, and who has the first of
 * the living leads. Fix (#2139): once the creep that had begun it was dead, a camp took in nobody any more, and buildings
 * were in none, though a map makes them first and the creeps round one are its camp. A creep removed this frame still
 * counts, as in 1.29.2: maps clear an area and fill it again in one go. Wards and summoned units belong to no camp.
 * camp_spot stays where the creep that began the camp was made, whatever becomes of that one: 1.29.2 draws the camp's
 * disc there (world/g_minimap_markers.c, #3254). */
void G_CreepCampJoin(edict_t *creep) {
    float best = G_CreepGuardMisc("CreepCampPathingCellDistance", 26) * W3_PATH_CELL;
    uint32_t camp = 0, places = 0;
    creep->creep_camp = creep->camp_slot = 0;
    creep->camp_spot = creep->s.origin2;
    if (creep->targtype == TARG_WARD || S_UnitIsSummoned(creep)) return;
    FILTER_EDICTS(leader, leader != creep && G_CreepInCamp(leader)) {
        float const gap = Vector2_distance(&leader->s.origin2, &creep->s.origin2);
        /* As near to two leaders, the creep goes to the older camp. */
        if (gap > best || (gap == best && (!camp || leader->creep_camp >= camp))) continue;
        uint32_t const taken = creep_camp_places(leader->creep_camp, creep);
        if (taken & ((1u << leader->camp_slot) - 1) || taken == (1u << CREEP_CAMP_PLACES) - 1) continue;
        camp = leader->creep_camp, places = taken, best = gap;
        creep->camp_spot = leader->camp_spot;
    }
    creep->creep_camp = camp ? camp : creep->serial;
    while (places & (1u << creep->camp_slot)) creep->camp_slot++;
}

static float creep_call_radius(void) { return G_CreepGuardMisc("CreepCallForHelp", 600.0f); }

/* Does `caller` reach `creep`, whatever camp it is of? Their homes had to be as near, which was a guess: 1.29.2 looks round
 * the caller alone, so a creep that is struck far from its own camp raises the one it has come to. */
static bool creep_hears(edict_t const *creep, edict_t const *caller, float radius) {
    return Vector2_distance(&creep->s.origin2, &caller->s.origin2) <= radius + MAX(0.0f, creep->collision);
}

/* Would a hit on `other` call `creep`? */
bool G_CreepsStandTogether(edict_t const *creep, edict_t const *other) {
    return creep->s.player == other->s.player && other->orders && other->orders->creep_guard_enabled &&
        (creep_mates(creep, other) || creep_hears(creep, other, creep_call_radius()));
}

static bool creep_can_answer(edict_t const *creep) {
    return creep->inuse && creep->orders && creep->orders->creep_guard_enabled &&
        creep->s.player == PLAYER_NEUTRAL_AGGRESSIVE && !M_IsDead((edict_t *)creep) &&
        creep->orders->creep_guard_phase != CREEP_GUARD_RETURNING && !(creep->aiflags & AI_IMMOBILE) &&
        !G_UnitQueuedOrderCount(creep) && creep->currentmove && unit_has_attack(creep);
}

/* One creep hears of `enemy`. An idle or sleeping one goes for it, and one at war turns to it if it is the better target; a
 * creep under an order does neither. Nor does anyone for an invulnerable enemy (creep-flee.j, #2139): ours struck it for
 * nothing. Fix (#2979): one at war never turned; two of 1.29.2's four creeps on Lost Temple left the Barracks that a third
 * had called them to within 0.1 s (camp-split.j). */
static void creep_answer(edict_t *creep, edict_t *enemy) {
    float const reach = CREEP_ANSWER_RANGE + MAX(0.0f, creep->collision) + MAX(0.0f, enemy->collision);
    if (!creep_can_answer(creep)) return;
    bool const idle = creep->currentmove->think == ai_stand || G_UnitIsSleeping(creep);
    if (!idle && creep->orders->creep_guard_phase != CREEP_GUARD_COMBAT) return;
    if (Vector2_distance(&creep->s.origin2, &enemy->s.origin2) > reach || S_UnitInvulnerable(enemy) ||
        !S_SpellIsEnemy(creep, enemy) || !S_AttackCanTarget(creep, enemy)) return;
    if (idle) G_CreepGuardProvoke(creep, enemy);
    else if (G_TurnsToHitter(creep, enemy)) S_AttackCalled(creep, enemy);
}

/* One that a script has just removed still holds its place in the camp, but it neither calls nor hears: a creep made in the
 * same frame threw its boulder for the sake of a mate that was gone. */
static bool creep_lives(edict_t const *creep) {
    return creep->inuse && creep->s.player == PLAYER_NEUTRAL_AGGRESSIVE && !M_IsDead((edict_t *)creep) && !G_IsDeferredFree(creep);
}

/* `caller` calls for help (0x67e330): each creep in its hearing, itself too and whatever they do, goes for the enemy if it
 * can and then thinks of its spells for the caller's sake. They call nobody in turn. `first`, by whom the enemy came to
 * notice, sees to its weapon itself. A trigger that runs on the way may remove anybody. Fix (#3255): a creep called at every
 * blow, and only who came had its strangers called; in 1.29.2 a hit on a mate 0.492 s after its call drew no boulder, one
 * from 0.500 s on did. */
static void creep_call(edict_t *caller, edict_t *first, edict_t *enemy) {
    float const radius = creep_call_radius();
    vec2_t const at = caller->s.origin2;
    box2_t const box = { { at.x - radius, at.y - radius }, { at.x + radius, at.y + radius } };
    edict_t *near[CREEP_NEAR_MAX]; /* on the stack: a trigger on a creep's order can start another call */
    areaVisit_t visits[CREEP_NEAR_MAX];
    if (caller->call_time && level.time - caller->call_time < CREEP_CALL_PAUSE) return;
    caller->call_time = level.time;
    uint32_t const count = gi.BoxEdicts(&box, near, CREEP_NEAR_MAX, creep_lives);
    FOR_LOOP(i, count) visits[i] = G_AreaVisit(near[i], box.min);
    qsort(visits, count, sizeof(*visits), G_AreaVisitOrder);
    FOR_LOOP(i, count) {
        edict_t *creep = visits[i].unit;
        if (!caller->inuse || !enemy->inuse || M_IsDead(enemy)) return;
        if (creep->serial != visits[i].serial || !creep_lives(creep) || !creep_hears(creep, caller, radius)) continue;
        if (creep != first) creep_answer(creep, enemy);
        S_AITold(creep, enemy, caller);
    }
}

/* Every mate of `first` calls, one that is paused, unarmed or busy too (0xac62a0). So `first` hears of its own enemy, if one
 * of them stands near it. */
static void creep_call_camp(edict_t *first, edict_t *enemy) {
    uint32_t const camp = first->creep_camp;
    if (!camp) return;
    FILTER_EDICTS(mate, mate != first && mate->creep_camp == camp && creep_lives(mate)) {
        if (!enemy->inuse || M_IsDead(enemy)) return;
        creep_call(mate, first, enemy);
    }
}

static bool creep_can_call(edict_t const *caller, edict_t const *enemy) {
    return caller && enemy && creep_lives(caller) && caller->orders && caller->orders->creep_guard_enabled && enemy->inuse &&
        !M_IsDead((edict_t *)enemy) && S_SpellIsEnemy((edict_t *)caller, (edict_t *)enemy);
}

/* A creep took `enemy` on by itself: its camp rises before any hit (#1114). It does not call itself, so one that is alone
 * with its spell only fights (#1125). */
void G_CreepSawEnemy(edict_t *finder, edict_t *enemy) {
    if (creep_can_call(finder, enemy)) creep_call_camp(finder, enemy);
}

/* A hit, the last one too, has the camp call and then the creep itself, whose own spells had their turn before the blow
 * (S_AIHit): 1.29.2's two priests of a camp never swapped, whichever was hit (creep-opener.j). */
void G_CreepGuardCallForHelp(edict_t *victim, edict_t *attacker) {
    if (!creep_can_call(victim, attacker)) return;
    creep_call_camp(victim, attacker);
    if (creep_can_call(victim, attacker)) creep_call(victim, victim, attacker);
}
