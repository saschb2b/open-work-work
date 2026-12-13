/*
 * g_bot_home.c -- a computer player's unit as it comes into play: its guard orders, its AI's walk to its town (#1008)
 * and the AI gathering it there with AImove. The measurements are in docs/games/warcraft-3/player-ai-unit-homing.md.
 */
#include "g_local.h"
#include "skills/s_skills.h"

#define BOT_CONTROL_COMPUTER 1 // JASS mapcontrol; common.j's MAP_CONTROL_COMPUTER, as gameClient_t.jass.controller holds it
#define BOT_GATHER_RANGE 856.0f // world units from the home; 1.29.2 gathered a Footman 855 away, not one 858 away
#define BOT_ORDER_HOME 851974 // order id; nameless, issued twice by a gathered unit as it arrives home
#define BOT_LOOK_PHASE 102 // ms into a game second; when 1.29.2's AI looked at its units (its Militia's harvest orders)
#define BOT_LOOK_FRAME 100 // ms into a game second; the frame that holds BOT_LOOK_PHASE in FRAMETIME steps

/* The captain whose home a computer's new unit walks to while its AI runs: the defence captain's. Melee scripts
 * never set a home, and G_BotStart gives both captains the town's, so which one 1.29.2 reads is unmeasured. */
static botCaptain_t const *G_BotHomeCaptain(edict_t const *unit) {
    bot_t const *bot = unit->s.player < MAX_PLAYERS ? &level.bots[unit->s.player] : NULL;
    return bot && bot->vm && bot->captains[BOT_CAPTAIN_DEFENSE].home_valid ? &bot->captains[BOT_CAPTAIN_DEFENSE] : NULL;
}

/* The walk: a script's "move" on a widget that is no unit is refused (unit_issuetargetorder_now), so the AI's own order
 * publishes its event and walks as the captains' other moves do. */
static void G_BotWalkHome(edict_t *unit, botCaptain_t const *captain) {
    edict_t *home = Waypoint_addShared(&captain->home);
    G_PublishIssuedTargetOrder(unit, G_OrderId("move"), home, unit->s.player, "move");
    order_move(unit, home);
}

/* Whether the unit's order is that walk, or a move a script aimed at the home itself. */
static bool G_BotOnWalkHome(edict_t const *unit, botCaptain_t const *captain) {
    edict_t const *target = G_GetIssuedOrderTarget(unit);
    return G_GetIssuedOrderId(unit) == G_OrderId("move") && target &&
           Vector2_distance(&target->s.origin2, &captain->home) <= 1.0f;
}

/* A computer player's unit or building coming into play, made by CreateUnit, trained or finished, issues "stop" and
 * 851974 with or without an AI script, as 1.29.2's did. With its AI running a unit then walks home, issuing "move" on
 * a target that is no unit, except a building, a unit that harvests (1.29.2 sent its Peasant and Militia harvesting
 * instead) and artillery (its Mortar Team, Catapult, Meat Wagon and Glaive Thrower went nowhere; its Siege Engine and
 * Flying Machine walked, so the weapon type decides, not the siege attack). Every unit but a worker joins the AI's
 * gathering, the Militia and the Mortar Team that did not walk too. */
void G_BotSendHome(edict_t *unit) {
    gameClient_t const *client = unit && unit->s.player < MAX_PLAYERS ? G_GetPlayerClientByNumber(unit->s.player) : NULL;
    bot_t *bot;
    botCaptain_t const *captain;
    uint32_t weapon;
    if (!client || client->jass.controller != BOT_CONTROL_COMPUTER || !unit->unit_state) return;
    G_PublishGuardOrders(unit);
    if (!(captain = G_BotHomeCaptain(unit)) || G_UnitIsStructure(unit)) return;
    bot = &level.bots[unit->s.player];
    if (!G_UnitIsWorker(unit)) {
        botHoming_t *list = gi.MemAlloc((ARRAY_COUNT(bot->homing) + 1) * sizeof(*list));
        if (bot->homing) memcpy(list, bot->homing, ARRAY_COUNT(bot->homing) * sizeof(*list)), gi.MemFree(bot->homing);
        bot->homing = list;
        /* the AI's second look after the unit came into play: at 1.102 s for one made at 0.0 s, 2.102 s at 0.5 s */
        uint32_t const look = ((level.time + 1000 - BOT_LOOK_PHASE) / 1000 + 1) * 1000 + BOT_LOOK_FRAME;
        bot->homing[ARRAY_COUNT(bot->homing)++] = MAKE(botHoming_t, .unit = unit, .spawn_time = unit->spawn_time,
                                                       .look = look);
    }
    weapon = unit->unit_state->attack1.weapon;
    if (S_HarvestGathers(unit, RETURN_RESOURCE_GOLD) || weapon == WPN_ARTILLERY || weapon == WPN_ALINE) return;
    G_BotWalkHome(unit, captain);
}

/* RemoveGuardPosition: 1.29.2 stopped a computer's new unit on its walk home, near or far, and the AI never gathered
 * it (guard probe s1, s3, s4); a paused one no longer held the gathering back (s10). */
void G_BotRemoveHome(edict_t *unit) {
    botCaptain_t const *captain = unit ? G_BotHomeCaptain(unit) : NULL;
    bot_t *bot;
    uint32_t kept = 0;
    if (!captain) return;
    if (unit->currentmove && unit->currentmove->proc == CAbilityMove && unit->goalentity &&
        Vector2_distance(&unit->goalentity->s.origin2, &captain->home) <= 1.0f)
        unit_issueimmediateorder(unit, "stop");
    bot = &level.bots[unit->s.player];
    FOR_EACH_ARRAY(botHoming_t, it, bot->homing)
        if (it->unit != unit) bot->homing[kept++] = *it;
    ARRAY_COUNT(bot->homing) = kept;
}

/* The AI's walk back and gathering, run every frame.
 * Walk back (#1006): at its look the AI marks a unit, not a Hero, still on its walk home; when its next order that is
 * no "stop" ends, the unit issues 851974 and walks home again, once (p8 back s15 to s20, walkback). Heroes are left
 * out: a Paladin walked back after a move at 0.5 s, before the look, and not after a script's Holy Light. A gathered
 * unit is done with walking back.
 * Gathering: a gathered unit that has arrived issues 851974 twice; one ordered elsewhere since is done. On the first
 * frame of each game second (1.29.2's tick came at whole seconds + 0.008) every unit not yet gathered and within
 * BOT_GATHER_RANGE of the home gets AImove to it, whatever its order: it overrode a script's move. While one of those
 * units is paused, nobody is gathered (take s22, back s14, guard s9). */
void G_BotGatherHome(bot_t *bot) {
    botCaptain_t const *captain = &bot->captains[BOT_CAPTAIN_DEFENSE];
    uint32_t const aimove = G_OrderId("AImove");
    uint32_t kept = 0;
    bool held = false;
    FOR_EACH_ARRAY(botHoming_t, it, bot->homing) {
        edict_t *unit = it->unit;
        if (!unit->inuse || unit->spawn_time != it->spawn_time || M_IsDead(unit)) continue;
        if (it->look && level.time >= it->look)
            it->back = !G_UnitIsHero(unit) && G_GetCurrentOrderId(unit) && G_BotOnWalkHome(unit, captain), it->look = 0;
        if (it->back && !G_GetCurrentOrderId(unit) && G_GetIssuedOrderId(unit) != G_OrderId("stop") &&
            G_GetIssuedOrderId(unit) != BOT_ORDER_HOME && !G_BotOnWalkHome(unit, captain)) {
            G_PublishIssuedImmediateOrder(unit, BOT_ORDER_HOME, unit->s.player, "");
            G_EndCurrentOrder(unit);
            G_BotWalkHome(unit, captain);
            it->back = false;
        }
        if (it->state == BOT_HOMING_GATHERED && G_GetIssuedOrderId(unit) != aimove) it->state = BOT_HOMING_HOME;
        if (it->state == BOT_HOMING_GATHERED && !G_GetCurrentOrderId(unit)) {
            FOR_LOOP(i, 2) G_PublishIssuedImmediateOrder(unit, BOT_ORDER_HOME, unit->s.player, ""), G_EndCurrentOrder(unit);
            it->state = BOT_HOMING_HOME;
        }
        held |= it->state == BOT_HOMING_OUT && G_UnitHasFlag(unit, UNIT_FLAG_PAUSED);
        bot->homing[kept++] = *it;
    }
    ARRAY_COUNT(bot->homing) = kept;
    if (level.time % 1000 >= FRAMETIME || !captain->home_valid) return;
    FOR_EACH_ARRAY(botHoming_t, it, bot->homing) {
        if (held || it->state != BOT_HOMING_OUT ||
            Vector2_distance(&it->unit->s.origin2, &captain->home) >= BOT_GATHER_RANGE) continue;
        G_PublishIssuedPointOrder(it->unit, aimove, &captain->home, it->unit->s.player, "AImove");
        order_move(it->unit, Waypoint_addShared(&captain->home));
        it->state = BOT_HOMING_GATHERED;
        it->back = false;
    }
}
