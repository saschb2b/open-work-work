/*
 * g_bot_captain.c -- the fight of a computer's attack captain: whom it takes, what its group is told then and what ends
 * it (#2139, #1734, #1633, #1621, #1622).
 *
 * 1.29.2, measured on Plunder Isle (docs/games/warcraft-3/player-ai-captain-fight.md): the captain fights, not each of
 * its units. Every half second it looks for an enemy in reach, and one that hits a member counts however far off it is.
 * The group gets "attack" at his place, in formation, and the units pick their targets there. It goes on until a kill
 * leaves nobody, until the enemy is gone or until the group has struck nobody for a while. Then everybody goes home or
 * on to the goal. Ours let every unit attack-move by itself and asked whether one of them had ever fought somebody who
 * still lived, so a script that waits for the end of a fight (common.ai's SleepInCombat) could wait for good.
 *
 * It turns home from a fight it is losing (SetGroupsFlee): g_bot_captain_odds.c.
 */
#include "ai/bot_captain.h"
#include "ai/bot_release.h"
#include "ai/bot_units.h"
#include "core/g_event_order.h"
#include "skills/s_skills.h"
#include "units/point_order.h"

#define BOT_CAPTAIN_OWN 310.0f // world units; how near an enemy a member takes instead of the captain's or after a kill: 301, not 339
#define BOT_CAPTAIN_PATIENCE 5500 // ms of game time; without a blow of its group's it lets an enemy go at a look after 5.5 to 6 s

/* The enemy the captain fights while that lives, or NULL. */
edict_t *G_BotCaptainFoe(botCaptain_t const *captain) {
    edict_t *foe = captain->foe;
    return foe && foe->spawn_time == captain->foe_born && G_BotUnitAlive(foe) && !G_IsDeferredFree(foe) ? foe : NULL;
}

static void captain_set_foe(botCaptain_t *captain, edict_t *foe) {
    captain->foe = foe;
    captain->foe_born = foe->spawn_time;
    captain->foe_at = foe->s.origin2;
}

/* The nearest of the enemies its members fight and can still hurt. BZ_COMPAT_GUESS: a member that is not near the captain
 * fights for itself. 1.29.2 called one back from 1055 to 1135 away, and one 905 away had brought it into its fight. */
static edict_t *captain_fought(botCaptain_t const *captain) {
    edict_t *best = NULL;
    float const reach = G_BotCaptainReach(captain);
    float nearest = FLT_MAX;
    FOR_EACH_ARRAY(edict_t *const, member, captain->units) {
        edict_t *foe = G_BotCaptainMemberFoe(*member);
        float const dist = foe && !S_UnitInvulnerable(foe) ? Vector2_distance(&foe->s.origin2, &captain->at) : FLT_MAX;
        if (dist < nearest && (captain->apart ||
            Vector2_distance(&(*member)->s.origin2, &captain->at) - (*member)->collision <= reach)) best = foe, nearest = dist;
    }
    return best;
}

/* Whether the captain fights this unit: an enemy that somebody in its group can see and hit, a building or a paused one
 * too. An invulnerable one it left at once, a Farm at its goal (1.29.2), and a Gryphon Rider that hit its Footmen. */
static bool captain_can_fight(botCaptain_t const *captain, edict_t *foe) {
    edict_t *lead = G_BotCaptainLead(captain);
    if (!lead || !foe || !foe->inuse || !(foe->svflags & SVF_MONSTER) || !G_BotUnitAlive(foe) || G_IsDeferredFree(foe) ||
        !S_SpellIsEnemy(lead, foe) || S_UnitInvulnerable(foe) || S_UnitIsHiddenFromPlayer(foe, lead->s.player)) return false;
    FOR_EACH_ARRAY(edict_t *const, member, captain->units)
        if (G_BotUnitAlive(*member) && S_AttackCanTarget(*member, foe)) return true;
    return false;
}

/* The nearest enemy the captain takes from where it is, a building too. It looks half as far as its group may spread: 1.29.2's
 * three Footmen took one 438 to 470 away, none from 478, and ours did so with any number of them. It left a creep asleep,
 * beside its way and at its goal too, but for the unit AttackMoveKill named (ai-captain-creeps.j). */
static edict_t *captain_prey(botCaptain_t const *captain) {
    edict_t *best = captain_fought(captain), *target = G_BotCaptainTarget(captain);
    float const reach = G_BotCaptainReach(captain) / 2.0f;
    float nearest = best ? Vector2_distance(&best->s.origin2, &captain->at) : FLT_MAX;
    FILTER_BOT_UNITS(ent, ent->inuse) {
        float const dist = Vector2_distance(&ent->s.origin2, &captain->at);
        if (dist - ent->collision > reach || dist >= nearest || (G_UnitIsSleeping(ent) && ent != target) ||
            !captain_can_fight(captain, ent)) continue;
        best = ent, nearest = dist;
    }
    return best;
}

/* A member that attack-moves for its captain takes up an enemy in that tick: `foe`, from however far (908) and asleep or
 * not, if its player sees him, but one of its own that is close by before him. Without one to go for, or one it does not
 * see, it takes whom it has within `reach`. Whether it took one. */
static bool captain_join(edict_t *unit, edict_t *foe, float reach) {
    if (!G_BotUnitAlive(unit) || !S_AttackMoveWalking(unit) || !unit_has_attack(unit)) return false;
    bool const seen = foe && S_AttackCanTarget(unit, foe) && G_FowPlayerCanHoverEntity(unit->s.player, foe);
    edict_t *own = G_FindNearestEnemy(unit, seen ? BOT_CAPTAIN_OWN : reach);
    if (seen && own != foe) order_attack(unit, foe);
    if (own) order_attack(unit, own);
    return seen || own;
}

/* The captain takes `foe`: everybody who does not fight already goes at him. A hit takes it out of its run home. */
static void captain_take(bot_t *bot, edict_t *foe) {
    botCaptain_t *captain = &bot->captains[BOT_CAPTAIN_ATTACK];
    captain_set_foe(captain, foe);
    captain->turned = level.time;
    captain->apart = captain->homeward = captain->weak = false;
    if (captain->state == BOT_CAPTAIN_RETREATING) captain->state = BOT_CAPTAIN_RETURNING;
    G_BotCaptainOrder(bot, &MAKE(botCaptainOrder_t, .id = G_OrderId("attack"), .to = captain->foe_at, .who = BOT_CAPTAIN_FREE));
    FOR_EACH_ARRAY(edict_t *, member, captain->units) captain_join(*member, foe, G_AcquisitionRange(*member));
    captain->blow = captain_fought(captain) ? level.time : 0;
}

/* The fight is over. After its last kill a captain that is on its way, out or home, runs home, whether its script called it
 * or not (#1622). It goes on when its foe is gone some other way, when AttackMoveKill's target still lives or when there
 * is another enemy, in its reach or in a member's hands, which it takes at its next look. At rest it goes back to where it
 * stood, also when its script has moved its home meanwhile (ai-captain-new-home.j, scene 4). One with too weak a group
 * runs home whatever is left. A group that the fight has torn apart meets at the captain first. */
static void captain_end_fight(bot_t *bot, bool killed) {
    botCaptain_t *captain = &bot->captains[BOT_CAPTAIN_ATTACK];
    bool const out = captain->state == BOT_CAPTAIN_ACTIVE, rests = captain->state <= BOT_CAPTAIN_GATHERING;
    bool const done = killed && !rests && !G_BotCaptainTarget(captain);
    captain->foe = NULL;
    captain->apart = false;
    if (G_BotCaptainGivesUp(bot) || (done && !captain_prey(captain))) {
        G_BotCaptainReturn(bot, BOT_CAPTAIN_RETREATING);
        return;
    }
    if (!out) captain->state = BOT_CAPTAIN_GATHERING;
    if (out || captain->home_valid) G_BotCaptainMarch(bot, BOT_CAPTAIN_ALL);
}

/* #1737, #1734. Those who fought the lost enemy report it in that tick, also during their backswing: 851974, then "attack"
 * at his place, and the next enemy within `reach`. A listener can replace an order or change the group. Whether one of
 * them has somebody again. */
static bool captain_report_loss(botCaptain_t *captain, edict_t *foe, float reach) {
    vec2_t const at = foe->s.origin2;
    uint32_t const count = ARRAY_COUNT(captain->units);
    bool more = false;
    for (uint32_t i = count; i-- > 0 && count == ARRAY_COUNT(captain->units) && captain->foe;) {
        edict_t *unit = captain->units[i];
        uint32_t const serial = unit->serial;
        if (!G_BotUnitAlive(unit) || G_IsDeferredFree(unit) || !unit->currentmove ||
            unit->currentmove->proc != CAbilityAttack || unit->goalentity != foe || unit->orders->attack_ordered ||
            unit->unit_state->attack_target_spawn_time != foe->spawn_time) continue;
        G_PublishIssuedImmediateOrder(unit, ORDER_ID_NAMELESS, unit->s.player, "");
        G_RunEventsNow();
        if (count != ARRAY_COUNT(captain->units) || captain->units[i] != unit || unit->serial != serial ||
            G_GetCurrentOrderId(unit) != ORDER_ID_NAMELESS) continue;
        unit_issue_point_order(unit, "attack", &MAKE(pointOrderParams_t, .point = &at, .issuer_player = unit->s.player));
        more |= captain_join(unit, NULL, reach);
        G_RunEventsNow();
    }
    return more;
}

/* One of a captain's own is dead or off the map and leaves him in that instant. A Hero that was revived came back into our
 * group and was called over the whole map; 1.29.2's belonged to nobody (ai-captain-regroup.j, scene 10). Away from home the
 * others may be too few now and run there, whether they fought or not (ai-captain-losses.j). Ours only asked that after a
 * kill of theirs: the last two of a wave went on into the enemy's base, and when they had died their captain did. */
static void captain_lose_member(edict_t *unit) {
    botCaptain_t const *captain = G_BotCaptainOf(unit);
    G_BotLeaveCaptains(unit);
    if (captain) G_BotCaptainReconsider(&level.bots[unit->s.player]);
}

/* A unit is lost: killed (unit_die, its life already 0), taken off the map by a script or no longer to be hurt. The
 * captain that fought it goes on with the next one its group has taken up in that tick, unless the group is too weak for
 * that (ours went for him with two left of four, #3390), or is through, also while a member still fights somebody else
 * (ai-captain-kills.j, scene 3). The loss of any other enemy changes nothing: 1.29.2's captain walked on past a Farm that
 * died 500 ahead of it (ai-captain-pass.j). Runs on every death, so a captain at peace costs one look. */
void G_BotCaptainLost(edict_t *foe, bool killed) {
    if (!foe || !(foe->svflags & SVF_MONSTER)) return;
    if (!G_BotUnitAlive(foe) || G_IsDeferredFree(foe)) captain_lose_member(foe), G_BotHallLost(foe);
    FOR_LOOP(i, MAX_PLAYERS) {
        bot_t *bot = &level.bots[i];
        botCaptain_t *captain = &bot->captains[BOT_CAPTAIN_ATTACK];
        if (captain->foe != foe || captain->foe_born != foe->spawn_time) continue;
        captain->blow = level.time;
        edict_t *next = captain_report_loss(captain, foe, BOT_CAPTAIN_OWN) && captain->foe ? captain_fought(captain) : NULL;
        if (next && !G_BotCaptainGivesUp(bot)) captain_set_foe(captain, next);
        else if (captain->foe) captain_end_fight(bot, killed);
        G_RunEventsNow();
    }
}

/* The attack captain whose group `unit` is in, or NULL. */
botCaptain_t *G_BotCaptainOf(edict_t const *unit) {
    bot_t *bot = unit ? G_BotState(unit->s.player) : NULL;
    if (!bot) return NULL;
    FOR_EACH_ARRAY(edict_t *const, member, bot->captains[BOT_CAPTAIN_ATTACK].units)
        if (*member == unit) return &bot->captains[BOT_CAPTAIN_ATTACK];
    return NULL;
}

/* An attack of `attacker`'s hit `unit`, which lives (G_BotFleeHit, after the damage). The captain whose group struck stays
 * in its fight. The one whose group was struck takes the attacker, on its way home too, but not on its run home while it
 * is still away from there. In a fight away from home it turns round when its group is too weak for it. A group without a
 * fighter goes home at any hit there, as if its script had called it: ours stood and died (0xacdd93). */
void G_BotCaptainHit(edict_t *unit, edict_t *attacker) {
    botCaptain_t *striker = G_BotCaptainOf(attacker), *captain = G_BotCaptainOf(unit);
    if (striker && striker->foe && S_SpellIsEnemy(attacker, unit)) striker->blow = level.time;
    if (!captain || level.time - captain->turned < BOT_CAPTAIN_TURN) return;
    bot_t *bot = &level.bots[unit->s.player];
    bool const away = G_BotCaptainAway(captain), flees = away && (bot->flags & BOT_GROUPS_FLEE);
    if (away && captain->state == BOT_CAPTAIN_RETREATING) return;
    if (flees && captain->foe && captain->weak) G_BotCaptainReturn(bot, BOT_CAPTAIN_RETREATING);
    else if (flees && !G_BotCaptainFighters(bot)) G_BotCaptainReturn(bot, BOT_CAPTAIN_RETURNING);
    else if (!captain->foe && captain_can_fight(captain, attacker)) captain_take(bot, attacker);
}

/* The captain is where its script sent it in the middle of a fight. After CaptainGoHome the group, which went along, is
 * told to attack the same enemy again. */
void G_BotCaptainRejoin(bot_t *bot) {
    botCaptain_t *captain = &bot->captains[BOT_CAPTAIN_ATTACK];
    edict_t *foe = G_BotCaptainFoe(captain);
    captain->apart = false;
    if (captain->state == BOT_CAPTAIN_RETURNING && foe) captain_take(bot, foe);
}

/* Those who have nobody at a look go for an enemy too: for the captain's when another one fights already, 706 away in
 * 1.29.2, else for one of their own. Its three walked at one that had hit them from 1500 off, saw him 707 and 570 away and
 * took him up together when the first had come within 500 of him (ai-captain-stray.j, scene 9). The wait for a blow starts
 * again with that meeting, but not with another one, so that an enemy out of everybody's reach cannot hold the fight. */
static void captain_join_all(botCaptain_t *captain) {
    edict_t *fought = captain_fought(captain);
    FOR_LOOP(pass, 2) {
        FOR_EACH_ARRAY(edict_t *, member, captain->units)
            captain_join(*member, fought ? G_BotCaptainFoe(captain) : NULL, G_AcquisitionRange(*member));
        if (fought || !(fought = captain_fought(captain))) break;
        if (!captain->apart) captain_set_foe(captain, fought);
    }
    if (fought && !captain->blow) captain->blow = level.time;
}

/* The captain's look round each half second. It takes the nearest enemy, but for its run home, and goes with the one its
 * group is on. One that is gone or has taken no blow for a while it lets go. */
void G_BotCaptainLook(bot_t *bot) {
    botCaptain_t *captain = &bot->captains[BOT_CAPTAIN_ATTACK];
    edict_t *fought = captain->foe ? captain_fought(captain) : NULL, *prey;
    if (!captain->foe) {
        if (captain->state != BOT_CAPTAIN_RETREATING && (prey = captain_prey(captain))) captain_take(bot, prey);
        return;
    }
    if (fought && !captain->apart) captain_set_foe(captain, fought);
    if (G_BotCaptainLead(captain) && (fought || G_BotCaptainFoe(captain))) {
        captain_join_all(captain);
        if (level.time - (captain->blow ? captain->blow : captain->turned) < BOT_CAPTAIN_PATIENCE) return;
        if (G_BotCaptainFoe(captain)) captain_report_loss(captain, captain->foe, 0);
    }
    if (captain->foe) captain_end_fight(bot, false);
}
