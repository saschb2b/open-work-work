#include "ai/bot_captain.h"
#include "ai/bot_hit.h"
#include "ai/bot_salve.h"
#include "core/g_event_order.h"
#include "skills/s_skills.h"

#define BOT_FLEE_UNIT_STEP 189.0f // world units; 1.29.2's Footmen, Knight and Rifleman moved this far straight away
                                  // from their attacker (#868); the flee order's length for a unit
#define BOT_FLEE_HERO_STEP 1200.0f // world units; 1.29.2's Mountain Kings and Paladins the same way from a third of
                                   // their life down (BOT_FLEE_HERO_FRACTION); a Hero's flee

/* The flee order: BOT_FLEE_UNIT_STEP for a unit, BOT_FLEE_HERO_STEP for a Hero, straight away from `foe` whichever way
 * the hall lies. Fix (#868): a wounded unit walked to its primary hall and left the fight. */
void G_BotFleeStep(edict_t *unit, edict_t const *foe) {
    vec2_t away = Vector2_sub(&unit->s.origin2, &foe->s.origin2);
    /* The walk order breaks no teleport already begun (the Staff of Teleportation's, G_BotUseCombatItem). Fix: the
     * hero read its Scroll of Town Portal here; 1.29.2's computer heroes never did in six measured flights, one
     * invulnerable 1640 from its hall with the scroll and a ready Staff in its pack.
     * Nor does it take the place of a "move": 1.29.2's walked on when they were hit during a step, on the way to their
     * captain or on the way home (0xba953b; ai-captain-step.j, scenes 3, 4 and 6). Ours stepped back at each hit.
     * And nobody steps back from an attacker its player does not see (0xb65a4e; ai-home-army.j, scene 5, 1500 off). */
    if (G_BotReadingPortal(unit) || G_GetCurrentOrderId(unit) == G_OrderId("move") ||
        !G_FowPlayerCanHoverEntity(unit->s.player, foe)) return;
    if (Vector2_len(&away) < 1.0f) return; /* on the enemy's own spot no way is away: wait for a step apart */
    Vector2_normalize(&away);
    away = Vector2_mad(&unit->s.origin2, G_UnitIsHero(unit) ? BOT_FLEE_HERO_STEP : BOT_FLEE_UNIT_STEP, &away);
    edict_t *goal = Waypoint_addShared(&away);
    if (!goal) return;
    unit_leavecombat(unit);
    order_move(unit, goal);
    if (unit->goalentity != goal || !move_is_active_order_walk(unit) || G_UnitIsHero(unit)) return;
    G_PublishIssuedPointOrder(unit, G_OrderId("move"), &away, unit->s.player, "move");
    /* A step during the walk-home fight belongs to that fight, and one of a unit that a captain leads to the captain's. A
     * script's move still cancels it. One of a wave may have come into play before the script and has no entry yet. */
    botHoming_t *it = G_BotHomingOf(unit);
    bool const led = G_BotCaptainOf(unit);
    if (!led && (!it || (it->state != BOT_HOMING_FIGHT && it->state != BOT_HOMING_STEP))) return;
    if (!it) it = G_BotTrackHome(unit);
    it->state = BOT_HOMING_STEP;
    it->own_point = away;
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
