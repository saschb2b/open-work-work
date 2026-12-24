#include "ai/bot_captain.h"
#include "ai/bot_hit.h"
#include "ai/bot_salve.h"
#include "ai/bot_spawn_guard.h"
#include "core/g_event_order.h"
#include "skills/s_skills.h"
#include "units/moving_building.h"

#define STEP_LIFE 150.0f // hit points before the hit; 1.29.2's units stepped back from a hit taken at 148 and never at
                         // 150, whatever their maximum life (200, 360 to 1000; #868)
#define STEP_BAND 10.0f // hit points above a hundred, the end included: 409.9 and a Gargoyle's full 410 stepped, 410.1 did not
#define STEP_SHORT 200.0f // world units; a weapon under it strikes hand to hand, one over it shoots (0xba966c)
#define STEP_SLOW 100.0f // world units a second; a slower unit that has a weapon never steps back (0xba95bf)

/* Whether the life is in the first STEP_BAND above one of the hundreds from `first` to `last`. */
static bool step_band(float life, float first, float last) {
    float const hundred = floorf(life / 100.0f) * 100.0f;
    return hundred >= first && hundred <= last && life - hundred <= STEP_BAND;
}

/* Whether the enemy can come after a unit that steps back: he walks, nothing holds him and he is not on Hold Position. A stun
 * does not count (0x67eca0). */
static bool step_chased(edict_t *foe) {
    return S_UnitMoveSpeed(foe) > 0 && !G_UnitStandsFast(foe) && !S_UnitIsBound(foe) && !foe->orders->holding_position;
}

/* Whether a blow steps a unit back that could go, by its life before the blow and by how far the two reach: 1.29.2's 0xba94a0,
 * with which all of ai-hit-step.j's rows agree. Fix (#868): the engine stepped every unit under 30% of its maximum life on a
 * scan, a Footman at 126 and a Knight at 250. Fix (#3395): it then asked for the life alone and stepped a Footman at 405 from a
 * Rifleman too, who shoots on, and a Hero ran from whoever stood within 800 of him. */
static bool step_wanted(edict_t *unit, edict_t *foe) {
    float const life = unit->health.value, own = S_AttackRangeOn(unit, foe), his = S_AttackRangeOn(foe, unit);
    if (!S_UnitWeaponsOn(unit)) return true;
    if (S_UnitMoveSpeed(unit) < STEP_SLOW || !S_UnitWeaponsOn(foe)) return false;
    /* Out of reach of one who does not follow. A net on him does for a unit that strikes somebody else. */
    if (!step_chased(foe) && (own > his || (S_UnitAttackTarget(unit) != foe && unit_findstatus(foe, MAKEFOURCC('B','e','n','s')))))
        return true;
    if (step_band(life, 200, 200) || ((his < STEP_SHORT || own > STEP_SHORT) && step_band(life, 300, 600))) return true;
    if (!G_UnitIsHero(unit)) return life < STEP_LIFE;
    return step_band(life, 300, 400) || S_HeroRunsFar(unit) || (G_UnitIsHero(foe) && his < STEP_SHORT && own > STEP_SHORT);
}

/* A computer's unit runs from the one that hit it, by the length S_FleeStep finds. Fix (#868): a wounded unit walked to its
 * primary hall and left the fight.
 * A step during the walk-home fight belongs to that fight, and one of a unit that a captain leads to the captain's. A
 * script's move still cancels it. One of a wave may have come into play before the script and has no entry yet. */
bool G_BotFleeStep(edict_t *unit, edict_t const *foe) {
    vec2_t point;
    if (!S_FleeStep(unit, foe, &point)) return false;
    botHoming_t *it = G_BotHomingOf(unit);
    bool const led = G_BotCaptainOf(unit);
    if (!led && (!it || (it->state != BOT_HOMING_FIGHT && it->state != BOT_HOMING_STEP))) return true;
    if (!it) it = G_BotTrackHome(unit);
    it->state = BOT_HOMING_STEP;
    it->own_point = point;
    return true;
}

/* SetUnitsFlee and SetHeroesFlee: a hit steps a unit back as it lands, before it hurts, and nothing does between hits. True
 * when it steps.
 * Not one its script has released, an image or a summoned one (0xba9501), which run like a player's when they cannot strike back.
 * Nor does the step take the place of a "move": 1.29.2's walked on when they were hit during a step, on the way to their
 * captain or on the way home (0xba953b; ai-captain-step.j, scenes 3, 4 and 6). Ours stepped back at each hit.
 * And it breaks no teleport already begun (the Staff of Teleportation's). Fix: the hero read its Scroll of Town Portal here;
 * 1.29.2's computer heroes never did in six measured flights, one invulnerable 1640 from its hall with the scroll and a ready
 * Staff in its pack. */
bool G_BotFleeHit(edict_t *unit, edict_t *foe) {
    bot_t const *bot = G_BotState(unit->s.player);
    return bot && (bot->flags & (G_UnitIsHero(unit) ? BOT_HEROES_FLEE : BOT_UNITS_FLEE)) && G_BotUnitAlive(unit) &&
        (unit->svflags & SVF_MONSTER) && (foe->svflags & SVF_MONSTER) && G_BotUnitAlive(foe) && S_SpellIsEnemy(unit, foe) &&
        !(unit->aiflags & AI_ILLUSION) && !S_UnitIsSummoned(unit) && !G_BotGuardRemoved(unit) && S_HitMovesUnit(unit, foe) &&
        G_GetCurrentOrderId(unit) != G_OrderId("move") && !G_BotReadingPortal(unit) && step_wanted(unit, foe) &&
        G_BotFleeStep(unit, foe);
}

/* The step of one that a captain leads is over. At its end the unit has raised 851974, and the captain says what is next.
 * Another order in its place, the captain's own or a script's, ends it as well, and that one goes on. One the captain at
 * home still waits for is a new one to it, as before the step. One that has left its captain since then (NULL), for the
 * trees say, is on its own. */
void G_BotStepEnded(botCaptain_t *captain, botHoming_t *it) {
    if (G_BotOwnStep(it)) return;
    bool const missed = captain && G_BotCaptainDefends(captain) && G_BotCaptainMisses(captain, it->unit);
    it->state = missed ? BOT_HOMING_OUT : BOT_HOMING_HOME;
    if (captain && G_GetIssuedOrderId(it->unit) == ORDER_ID_NAMELESS) G_BotCaptainNext(captain, it->unit);
}
