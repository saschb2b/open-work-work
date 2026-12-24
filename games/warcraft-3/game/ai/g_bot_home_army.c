/*
 * g_bot_home_army.c -- the units a computer has at home and what is their captain's alone (#3391, #2954, #1783).
 *
 * 1.29.2, measured on Plunder Isle (docs/games/warcraft-3/player-ai-home-army.md): once its script has called StopGathering,
 * as common.ai's InitAI does, a computer's defence captain leads every new fighter that no guard post wants, and whatever
 * a wave leaves behind. It moves and fights with them as the attack captain does with the wave: one order for all of them,
 * none while somebody is missing. Ours led nobody. Each new unit was gathered by itself and stood at the home from then on,
 * whatever happened to the town, but for an ally's building.
 *
 * What differs from the attack captain: it goes to whoever attacks the town (g_bot_threat.c), it is home at once when it
 * turns back, and a script sends it nowhere.
 */
#include "ai/bot_captain.h"
#include "ai/bot_release.h"
#include "ai/bot_threat.h"
#include "ai/bot_units.h"
#include "core/g_event_order.h"
#include "units/held_orders.h"

#define BOT_GHOUL MAKEFOURCC('u', 'g', 'h', 'o') // unit type; the one woodcutter that fights for its town

/* Whether the defence captain leads who is at home. A script without StopGathering or CreateCaptains has no such army. */
bool G_BotArmyLed(bot_t const *bot) {
    return bot->threat.leads && bot->threat.captains && bot->captains[BOT_CAPTAIN_DEFENSE].home_valid;
}

/* A new unit fills an open guard post of its type and is in no army then (0xac17c0). A Hero does not. */
bool G_BotTakePost(edict_t *unit) {
    bot_t *bot = &level.bots[unit->s.player];
    if (!bot->threat.leads || !bot->threat.captains || G_UnitIsWorker(unit) || G_UnitIsHero(unit)) return false;
    FOR_EACH_ARRAY(botGuardPost_t, post, bot->guards) {
        if (post->class_id != unit->class_id || G_BotPostHeld(bot, post)) continue;
        post->unit = unit;
        post->replacement_pending = false;
        unit_issueorder(unit, "attack", &post->origin);
        return true;
    }
    return false;
}

/* The defence captain has the unit from now on, if it is a fighter that nobody else has: no worker, no Ghoul at the trees,
 * nobody the script has released. It waits for the unit as for any new one. */
void G_BotEnlist(edict_t *unit) {
    bot_t *bot = &level.bots[unit->s.player];
    botCaptain_t *captain = bot->captains + BOT_CAPTAIN_DEFENSE;
    if (!G_BotArmyLed(bot) || !G_BotUnitAlive(unit) || G_UnitIsWorker(unit) || G_UnitIsStructure(unit) ||
        !G_BotUnitFree(bot, unit) || G_BotHoldsPost(bot, unit) || G_BotGatherer(unit, NULL)) return;
    G_BotCaptainAdd(captain, unit);
    G_BotCaptainAwait(captain, unit);
}

/* The captain has a home: whoever came into play before that is its too. */
void G_BotEnlistAll(bot_t *bot) {
    FOR_EACH_ARRAY(botHoming_t const, it, bot->homing)
        if (it->unit->inuse && it->unit->spawn_time == it->spawn_time && it->unit->s.player == bot - level.bots)
            G_BotEnlist(it->unit);
}

/* A unit comes back to the others at home, from a wave or for AddDefenders. 1.29.2 has one way into either group (0xac9090):
 * the captain calls it. */
void G_BotArmyBack(edict_t *unit) {
    botCaptain_t *captain = &level.bots[unit->s.player].captains[BOT_CAPTAIN_DEFENSE];
    botHoming_t *it = G_BotHomingOf(unit);
    if (!it) it = G_BotTrackHome(unit);
    it->state = BOT_HOMING_OUT;
    it->foe = NULL;
    it->idle_order = 0;
    G_BotCaptainAdd(captain, unit);
    G_BotCaptainCall(captain, unit);
}

/* A wood pass at the main town while that has an attacker (0xabf1f0): every unit that gathers as a Ghoul does and that no
 * captain has comes to the one at home, out of its work too. Peasants and Wisps go on. Ours left an undead's Ghouls at the
 * trees while its town burned (ai-wood-threat.j). */
void G_BotCallGhouls(bot_t *bot) {
    if (!G_BotThreatFoe(bot)) return;
    FILTER_BOT_UNITS(unit, G_BotUnitAlive(unit) && unit->s.player == PLAYER_NUM(bot->player) && G_BotUnitFree(bot, unit) &&
        G_ActorHasSkill(unit, "Ahrl")) G_BotArmyBack(unit);
}

/* No pass gives a Ghoul work then, and one that comes to the first of them has ended (0xabf606). */
bool G_BotKeepsGhoul(bot_t const *bot, edict_t const *unit) { return unit->class_id == BOT_GHOUL && G_BotThreatFoe(bot); }

/* One at home has got an order of its captain's, or holds it for the end of its pause. The end of a walk is told
 * (G_BotArmyArrive), of an "attack" it is not. A unit that no script of its computer made has no entry here. */
void G_BotArmyOrdered(edict_t *unit, uint32_t order) {
    botHoming_t *it = G_BotHomingOf(unit);
    heldOrder_t const *held = G_GetHeldOrder(unit);
    if (!it) return;
    it->foe = NULL;
    it->state = BOT_HOMING_HOME;
    if (order == G_OrderId("attack") || (held ? held->order : G_GetIssuedOrderId(unit)) != order) return;
    if (held) it->own_point = held->point;
    else if (!G_GetIssuedOrderPoint(unit, &it->own_point)) return;
    it->state = held || !unit->movement || !unit->movement->group_move_id ? BOT_HOMING_GATHERED : BOT_HOMING_LED;
}

/* What has become of the captain's order to one at home, each frame. At the end of its walk 1.29.2's unit raises 851974, and
 * one that was sent alone raises it twice (ai-gather-held.j, scenes 2 to 7). In that instant it goes for the captain's
 * enemy, before the others are there (ai-home-army.j, scene 7), and without one and out in the field back to the captain
 * (ai-home-late.j, scene 4). */
void G_BotArmyArrive(botCaptain_t *captain, botHoming_t *it) {
    edict_t *unit = it->unit;
    vec2_t at;
    if ((it->state != BOT_HOMING_LED && it->state != BOT_HOMING_GATHERED) || G_GetHeldOrder(unit)) return;
    uint32_t const order = G_GetIssuedOrderId(unit), ends = it->state == BOT_HOMING_GATHERED ? 2 : 1;
    bool const his = (order == G_OrderId("AImove") || order == G_OrderId("move")) && G_GetIssuedOrderPoint(unit, &at) &&
        at.x == it->own_point.x && at.y == it->own_point.y;
    if (his && G_GetCurrentOrderId(unit)) return;
    it->state = BOT_HOMING_HOME;
    if (!his) return;
    FOR_LOOP(i, ends) {
        G_PublishIssuedImmediateOrder(unit, ORDER_ID_NAMELESS, unit->s.player, "");
        G_EndCurrentOrder(unit);
    }
    G_BotCaptainNext(captain, unit);
}

/* Everybody is near the captain again and nobody attacks the town, or one got lost (0xacc3b0). All of them go to the lasting
 * goal together, those too who stand there already: a fourth Footman made at the home had the other three ordered there
 * again (ai-home-late.j, scene 1). While somebody is missing they are called to the captain (G_BotCaptainMarch). */
void G_BotArmyGoOn(botCaptain_t *captain) {
    bool const all = !G_BotCaptainMissing(captain);
    if (!captain->home_valid) return;
    if (all) captain->called = false, captain->state = BOT_CAPTAIN_ACTIVE;
    G_BotCaptainMarch(captain, BOT_CAPTAIN_ALL);
    if (all) G_BotMoveWidgets(G_BotCaptainBot(captain));
}

/* The captain turns home (0xacb170). From the field it is there at once, and its group follows with "move". Near its home it
 * goes on with what it was at, and nobody gets an order: after the last of an army had died 700 west of 1.29.2's home, all
 * the later ones gathered where it had fought (ai-home-army.j, scenes 10 to 12). A captain alone does the same. The caller
 * has ended its fight. */
void G_BotArmyReturn(botCaptain_t *captain) {
    captain->foe = captain->target = NULL;
    if (captain->home_valid && G_BotCaptainAway(captain)) {
        captain->goal = captain->home;
        captain->at = captain->home_widget;
        captain->homeward = true;
        captain->state = BOT_CAPTAIN_IDLE;
        captain->called = false;
        G_BotCaptainMarch(captain, BOT_CAPTAIN_ALL);
    } else if (Vector2_distance(&captain->at, G_BotCaptainPlace(captain)) <= BOT_CAPTAIN_GOAL_RANGE) {
        captain->state = BOT_CAPTAIN_IDLE;
        captain->called = false;
    }
}
