/*
 * g_bot_captain_orders.c -- the orders a computer's captain gives its group (#1623, #1734, #2139, #3389, #3391).
 *
 * 1.29.2, measured on Plunder Isle (docs/games/warcraft-3/player-ai-captain-walk.md): each is one group order, as a
 * script's GroupPointOrder is. Every member is issued the same point and walks to its own slot round it, all of them at
 * the slowest one's speed. AImove is a plain walk: nobody on it takes an enemy or answers a hit, the captain does that
 * for all of them (g_bot_captain.c). Ours sent each member by itself on an attack-move that it called AImove, so a wave
 * arrived one by one and stopped at whatever each one of them met. While somebody is not near the captain
 * (g_bot_captain_stray.c) the orders name the captain itself. The defence captain gives the same ones (g_bot_home_army.c).
 */
#include "ai/bot_captain.h"
#include "ai/bot_threat.h"
#include "core/g_event_order.h"
#include "skills/s_ai_cast.h"
#include "skills/s_skills.h"
#include "units/held_orders.h"

#define BOT_CAPTAIN_BATCH 12 // units; one group order's: 15 Footmen came home to a grid of 12 and three round the same point
#define BOT_CAPTAIN_SAME 200.0f // world units; nobody gets an order again whose point is not even so far off (0x112d7f8)

/* The first living member, whose ground and size the captain walks with, so that both share one flow field. */
edict_t *G_BotCaptainLead(botCaptain_t const *captain) {
    FOR_EACH_ARRAY(edict_t *const, member, captain->units) if (G_BotUnitAlive(*member)) return *member;
    return NULL;
}

/* The enemy a member fights now. combatentity is no answer: it names whom a unit fought last, also long after that. */
edict_t *G_BotCaptainMemberFoe(edict_t *unit) {
    edict_t *foe = unit->goalentity;
    return G_BotUnitAlive(unit) && unit->currentmove && unit->currentmove->proc == CAbilityAttack && foe && foe->inuse &&
        (foe->svflags & SVF_MONSTER) && foe->spawn_time == unit->unit_state->attack_target_spawn_time &&
        G_BotUnitAlive(foe) && !G_IsDeferredFree(foe) && S_SpellIsEnemy(unit, foe) ? foe : NULL;
}

/* Whether a member is off the map, as IsUnitHidden answers: hidden by a script, inside a mine or aboard a transport. No
 * order of the captain's reaches it, and it is with nobody (ai-captain-released.j). One that is only invisible is there. */
bool G_BotCaptainOffMap(edict_t const *unit) {
    return (unit->s.renderfx & RF_HIDDEN) && !S_UnitUsesInvisibilityRenderFlag(unit);
}

/* A member that no order may move now: it would also break off its spell, or the way to one. */
static bool captain_member_held(edict_t *unit) {
    return S_SpellIsChanneling(unit) || G_BotCaptainOffMap(unit) || S_SpellOnItsWay(unit);
}

/* Whether its last order was one on the captain itself, a place without a type. 1.29.2 does not repeat it. */
bool G_BotCaptainMemberCalled(edict_t const *unit) {
    edict_t const *to = G_GetIssuedOrderTarget(unit);
    return to && !to->class_id;
}

/* Choose a reachable per-unit waypoint for AI orders without changing authored movement masks.
 * BZ_COMPAT_GUESS: partial destinations can finish an order short of the common goal. */
static vec2_t captain_member_point(edict_t const *unit, vec2_t const *goal) {
    vec2_t reachable;
    /* BZ_COMPAT_GUESS: no navigable candidate leaves the member where it stands instead of walking at the water. */
    return CM_ClosestReachablePointForRadiusFlags(&unit->s.origin2, goal, unit->collision, M_UnitStaticPathingFlags(unit),
                                                  &reachable) ? reachable : unit->s.origin2;
}

/* Whether a member is on this order already (0xacc4a0): on its way to about the same point, or on any "attack", as it takes
 * the captain's enemy up from there by itself. The order to run home also leaves alone whom a trigger's own "move" has sent
 * anywhere, while AImove calls that one back (0xad86a5, ai-captain-replaced.j). One that was called walks to the captain,
 * not to a point. */
static bool captain_member_sent(edict_t const *unit, botCaptainOrder_t const *order, bool runs) {
    vec2_t at;
    if (G_GetCurrentOrderId(unit) != order->id) return false;
    return order->id == G_OrderId("attack") || (!G_GetIssuedOrderTarget(unit) &&
        (runs || (G_GetIssuedOrderPoint(unit, &at) && Vector2_distance(&at, &order->to) < BOT_CAPTAIN_SAME)));
}

/* Whether an order of the whole group's is for this member. Only the walk home of all of them takes a caster out of its
 * spell. A summoned unit gets no order to run home (1.29.2, 0xaca3f8). */
static bool captain_orders_member(botCaptain_t const *captain, edict_t *unit, botCaptainOrder_t const *order) {
    bool const all = order->who == BOT_CAPTAIN_ALL, home = all && order->id == G_OrderId("move");
    bool const runs = captain->state == BOT_CAPTAIN_RETREATING;
    if (!G_BotUnitAlive(unit) || (home ? G_BotCaptainOffMap(unit) : captain_member_held(unit)) ||
        captain_member_sent(unit, order, runs) || (runs && unit_findstatus(unit, MAKEFOURCC('B','T','L','F')))) return false;
    return all || !G_BotCaptainMemberFoe(unit);
}

/* Whether a member keeps the order for the end of its pause or its stun. The others walk without it. */
static bool captain_member_waits(botCaptain_t const *captain, edict_t *unit, botCaptainOrder_t const *order) {
    if (!G_HoldCaptainOrder(unit, order->id, &order->to)) return false;
    if (G_BotCaptainDefends(captain)) G_BotArmyOrdered(unit, order->id);
    return true;
}

static void captain_order_group(botCaptain_t const *captain, edict_t *const *group, uint32_t count, botCaptainOrder_t const *order) {
    uint32_t const flags = G_BotCaptainBot(captain)->flags;
    bool const alone = (flags & BOT_AMPHIBIOUS) && !(flags & BOT_DISABLE_PATHING);
    if (!alone) S_MoveScriptGroupOrder(group, count, order->id, &order->to);
    FOR_LOOP(n, alone ? count : 0) {
        vec2_t const point = captain_member_point(group[n], &order->to);
        G_IssuePointOrderById(group[n], order->id, &point);
    }
    FOR_LOOP(n, G_BotCaptainDefends(captain) ? count : 0) G_BotArmyOrdered(group[n], order->id);
}

/* One order for the captain's group or a part of it, the last to join first. 1.29.2 orders a large group twelve at a time,
 * and each twelve stand in a grid of their own. On the run home from a fight everybody runs for himself, at his own speed
 * and to the same point (0xaca3f0). The events wait for G_RunEventsNow, which the caller calls where a listener may change
 * the group. */
void G_BotCaptainOrder(botCaptain_t *captain, botCaptainOrder_t const *order) {
    uint32_t const batch = captain->state == BOT_CAPTAIN_RETREATING ? 1 : BOT_CAPTAIN_BATCH;
    edict_t *group[BOT_CAPTAIN_BATCH];
    uint32_t left = 0;
    for (uint32_t i = ARRAY_COUNT(captain->units); i-- > 0;) {
        edict_t *unit = captain->units[i];
        if (captain_orders_member(captain, unit, order) && !captain_member_waits(captain, unit, order)) {
            group[left++] = unit;
            if (order->id != G_OrderId("attack")) unit_leavecombat(unit);
        }
        if (!left || (i && left < batch)) continue;
        captain_order_group(captain, group, left, order);
        left = 0;
    }
}

/* The same for one member alone: it is near the attack captain again, or it has come where the defence captain sent it. */
void G_BotCaptainOrderOne(botCaptain_t *captain, edict_t *unit, botCaptainOrder_t const *order) {
    if (captain_orders_member(captain, unit, order) && !captain_member_waits(captain, unit, order))
        captain_order_group(captain, &unit, 1, order);
}

/* An order on the captain itself, who stood at `at` when it was given. The unit walks to `to`, and what it still held of an
 * earlier order counts no more. */
static void captain_lead(edict_t *unit, uint32_t order, vec2_t const *at, vec2_t const *to) {
    G_FreeHeldOrder(unit);
    G_PublishIssuedTargetOrder(unit, order, Waypoint_addShared(at), unit->s.player, "");
    order_move(unit, Waypoint_addShared(to));
}

/* 1.29.2's order for one member that has nothing to do: 851974, then the one on the captain. */
static void captain_call(botCaptain_t const *captain, edict_t *unit, uint32_t order, vec2_t const *to) {
    G_PublishIssuedImmediateOrder(unit, ORDER_ID_NAMELESS, unit->s.player, "");
    captain_lead(unit, order, &captain->at, to);
}

/* One member alone back to the captain. */
void G_BotCaptainRecall(botCaptain_t const *captain, edict_t *unit, uint32_t order) {
    if (captain_member_held(unit)) return;
    unit_leavecombat(unit);
    captain_lead(unit, order, &captain->at, &captain->at);
}

/* What a member does next once its order has ended and its 851974 is out (0xad8830). One that is not near the captain goes to
 * it. The others go for the captain's enemy where he stands now, also one that cannot hit him, and without one they come
 * along while the captain is on its way (ai-captain-step.j). Ours left them standing after a step back from a blow, until
 * they saw an enemy by themselves (#1372). */
void G_BotCaptainNext(botCaptain_t *captain, edict_t *unit) {
    edict_t const *foe = G_BotCaptainFoe(captain);
    if (G_BotCaptainMisses(captain, unit)) G_BotCaptainRecall(captain, unit, G_OrderId("move"));
    else if (foe) G_BotCaptainOrderOne(captain, unit, &MAKE(botCaptainOrder_t, .id = G_OrderId("attack"), .to = foe->s.origin2));
    else if (Vector2_distance(&captain->at, &captain->goal) > BOT_CAPTAIN_GOAL_RANGE) G_BotCaptainRecall(captain, unit, G_BotCaptainLastOrder(captain));
}

/* The captain comes to its group: 1.29.2 puts it beside the member nearest to the middle, however far off that is. */
void G_BotCaptainJoin(botCaptain_t *captain) {
    vec2_t middle = { 0, 0 };
    float nearest = FLT_MAX;
    uint32_t count = 0;
    FOR_EACH_ARRAY(edict_t *const, member, captain->units)
        if (G_BotUnitAlive(*member)) middle = Vector2_add(&middle, &(*member)->s.origin2), count++;
    if (count) middle = Vector2_scale(&middle, 1.0f / (float)count);
    FOR_EACH_ARRAY(edict_t *const, member, captain->units) {
        float const dist = G_BotUnitAlive(*member) ? Vector2_distance(&(*member)->s.origin2, &middle) : FLT_MAX;
        if (dist < nearest) nearest = dist, captain->at = (*member)->s.origin2;
    }
}

/* Whether nobody in the group walks. */
static bool captain_flies(botCaptain_t const *captain) {
    FOR_EACH_ARRAY(edict_t *const, member, captain->units)
        if (G_BotUnitAlive(*member) && !((*member)->aiflags & AI_FLYING)) return false;
    return true;
}

/* The captain's last order, which its group gets again (`+0x178` in 1.29.2). It turns to "move" with the way home and back to
 * "AImove" with the next enemy, so a group that has fought at its home gathers there with "AImove" (ai-captain-combat.j). */
uint32_t G_BotCaptainLastOrder(botCaptain_t const *captain) {
    return G_OrderId(captain->homeward ? "move" : "AImove");
}

/* The whole group goes on with that order to the captain's goal (0xaca2b0). While one of them is not near the captain,
 * everybody is called to it instead, but for those who were already. In a melee script it goes to meet them then, unless it
 * fights, its town is in danger or all of them fly or may be shipped (0xad1910). On the run home from a fight nobody
 * waits. A captain alone goes on at its own pace, not at that of the last one it had (0xad24b0). */
void G_BotCaptainMarch(botCaptain_t *captain, botCaptainWho_t who) {
    bot_t const *bot = G_BotCaptainBot(captain);
    uint32_t const order = G_BotCaptainLastOrder(captain);
    vec2_t const at = captain->at;
    if (!G_BotCaptainLead(captain)) captain->pace = BOT_CAPTAIN_PACE;
    if (captain->state == BOT_CAPTAIN_RETREATING || !G_BotCaptainMissing(captain)) {
        G_BotCaptainOrder(captain, &MAKE(botCaptainOrder_t, .id = order, .to = *G_BotCaptainPlace(captain), .who = who));
        return;
    }
    if (bot->threat.melee && !captain->foe && !(bot->flags & BOT_AMPHIBIOUS) && !captain_flies(captain) &&
        !G_BotThreatFoe(bot)) G_BotCaptainJoin(captain);
    for (uint32_t i = ARRAY_COUNT(captain->units); i-- > 0;) {
        edict_t *unit = captain->units[i];
        if (!G_BotUnitAlive(unit) || captain_member_held(unit) || G_BotCaptainMemberCalled(unit)) continue;
        unit_leavecombat(unit);
        captain_lead(unit, order, &at, &captain->at);
    }
}

/* A unit new to the group. 1.29.2 calls it with "move", which walks no unit into a fight, and gives the whole group its
 * order once everybody is there (#1623). One that fights stays in its fight until then. One the script has hidden only
 * stops, whatever it was on (ai-assault-released.j), and so does artillery. */
void G_BotCaptainCall(botCaptain_t *captain, edict_t *unit) {
    bool const stops = !G_BotCaptainAwait(captain, unit) || G_UnitHasFlag(unit, UNIT_FLAG_SCRIPT_HIDDEN);
    if (!captain->home_valid || G_BotCaptainMemberFoe(unit) || (!stops && captain_member_held(unit))) return;
    if (!stops) {
        captain_call(captain, unit, G_OrderId("move"), &captain->at);
        return;
    }
    G_PublishIssuedImmediateOrder(unit, ORDER_ID_NAMELESS, unit->s.player, "");
    G_EndCurrentOrder(unit);
    order_stop(unit);
}

/* The captain still walks, and a member has nothing to do: it was held up or has done what a trigger ordered. 1.29.2 calls
 * it at once with the captain's last order, and it goes along with him to where he stops (ai-captain-replaced.j). Ours
 * walks it there. One that is there already waits for him. One that was called and has come to where he stood waits as
 * well, on that order: 1.29.2's stood while he went 645 further, also after the death of the one they waited for
 * (ai-captain-regroup.j, scenes 1 and 9). Ours walk on after him once they are not near him. A captain at rest away from
 * the home it was given since calls them once as well, though they stand beside him (ai-captain-new-home.j, scene 2). The
 * defence captain does the same out in the field, in a fight too: one that cannot hit his enemy waits beside him. */
void G_BotCaptainGather(botCaptain_t const *captain) {
    bool const guards = G_BotCaptainDefends(captain), waits = captain->state == BOT_CAPTAIN_IDLE || captain->foe ||
        (captain->state != BOT_CAPTAIN_RETREATING && G_BotCaptainMissing(captain));
    vec2_t const *place = G_BotCaptainPlace(captain);
    if (captain->state != BOT_CAPTAIN_ACTIVE && !captain->home_valid) return;
    FOR_EACH_ARRAY(edict_t *const, member, captain->units) {
        edict_t *unit = *member;
        if (!G_BotUnitAlive(unit) || G_GetCurrentOrderId(unit) || captain_member_held(unit) || !S_UnitTakesWalk(unit) ||
            G_BotCaptainMemberFoe(unit)) continue;
        if (G_BotCaptainMemberCalled(unit)) {
            bool const left = guards ? Vector2_distance(&unit->s.origin2, &captain->at) > BOT_CAPTAIN_THERE :
                G_BotCaptainMisses(captain, unit);
            if (left && !move_is_active_order_walk(unit)) order_move(unit, Waypoint_addShared(&captain->at));
        } else if (waits || Vector2_distance(&unit->s.origin2, place) > BOT_CAPTAIN_THERE) {
            captain_call(captain, unit, G_BotCaptainLastOrder(captain), waits ? &captain->at : place);
        }
    }
}
