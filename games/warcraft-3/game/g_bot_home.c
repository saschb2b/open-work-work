/*
 * g_bot_home.c -- a computer player's unit as it comes into play: its guard orders and its AI's walk to its town
 * (#1008). The measurements are in docs/games/warcraft-3/player-ai-unit-homing.md.
 */
#include "g_local.h"
#include "skills/s_skills.h"

#define BOT_CONTROL_COMPUTER 1 // JASS mapcontrol; common.j's MAP_CONTROL_COMPUTER, as gameClient_t.jass.controller holds it

/* The captain whose home a computer's new unit walks to while its AI runs: the defence captain's. Melee scripts
 * never set a home, and G_BotStart gives both captains the town's, so which one 1.29.2 reads is unmeasured. */
static botCaptain_t const *G_BotHomeCaptain(edict_t const *unit) {
    bot_t const *bot = unit->s.player < MAX_PLAYERS ? &level.bots[unit->s.player] : NULL;
    return bot && bot->vm && bot->captains[BOT_CAPTAIN_DEFENSE].home_valid ? &bot->captains[BOT_CAPTAIN_DEFENSE] : NULL;
}

/* A computer player's unit or building coming into play, made by CreateUnit, trained or finished, issues "stop" and
 * 851974 with or without an AI script, as 1.29.2's did. With its AI running a unit then walks home, issuing "move" on
 * a target that is no unit, except a building, a unit that harvests (1.29.2 sent its Peasant and Militia harvesting
 * instead) and artillery (its Mortar Team, Catapult, Meat Wagon and Glaive Thrower went nowhere; its Siege Engine and
 * Flying Machine walked, so the weapon type decides, not the siege attack). */
void G_BotSendHome(edict_t *unit) {
    gameClient_t const *client = unit && unit->s.player < MAX_PLAYERS ? G_GetPlayerClientByNumber(unit->s.player) : NULL;
    botCaptain_t const *captain;
    edict_t *home;
    uint32_t weapon;
    if (!client || client->jass.controller != BOT_CONTROL_COMPUTER || !unit->unit_state) return;
    G_PublishGuardOrders(unit);
    weapon = unit->unit_state->attack1.weapon;
    if (!(captain = G_BotHomeCaptain(unit)) || G_UnitIsStructure(unit) || S_HarvestGathers(unit, RETURN_RESOURCE_GOLD) ||
        weapon == WPN_ARTILLERY || weapon == WPN_ALINE) return;
    /* A script's "move" on a widget that is no unit is refused (unit_issuetargetorder_now), so the AI's own order
     * publishes its event and walks as the captains' other moves do. */
    home = Waypoint_addShared(&captain->home);
    G_PublishIssuedTargetOrder(unit, G_OrderId("move"), home, unit->s.player, "move");
    order_move(unit, home);
}

/* Whether the unit is on the walk G_BotSendHome sent it on, or another move to its captain's home. */
bool G_BotWalksHome(edict_t const *unit) {
    botCaptain_t const *captain = unit ? G_BotHomeCaptain(unit) : NULL;
    return captain && unit->currentmove && unit->currentmove->proc == CAbilityMove && unit->goalentity &&
           Vector2_distance(&unit->goalentity->s.origin2, &captain->home) <= 1.0f;
}
