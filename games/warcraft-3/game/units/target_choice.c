/*
 * target_choice.c: whom a unit takes on by itself, and when it changes to another (docs/games/warcraft-3/target-choice.md).
 *
 * 1.29.2 gives each enemy in range a weight of 64 answers, yes or no (0xb23c30), and takes the heaviest, the nearest of
 * equal ones: the first answer that differs decides. A player's unit asks a dozen things, a computer's and a creep more.
 * A unit in a fight of its own goes on looking (0xb1c4f0) and turns to a heavier one, in the middle of a swing too.
 * Ours sorted three classes, took the nearest of the best and kept it, or changed for one 100 nearer (#1834, #2313).
 */
#include <float.h>
#include "g_local.h"
#include "ai/bot_enemy.h"
#include "common/difficulty.h"
#include "skills/s_skills.h"
#include "skills/attack_lost.h"
#include "units/creep_camp.h"
#include "units/moving_building.h"
#include "units/target_choice.h"

#define MAX_SIGHT_ENTITIES 256
#define AI_DEFENSE_FORT 3u // UnitBalance.defType index for Fortified
#define CREEP_WISE_LEVEL 7 // unit level; a creep below it asks nothing about armour, life or whom its enemy fights
#define CREEP_BUILDING_RANGE 1500.0f // world units from a creep's own place; it leaves buildings farther off alone (0x11b4c84)
#define CREEP_STRUCTURE_RANGE 1472.0f // world units, centre to centre; 1.29.2's Neutral Hostile Footman made after
                                      // main() walked at a Town Hall or Farm from 1470, never from 1475, by day and
                                      // at night (#1181); G_CreepStructureWalk's reach
#define CREEP_FLYER_MSEC 3000u // ms after a hit in which a creep goes for a flyer on its way as well (0x11b4c74)
#define TARGET_LOOK_FIRST 500u // ms from the look that found the target to the next one
#define TARGET_LOOK_AGAIN 1000u // ms between the looks of a unit that has a target
#define TARGET_NEAR_REACH 150.0f // world units past a computer's weapon range at which it sees a Hero or a site coming

/* The answers, heaviest first: 1.29.2's bits, its two words as one. The bits a player's units ask for are marked P. */
#define WEIGH(bit) (1ull << (bit))
#define WEIGH_VULNERABLE WEIGH(63)    // a weapon hurts it, and no Entangling Roots hold it
#define WEIGH_FACTOR_GOOD WEIGH(62)   // attack type against armour does 0.7 or more
#define WEIGH_PLAYERS WEIGH(61)       // it belongs to a player
#define WEIGH_REAL WEIGH(60)          // nobody summoned it
#define WEIGH_NOT_THEIRS WEIGH(59)    // P: it fights me, a friend or nobody, or is unarmed; an enemy's enemy waits
#define WEIGH_WANTED (WEIGH(62) | WEIGH(58)) // a Hero for Target Heroes, a tower under construction, a healing ward
#define WEIGH_SPLASH 55               // P: first of the three bits of splash_worth
#define WEIGH_ARMED WEIGH(54)         // P: it can strike
#define WEIGH_NO_STRANGERS WEIGH(53)  // P: as 59, and it is set for an enemy's enemy, too
#define WEIGH_SIEGE WEIGH(52)         // its siege weapon is at a fortified friend
#define WEIGH_BUILDS WEIGH(51)        // a worker that builds
#define WEIGH_FIGHTS_HERO WEIGH(48)   // it fights a friendly Hero
#define WEIGH_HITS_US WEIGH(47)       // as 27
#define WEIGH_REACHED WEIGH(46)       // as 26
#define WEIGH_UNPOISONED WEIGH(45)    // my poison would be its first
#define WEIGH_UNNETTED WEIGH(44)      // no Ensnare holds it
#define WEIGH_LEVEL 36                // first bit of a neutral unit's level
#define WEIGH_SOFT WEIGH(30)          // P: its armour is not Fortified
#define WEIGH_MOBILE WEIGH(29)        // P: it can walk, a net or a stun aside
#define WEIGH_FLIES WEIGH(28)         // it can walk and flies
#define WEIGH_HITS_ME WEIGH(27)       // P: it is no worker, and one of its weapons hits me
#define WEIGH_IN_REACH WEIGH(26)      // P: my weapon reaches it from here
#define WEIGH_SLOWER WEIGH(25)        // I am faster
#define WEIGH_HAS_MY_EYE WEIGH(24)    // P: I fight it already, and it is in reach
#define WEIGH_FIGHTS_ME (WEIGH(23) | WEIGH(22)) // P: it fights me
#define WEIGH_FIGHTS_US WEIGH(22)     // P: it fights a friend
#define WEIGH_BOTH_FLY WEIGH(21)      // P: so do I

/* What a damage factor is worth, from the best down; the mobile column, then that of what stands. */
static struct { float least; uint64_t mobile, stands; } const factor_worth[] = {
    { 2.0f, WEIGH(43), WEIGH(50) },
    { 1.5f, WEIGH(42), WEIGH(49) },
    { 1.0f, WEIGH(40), WEIGH(40) },
    { 0.6f, WEIGH(35), WEIGH(35) },
    { 0.4f, WEIGH(32), WEIGH(32) },
    { 0.2f, WEIGH(31), WEIGH(31) },
};

/* What life below so many points is worth. */
static struct { float below; uint64_t worth; } const life_worth[] = {
    { 100.0f, WEIGH(41) },
    { 200.0f, WEIGH(34) },
    { 300.0f, WEIGH(33) },
};

/* The types a computer of normal strength tells apart. An Altar and a Moon Well say more (type_weight); whatever else
 * trains units comes last. */
static struct { uint32_t type; uint64_t worth; } const type_worth[] = {
    { MAKEFOURCC('o','h','w','d'), WEIGH_WANTED }, /* Healing Ward */
    { MAKEFOURCC('o','t','o','t'), WEIGH_WANTED }, /* Stasis Trap */
    { MAKEFOURCC('e','d','e','n'), WEIGH(18) }, /* shops, two of the four: the program misspells the others */
    { MAKEFOURCC('u','t','o','m'), WEIGH(18) },
    { MAKEFOURCC('h','h','o','u'), WEIGH(16) }, /* food */
    { MAKEFOURCC('o','t','r','b'), WEIGH(16) },
    { MAKEFOURCC('u','z','i','g'), WEIGH(16) },
    { MAKEFOURCC('u','z','g','1'), WEIGH(16) },
    { MAKEFOURCC('u','z','g','2'), WEIGH(16) },
    { MAKEFOURCC('e','g','o','l'), WEIGH(15) }, /* gold mines */
    { MAKEFOURCC('u','g','o','l'), WEIGH(15) },
    { MAKEFOURCC('e','t','o','l'), WEIGH(14) }, /* halls */
    { MAKEFOURCC('e','t','o','a'), WEIGH(14) },
    { MAKEFOURCC('e','t','o','e'), WEIGH(14) },
    { MAKEFOURCC('h','t','o','w'), WEIGH(14) },
    { MAKEFOURCC('h','k','e','e'), WEIGH(14) },
    { MAKEFOURCC('h','c','a','s'), WEIGH(14) },
    { MAKEFOURCC('o','g','r','e'), WEIGH(14) },
    { MAKEFOURCC('o','s','t','r'), WEIGH(14) },
    { MAKEFOURCC('o','f','r','t'), WEIGH(14) },
    { MAKEFOURCC('u','n','p','l'), WEIGH(14) },
    { MAKEFOURCC('u','n','p','1'), WEIGH(14) },
    { MAKEFOURCC('u','n','p','2'), WEIGH(14) },
    { MAKEFOURCC('e','d','o','b'), WEIGH(12) }, /* where weapons are improved, and the Scout Tower */
    { MAKEFOURCC('h','l','u','m'), WEIGH(12) },
    { MAKEFOURCC('h','w','t','w'), WEIGH(12) },
    { MAKEFOURCC('o','f','o','r'), WEIGH(12) },
    { MAKEFOURCC('u','g','r','v'), WEIGH(12) },
};

#define SPLASH_FRIENDS 10 // rows of splash_worth: 0 to 9 friends caught
#define SPLASH_FOES 13    // its columns: 1 to 13 enemies
#define SPLASH_BEST 7     // the worth of a shell that spares every friend, and of any weapon without one

/* How good a place for a shell is, by the friends and the enemies it catches; -1 is no place at all (0x10eb3c0). */
static int8_t const splash_worth[SPLASH_FRIENDS][SPLASH_FOES] = {
    { 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7 },
    { 2, 4, 5, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6 },
    { 0, 1, 3, 4, 5, 5, 5, 5, 6, 6, 6, 6, 6 },
    { -1, 0, 1, 2, 3, 3, 4, 4, 5, 5, 5, 5, 5 },
    { -1, -1, 0, 0, 1, 2, 2, 3, 3, 3, 4, 4, 5 },
    { -1, -1, -1, 0, 0, 0, 1, 1, 2, 2, 2, 3, 3 },
    { -1, -1, -1, -1, -1, 0, 0, 0, 0, 1, 1, 2, 2 },
    { -1, -1, -1, -1, -1, -1, -1, 0, 0, 0, 0, 0, 0 },
    { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 0 },
    { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 },
};

/* What the weight of one target is worked out from. */
typedef struct {
    edict_t *self, *target;
    edict_t *foe;               // whom the target fights
    unitAttack_t const *weapon; // the seeker's for this target; NULL for a seeker without one
    bool low;                   // the seeker is a creep below CREEP_WISE_LEVEL
    bool mobile, reached;
} weighing_t;

static edict_t *look_self; // whose enemies look_filter passes; BoxEdicts takes no more than the candidate
static edict_t *look_found[MAX_SIGHT_ENTITIES], *splash_found[MAX_SIGHT_ENTITIES];

static bool unit_is_neutral(edict_t const *unit) { return unit->s.player >= PLAYER_NEUTRAL_AGGRESSIVE; }

static box2_t box_round(vec2_t const *at, float reach) {
    return (box2_t){ { at->x - reach, at->y - reach }, { at->x + reach, at->y + reach } };
}

/* It fights or walks an attack-move. A stunned one does neither. */
static bool unit_attacks(edict_t const *unit) {
    return unit->currentmove && unit->currentmove->proc == CAbilityAttack && unit->goalentity && unit->goalentity->inuse &&
        !unit_hasstatusstate(unit, WC3_STATUS_STATE_STUNNED);
}

/* Whom the unit fights now. Nobody on an attack-move's way: the goal is the place it goes to. That place passed for a unit
 * of Player 0's, and weighing it as a target ended the game, as it has none of a unit's state. */
static edict_t *unit_fights(edict_t const *unit) {
    return unit_attacks(unit) && !S_AttackMoveWalking(unit) ? unit->goalentity : NULL;
}

/* Whether the unit could strike now: a paused, a disarmed and an unfinished one count as unarmed (acquire-fortified.j). */
static bool unit_is_armed(edict_t const *unit) {
    return unit_has_attack(unit) && !S_UnitIsDisarmed(unit) && S_HumanCanAttack(unit) && !G_UnitHasFlag(unit, UNIT_FLAG_PAUSED) &&
        !G_GetConstruction(unit) && !G_BuildingUpgradeActive(unit);
}

/* It neither goes anywhere nor fights: after its birth, at the end of an order and on Hold Position. */
static bool unit_stands(edict_t const *unit) {
    umove_t const *move = unit->currentmove;
    return move && (move->think == ai_stand || move == &holdpos_move_stand || move == &holdpos_move_stand_ready);
}

/* Whom a shell can catch. A unit that a script has just removed is linked until the frame ends, but hidden. */
static bool splash_filter(edict_t const *ent) {
    return (ent->svflags & SVF_MONSTER) && !(ent->svflags & SVF_DEADMONSTER) && !(ent->s.renderfx & RF_HIDDEN);
}

/* The first question of a Mortar Team, a Meat Wagon or a Glaive Thrower: a lone enemy beside three friends is no target. A
 * list that names none of the friends' sides cannot hurt them. */
static int32_t splash_value(edict_t *self, edict_t const *target, unitAttack_t const *weapon) {
    if (weapon->weapon != WPN_ARTILLERY && weapon->weapon != WPN_ALINE) return SPLASH_BEST;
    UnitWeapons_t const *row = self->data.UnitWeapons;
    uint32_t const mask = !row ? 0 : weapon == &self->unit_state->attack2 ? row->attack2.areaTargets : row->attack1.areaTargets;
    uint32_t const friendly = WC3_SPLASH_FLAG_FRIEND | WC3_SPLASH_FLAG_ALLIES | WC3_SPLASH_FLAG_PLAYER;
    if ((mask & WC3_SPLASH_FLAG_SIDES) && !(mask & friendly)) return SPLASH_BEST;
    float const radius = MAX(weapon->areaFull, MAX(weapon->areaMedium, weapon->areaSmall));
    box2_t const box = box_round(&target->s.origin2, radius);
    uint32_t const count = gi.BoxEdicts(&box, splash_found, MAX_SIGHT_ENTITIES, splash_filter);
    uint32_t friends = 0, foes = 0;
    FOR_LOOP(i, count) {
        edict_t const *ent = splash_found[i];
        if (!(mask & G_TargetFlagForType(G_UnitTargetType(ent))) || ent->s.player >= MAX_PLAYERS ||
            Vector2_distance(&ent->s.origin2, &target->s.origin2) > radius + ent->collision) continue;
        if (ent->s.player == self->s.player || (level.alliances[self->s.player][ent->s.player] & (1u << ALLIANCE_HELP_RESPONSE)))
            friends++;
        else if (!G_PlayerTreatsPlayerAsAlly(self->s.player, ent->s.player))
            foes++;
    }
    return splash_worth[MIN(friends, SPLASH_FRIENDS - 1)][MIN(MAX(foes, 1), SPLASH_FOES) - 1];
}

/* What everybody asks. */
static uint64_t weigh_for_all(weighing_t const *w) {
    edict_t *self = w->self, *target = w->target;
    uint64_t weight = 0;
    if (target->unit_state->defense_type != AI_DEFENSE_FORT) weight |= WEIGH_SOFT;
    if (w->mobile) weight |= WEIGH_MOBILE | ((target->aiflags & self->aiflags & AI_FLYING) ? WEIGH_BOTH_FLY : 0);
    if (w->reached) weight |= WEIGH_IN_REACH | (unit_fights(self) == target ? WEIGH_HAS_MY_EYE : 0);
    if (!unit_is_armed(target)) return weight | WEIGH_NOT_THEIRS | WEIGH_NO_STRANGERS;
    weight |= WEIGH_ARMED;
    if (!G_UnitIsWorker(target) && S_AttackCanTarget(target, self)) weight |= WEIGH_HITS_ME;
    if (w->foe && w->foe != self && !S_SharesSpells(self, w->foe))
        return weight | (S_SpellIsEnemy(self, w->foe) ? WEIGH_NO_STRANGERS : WEIGH_NOT_THEIRS);
    if (w->foe) weight |= w->foe == self ? WEIGH_FIGHTS_ME : WEIGH_FIGHTS_US;
    else if (unit_hasstatusstate(target, WC3_STATUS_STATE_STUNNED) || (unit_fights(self) == target &&
             self->data.UnitWeapons && self->data.UnitWeapons->minimumAttackRange > 0)) weight |= WEIGH_FIGHTS_US;
    return weight | WEIGH_NOT_THEIRS | WEIGH_NO_STRANGERS;
}

/* What a computer of normal strength, and the creeps of a hard game, know of the target's type. */
static uint64_t type_weight(edict_t *target, bool eyed) {
    uint32_t const type = target->class_id;
    if (G_UnitCanReviveHeroes(target))
        return target->build && G_HeroIsReviving(target->build) ? WEIGH(20) : eyed ? WEIGH(19) : WEIGH(13);
    if (type == MAKEFOURCC('e','m','o','w')) return target->mana.value > 50.0f ? WEIGH(17) : WEIGH(16);
    FOR_LOOP(i, sizeof(type_worth) / sizeof(*type_worth))
        if (type_worth[i].type == type) return type_worth[i].worth;
    UnitProfile_t const *profile = target->data.UnitProfile;
    return profile && profile->trains && *profile->trains ? WEIGH(11) : 0;
}

/* A computer takes these for units that walk (0xb24704). */
static bool is_serpent_ward(uint32_t type) {
    return type == MAKEFOURCC('o','s','p','1') || type == MAKEFOURCC('o','s','p','2') || type == MAKEFOURCC('o','s','p','3');
}

/* A Hero that Target Heroes sends it for, or a tower that is not finished. */
static bool weigh_wanted(weighing_t const *w) {
    if (G_UnitIsHero(w->target) && w->self->s.player < MAX_PLAYERS &&
        (level.bots[w->self->s.player].flags & BOT_TARGET_HEROES)) return true;
    return G_UnitIsStructure(w->target) && G_GetConstruction(w->target) && S_UnitHasWeapon(w->target);
}

/* What a computer and a creep of level 7 ask of armour, reach and life. `skill` is 0 to 3, `melee` a melee script's. */
static uint64_t weigh_wisely(weighing_t const *w, uint32_t skill, bool melee) {
    edict_t *target = w->target;
    float const factor = w->weapon ? G_AttackTypeDamageMultiplier(w->weapon->type, target->unit_state->defense_type) : 0;
    uint64_t weight = 0;
    if (skill >= 2 && factor >= 0.7f) weight |= WEIGH_FACTOR_GOOD;
    if (skill >= 2 && (!S_UnitIsSummoned(target) || (target->aiflags & AI_ILLUSION))) weight |= WEIGH_REAL;
    FOR_LOOP(i, melee ? sizeof(factor_worth) / sizeof(*factor_worth) : 0) {
        /* The upper three count from their number on, the lower three past it. */
        if (factor < factor_worth[i].least || (factor_worth[i].least < 1.0f && factor <= factor_worth[i].least)) continue;
        weight |= w->mobile ? factor_worth[i].mobile : factor_worth[i].stands;
        break;
    }
    if (!skill) return weight;
    if ((w->reached || (w->weapon && S_AttackReachGap(w->self, target) <= TARGET_NEAR_REACH)) && weigh_wanted(w))
        weight |= WEIGH_WANTED;
    else if (w->reached) weight |= WEIGH_REACHED;
    FOR_LOOP(i, G_UnitIsWorker(target) ? 0 : sizeof(life_worth) / sizeof(*life_worth)) {
        if (target->health.value >= life_worth[i].below) continue;
        weight |= life_worth[i].worth;
        break;
    }
    return weight;
}

/* What only a computer's units and the creeps ask. A computer on Easy asks as if the game were easy, whatever it is. */
static uint64_t weigh_for_computers(weighing_t const *w, uint64_t common) {
    edict_t *self = w->self, *target = w->target;
    uint32_t const player = self->s.player;
    bool const melee = !unit_is_neutral(self) && level.bots[player].vm && level.bots[player].threat.melee;
    gameClient_t const *client = unit_is_neutral(self) ? NULL : G_GetPlayerClientByNumber(player);
    uint32_t skill = client && client->jass.ai_difficulty == WC3_AI_DIFFICULTY_NEWBIE ? 0 : level.setup.difficulty;
    static uint32_t const poison = MAKEFOURCC('A','p','o','i');
    uint64_t weight = WEIGH_UNNETTED;
    if (skill == 1 && !w->low && melee) skill = 2;
    if (common & WEIGH_HITS_ME) weight |= WEIGH_HITS_US;
    if (skill >= 2) weight |= type_weight(target, common & WEIGH_HAS_MY_EYE);
    if (w->foe && unit_is_armed(target) && S_SharesSpells(self, w->foe)) {
        if (G_UnitIsHero(w->foe)) weight |= WEIGH_FIGHTS_HERO;
        else if (skill >= 2 && w->foe->unit_state && w->foe->unit_state->defense_type == AI_DEFENSE_FORT &&
                 S_AttackWeapon(target, w->foe)->type == ATK_SIEGE) weight |= WEIGH_SIEGE;
    }
    if (!S_UnitInvulnerable(target) && !S_UnitIsEntanglingRooted(target)) weight |= WEIGH_VULNERABLE;
    if (S_UnitIsEnsnared(target)) weight &= ~WEIGH_UNNETTED;
    if (S_ResolveAbilityAlias(self, poison).alias && !G_UnitStatusLevel(target, MAKEFOURCC('B','p','o','i'))) weight |= WEIGH_UNPOISONED;
    if (skill && G_UnitIsWorker(target) && G_GetBuildwork(target) && target->currentmove && target->currentmove->proc == CAbilityBuild)
        weight |= WEIGH_BUILDS;
    if (!w->low) weight |= weigh_wisely(w, skill, melee);
    weight |= unit_is_neutral(target) ? (uint64_t)G_BotUnitLevel(target) << WEIGH_LEVEL : WEIGH_PLAYERS;
    if (!w->mobile) return weight | (is_serpent_ward(target->class_id) ? WEIGH_MOBILE : WEIGH_SLOWER);
    if (!w->low && (target->aiflags & AI_FLYING)) weight |= WEIGH_FLIES;
    return weight | (S_UnitMoveSpeed(self) > S_UnitMoveSpeed(target) ? WEIGH_SLOWER : 0);
}

uint64_t G_TargetWeight(edict_t *self, edict_t *target) {
    bool const armed = unit_has_attack(self);
    weighing_t w = {
        .self = self, .target = target, .foe = unit_fights(target),
        .weapon = armed ? S_AttackWeapon(self, target) : NULL,
        .low = unit_is_neutral(self) && G_BotUnitLevel(self) < CREEP_WISE_LEVEL,
        .mobile = !G_UnitStandsFast(target) && (!S_UnitIsBound(target) || S_UnitIsEnsnared(target)),
    };
    if (armed && !S_AttackCanTarget(self, target)) return 0;
    int32_t const splash = armed ? splash_value(self, target, w.weapon) : SPLASH_BEST;
    if (splash < 0) return 0;
    w.reached = armed && S_AttackReaches(self, target);
    uint64_t weight = weigh_for_all(&w) | (uint64_t)splash << WEIGH_SPLASH;
    if (w.low) weight &= ~WEIGH_NO_STRANGERS;
    if (unit_is_neutral(self) || S_UnitIsComputers(self)) weight |= weigh_for_computers(&w, weight);
    return weight;
}

/* Whom look_self may take on by itself at all, wherever it is and whether it is seen or not. */
static bool look_filter(edict_t const *ent) {
    if (!(ent->svflags & SVF_MONSTER) || !look_self ||
        look_self->s.player >= MAX_PLAYERS || ent->s.player >= MAX_PLAYERS ||
        ent->s.player == look_self->s.player)
        return false;
    /* Friend/enemy is the acquiring player's directional PASSIVE alliance.
     * Shared vision/control/XP alone must never suppress hostile acquisition. */
    if (G_PlayerTreatsPlayerAsAlly(look_self->s.player, ent->s.player))
        return false;
    if (ent->svflags & SVF_DEADMONSTER)
        return false;
    if (S_UnitIsHiddenFromPlayer(ent, look_self->s.player))
        return false;
    /* Warsmash excludes invulnerable units from automatic attack acquisition;
     * explicit orders still perform their own target validation. */
    if (G_UnitHasFlag(ent, UNIT_FLAG_INVULNERABLE) || unit_hasstatusstate(ent, WC3_STATUS_STATE_INVULNERABLE))
        return false;
    if (S_UnitAbilityEvent((edict_t *)ent, A_NO_ACQUIRE))
        return false;
    /* A creep lets a flyer pass by, or fight, and takes one that hovers; for 3 s after a hit it takes any (0xb1e113;
     * k4 and f1 to f6 of target-choice.j). It ignored every flyer, a Gryphon Rider parked over its camp too, and one
     * that shot at it while it fought another. A netted one is on the ground. */
    if (look_self->orders && look_self->orders->creep_guard_enabled && look_self->s.player == PLAYER_NEUTRAL_AGGRESSIVE &&
        (ent->aiflags & AI_FLYING) && !unit_stands(ent) &&
        (!look_self->hurt_time || level.time - look_self->hurt_time >= CREEP_FLYER_MSEC)) return false;
    /* Attack-capable units filter acquisition through the Attack ability's
     * authored target mask.  Structures are ordinary unit targets here; the
     * attack data decides whether they are legal instead of AI excluding every
     * building globally. */
    if (unit_has_attack(look_self)) {
        if (!S_AttackCanAutoAcquire(look_self, ent))
            return false;
    } else if (ent->runtime.flags & UNIT_BALANCE_BUILDING) {
        /* Preserve the old non-combat sight behavior: callers without an
         * ordinary weapon do not gain building candidates merely because
         * armed units may now attack structures. */
        return false;
    }
    return true;
}

bool G_MayAcquire(edict_t *self, edict_t const *enemy) {
    look_self = self;
    return look_filter(enemy);
}

/* What the seeker finds out only about one who is in range. */
static bool look_passes_over(edict_t *self, edict_t const *ent, float dist) {
    unitOrders_t const *orders = self->orders;
    /* Retry a failed automatic chase later; explicit target Attack never consults this acquisition path and remains
     * allowed immediately. */
    if (orders && orders->failed_chase_target == ent && orders->failed_chase_target_spawn == ent->spawn_time &&
        (int32_t)(orders->failed_chase_retry_at - level.time) > 0) return true;
    /* An idle neutral unit is left alone from farther than it would come itself (0xb1bfd0): 1.29.2's Footman with a range
     * of 800 took the enemy 561 away, not the creep 420 away (chase-pocket.j). */
    if (unit_is_neutral(ent) && unit_has_attack(ent) && unit_stands(ent) && S_UnitCanTranslate(self) &&
        dist > G_AcquisitionRange(ent) + self->collision) return true;
    if (unit_is_neutral(self) && orders && orders->creep_guard_enabled && G_UnitIsStructure(ent) &&
        Vector2_distance(&ent->s.origin2, &orders->creep_guard_origin) > CREEP_BUILDING_RANGE) return true;
    /* A long-range tower can use its player's shared sight, but checking invisibility alone let it fire
     * into fog. Neutral owners have no sight grid (G_FowTerrainViewers). */
    return self->s.player < PLAYER_NEUTRAL_AGGRESSIVE && !G_FowPlayerCanHoverEntity(self->s.player, ent);
}

/* On its way round the bodies that shut the straight one. */
static bool goes_round(edict_t const *unit) {
    return unit->movement && unit->movement->local_route.valid && unit->movement->local_route.dynamic_detour;
}

/* The heaviest enemy within `range`, the nearest of equal ones. `cur`, the one it fights, is the first to beat. `skip` is
 * asked only of a candidate that would beat the best so far, so an expensive test runs a few times, not once per enemy.
 * BZ_COMPAT_GUESS: whoever goes round a line of fighters to `cur` leaves it only for a heavier one. The nearest one changes
 * all along that line, and a Footman behind it walked up and down for good (crowd-melee-all.j).
 * Range counts between the two edges (#1114): a player's standing Footman measured centres once, 491 at most where
 * 1.29.2's took Peasants walking in up to 536 away (acquire-walk-in-player.j), and a crowd's back rank stood out of the
 * fight (crowd-melee.md). */
static edict_t *target_find(edict_t *self, float range, edict_t *cur, bool (*skip)(edict_t *, edict_t *)) {
    float const reach = range + self->collision;
    box2_t const box = box_round(&self->s.origin2, reach);
    look_self = self;
    uint32_t const count = range > 0 ? gi.BoxEdicts(&box, look_found, MAX_SIGHT_ENTITIES, look_filter) : 0;
    edict_t *best = cur;
    uint64_t most = cur ? G_TargetWeight(self, cur) : 0;
    float nearest = !cur ? FLT_MAX : goes_round(self) ? 0 : Vector2_distance(&cur->s.origin2, &self->s.origin2);
    FOR_LOOP(i, count) {
        edict_t *ent = look_found[i];
        float const dist = Vector2_distance(&ent->s.origin2, &self->s.origin2);
        if (ent == cur || dist > reach + ent->collision || look_passes_over(self, ent, dist)) continue;
        uint64_t const weight = G_TargetWeight(self, ent);
        if (!weight || weight < most || (weight == most && dist >= nearest) || (skip && skip(self, ent))) continue;
        best = ent, most = weight, nearest = dist;
    }
    return best;
}

/* Fix (#2990): nobody for a unit that acquires no enemy itself. A Blademaster attack-moving under Wind Walk turned on the
 * enemies on his way and broke it; 1.29.2's walked past a Footman to the order's end (wind-walk-fade.j). */
edict_t *G_FindNearestEnemy(edict_t *self, float radius) {
    return S_UnitAbilityEvent(self, A_NO_SELF_ACQUIRE) ? NULL : target_find(self, radius, NULL, NULL);
}

/* Not the chase's own target, and not one whose way is shut by standing bodies. */
static bool enemy_shut(edict_t *self, edict_t *ent) { return ent == self->goalentity || M_ChaseCrowded(self, ent); }

/* The best enemy in range other than the current target whose straight way is not shut by standing bodies: where
 * a chaser stalled behind the crowd round its target turns (attack_retarget_in_crowd, crowd-melee.md). */
edict_t *G_FindOpenEnemy(edict_t *self, float radius) { return target_find(self, radius, NULL, enemy_shut); }

static float longest_reach(edict_t const *unit) {
    return MAX(S_UnitAttackSlotEnabled(unit, 0) ? unit->unit_state->attack1.range : 0,
               S_UnitAttackSlotEnabled(unit, 1) ? unit->unit_state->attack2.range : 0);
}

/* A fight the unit took on by itself. An Attack order keeps its target, and a lure its creep. */
static bool fight_is_own(edict_t const *unit) {
    return unit->currentmove && unit->currentmove->proc == CAbilityAttack && unit->goalentity && unit->orders &&
        !unit->orders->attack_ordered && !G_CreepGuardLured(unit);
}

/* When a unit that has just taken `target` on looks round again. A hit leaves the clock of its looks alone. */
void G_TargetLookAfter(edict_t *unit, bool hit) {
    uint32_t const clock = AI_ACQUIRE_INTERVAL - (level.time + G_AcquirePhase(unit)) % AI_ACQUIRE_INTERVAL;
    if (hit && (int32_t)(unit->orders->target_look - level.time) > 0) return;
    unit->orders->target_look = level.time + (hit ? clock : TARGET_LOOK_FIRST);
}

/* The look round of a unit that fights by itself, at whatever it is: walking, in its swing or between two. It asks half as
 * far as an idle one, or as far as its weapon reaches. True when the unit has changed its target, which undoes a swing
 * short of its hit (attack_undo_windup). Fix (#2313): a creep that had taken a Farm while a paused Footman was farther off
 * hacked away at it for good; 1.29.2's turned to the Footman at its first look. */
bool G_LookForBetter(edict_t *unit) {
    if (!fight_is_own(unit) || (int32_t)(level.time - unit->orders->target_look) < 0) return false;
    edict_t *const cur = unit->goalentity;
    unit->orders->target_look = level.time + TARGET_LOOK_AGAIN;
    if (S_SpellIsChanneling(unit) || S_UnitAbilityEvent(unit, A_NO_ACQUIRE) || S_UnitAbilityEvent(unit, A_NO_SELF_ACQUIRE))
        return false;
    edict_t *best = target_find(unit, MAX(G_AcquisitionRange(unit) / 2.0f, longest_reach(unit)), cur, NULL);
    if (best == cur) return false;
    order_attack(unit, best);
    if (unit->goalentity != best) return false;
    unit->orders->target_look = level.time + TARGET_LOOK_AGAIN;
    G_RunEventsNow();
    return true;
}

/* Whether a unit in a fight of its own turns to the enemy that has just hit it (0xb249c0): to a heavier one, or an equal
 * one that is nearer. Ours stayed with its target whoever hit it. One on an attack-move's way has no target to lose and
 * turns to whomever it can strike. A stunned or a paused unit does not turn. */
bool G_TurnsToHitter(edict_t *unit, edict_t *hitter) {
    edict_t *const cur = unit_fights(unit);
    if (!unit_attacks(unit) || !unit_has_attack(unit) || cur == hitter || !fight_is_own(unit) ||
        G_UnitHasFlag(unit, UNIT_FLAG_PAUSED) || !G_MayAcquire(unit, hitter) ||
        (unit->s.player < PLAYER_NEUTRAL_AGGRESSIVE && !G_FowPlayerCanHoverEntity(unit->s.player, hitter))) return false;
    uint64_t const own = cur ? G_TargetWeight(unit, cur) : 0, his = G_TargetWeight(unit, hitter);
    return his > own || (his && his == own && Vector2_distance(&unit->s.origin2, &hitter->s.origin2) <
                                              Vector2_distance(&unit->s.origin2, &cur->s.origin2));
}

/* Fix (#1181): 1.29.2's Neutral Hostile units made after main() (camp_tier 0), with nobody to acquire, attack-moved at
 * the nearest enemy structure within CREEP_STRUCTURE_RANGE on their acquisition scan, never at a unit that far; a creep
 * made inside main() never did (build/probe attacknhA to attacknhF). Only this walk excludes camps. Filtering
 * buildings out of sight also stopped a Lost Temple guard taking a Barracks inside acquisition range (#1916). */
bool G_CreepStructureWalk(edict_t *creep) {
    edict_t *best = NULL;
    float best_dist = CREEP_STRUCTURE_RANGE;
    if (creep->s.player != PLAYER_NEUTRAL_AGGRESSIVE || creep->camp_tier) return false;
    look_self = creep;
    box2_t const box = box_round(&creep->s.origin2, CREEP_STRUCTURE_RANGE);
    uint32_t const count = gi.BoxEdicts(&box, look_found, MAX_SIGHT_ENTITIES, look_filter);
    FOR_LOOP(i, count) {
        edict_t *ent = look_found[i];
        float const d = Vector2_distance(&ent->s.origin2, &creep->s.origin2);
        if ((ent->runtime.flags & UNIT_BALANCE_BUILDING) && d < best_dist) best = ent, best_dist = d;
    }
    return best && unit_issueorder(creep, "attack", &best->s.origin2);
}
