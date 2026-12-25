/*
 * g_bot_captain.c -- the fight of a computer's captain: whom it takes, what its group is told then and what ends it (#2139,
 * #1734, #1633, #1621, #1622, #3391).
 *
 * 1.29.2, measured on Plunder Isle (docs/games/warcraft-3/player-ai-captain-fight.md): the captain fights, not each of
 * its units. Every half second it looks for an enemy in reach, and one that hits a member counts however far off it is.
 * The group gets "attack" at his place, in formation, and the units pick their targets there. It goes on until a kill
 * leaves nobody, until the enemy is gone or until the group has struck nobody for a while. Then everybody goes home or
 * on to the goal. Ours let every unit attack-move by itself and asked whether one of them had ever fought somebody who
 * still lived, so a script that waits for the end of a fight (common.ai's SleepInCombat) could wait for good.
 *
 * The attack captain turns home from a fight it is losing (SetGroupsFlee): g_bot_captain_odds.c. The defence captain fights
 * in the same way, but how long it keeps to an enemy is the town's to say: g_bot_threat.c, g_bot_home_army.c.
 */
#include "ai/bot_captain.h"
#include "ai/bot_notice.h"
#include "ai/bot_release.h"
#include "ai/bot_threat.h"
#include "ai/bot_units.h"
#include "core/g_event_order.h"
#include "skills/s_skills.h"
#include "units/point_order.h"

#define BOT_CAPTAIN_OWN 310.0f // world units; how near an enemy a member takes instead of the captain's or after a kill: 301, not 339
#define BOT_CAPTAIN_PATIENCE 5500 // ms of game time; without a blow of its group's it lets an enemy go at a look after 5.5 to 6 s
#define BOT_CAPTAIN_HUNTERS 3 // units; fewer do not look where the town's attacker went

/* The enemy the captain fights while that lives, or NULL. */
edict_t *G_BotCaptainFoe(botCaptain_t const *captain) {
    edict_t *foe = captain->foe;
    return foe && foe->spawn_time == captain->foe_born && G_BotUnitAlive(foe) && !G_IsDeferredFree(foe) ? foe : NULL;
}

void G_BotCaptainSetFoe(botCaptain_t *captain, edict_t *foe) {
    if (captain->foe != foe || captain->foe_born != foe->spawn_time)
        captain->early = false, captain->immune = S_UnitInvulnerable(foe);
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

/* Whether somebody in the group could strike this unit. */
bool G_BotCaptainCanHit(botCaptain_t const *captain, edict_t *foe) {
    FOR_EACH_ARRAY(edict_t *const, member, captain->units)
        if (G_BotUnitAlive(*member) && S_AttackCanTarget(*member, foe)) return true;
    return false;
}

/* Whether the captain fights this unit: an enemy that somebody in its group can see and hit, a building or a paused one
 * too. An invulnerable one it left at once, a Farm at its goal (1.29.2), and a Gryphon Rider that hit its Footmen. */
static bool captain_can_fight(botCaptain_t const *captain, edict_t *foe) {
    edict_t *lead = G_BotCaptainLead(captain);
    return lead && foe && foe->inuse && (foe->svflags & SVF_MONSTER) && G_BotUnitAlive(foe) && !G_IsDeferredFree(foe) &&
        S_SpellIsEnemy(lead, foe) && !S_UnitInvulnerable(foe) && !S_UnitIsHiddenFromPlayer(foe, lead->s.player) &&
        G_BotCaptainCanHit(captain, foe);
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

/* Everybody in the group who does not fight already goes at the captain's enemy, where he stands now. They all think of him
 * as one who has struck them (0xacba90): what they carry and what they can cast may be for him. */
void G_BotCaptainStrike(botCaptain_t *captain) {
    edict_t *foe = G_BotCaptainFoe(captain);
    if (foe) captain->foe_at = foe->s.origin2;
    G_BotCaptainOrder(captain, &MAKE(botCaptainOrder_t, .id = G_OrderId("attack"), .to = captain->foe_at, .who = BOT_CAPTAIN_FREE));
    FOR_EACH_ARRAY(edict_t *, member, captain->units) captain_join(*member, foe, G_AcquisitionRange(*member));
    for (uint32_t i = 0; foe && i < ARRAY_COUNT(captain->units); i++) G_BotTold(captain->units[i], foe, captain->units[i]);
}

/* The captain takes `foe`, and all of them with it. A hit takes it out of its run home. */
static void captain_take(botCaptain_t *captain, edict_t *foe) {
    G_BotCaptainSetFoe(captain, foe);
    captain->turned = level.time;
    captain->apart = captain->homeward = captain->weak = false;
    if (captain->state == BOT_CAPTAIN_RETREATING) captain->state = BOT_CAPTAIN_RETURNING;
    G_BotCaptainStrike(captain);
    captain->blow = captain_fought(captain) ? level.time : 0;
    G_BotArmyTook(captain);
}

/* The fight is over. After its last kill a captain that is on its way, out or home, runs home, whether its script called it
 * or not (#1622). It goes on when its foe is gone some other way, when AttackMoveKill's target still lives or when there
 * is another enemy, in its reach or in a member's hands, which it takes at its next look. At rest it goes back to where it
 * stood, also when its script has moved its home meanwhile (ai-captain-new-home.j, scene 4). One with too weak a group
 * runs home whatever is left. A group that the fight has torn apart meets at the captain first.
 * The defence captain's gathers again where it was, or goes on to the town's attacker (ai-home-army.j, scenes 13 and 15).
 * When he is the one it has lost, a melee script's goes on to his last place and stays there until it finds nobody. One that
 * a script has removed is forgotten by whom he met first: a captain that had fought him before he struck the town still
 * goes there, one that its town had called goes back at once (ai-captain-step.j, scenes 1 and 5; ai-home-late.j, scene 6).
 * Fewer than three turn home either way (0xacd360, 0xacb210). */
static void captain_end_fight(botCaptain_t *captain, bool killed) {
    bot_t *bot = G_BotCaptainBot(captain);
    edict_t const *foe = captain->foe;
    bool const guards = G_BotCaptainDefends(captain), hunted = bot->threat.melee && bot->threat.unit == foe;
    bool const out = captain->state == BOT_CAPTAIN_ACTIVE, rests = captain->state <= BOT_CAPTAIN_GATHERING;
    bool const removed = !foe->inuse || foe->spawn_time != captain->foe_born || G_IsDeferredFree(foe);
    if (hunted && (captain->early || !removed)) captain->goal = captain->foe_at;
    if (hunted) G_BotThreatOver(bot, foe);
    edict_t const *target = G_BotCaptainTarget(captain);
    bool const done = killed && !rests && !guards && !target;
    if (captain->called && target) captain->goal = target->s.origin2;
    captain->foe = NULL;
    captain->apart = captain->called = false;
    if (G_BotCaptainGivesUp(captain) || (done && !captain_prey(captain))) {
        G_BotCaptainReturn(captain, BOT_CAPTAIN_RETREATING);
        return;
    }
    captain->state = guards || hunted || out ? BOT_CAPTAIN_ACTIVE : BOT_CAPTAIN_GATHERING;
    if (out || captain->home_valid) G_BotCaptainMarch(captain, BOT_CAPTAIN_ALL);
    if (hunted && G_BotCaptainSize(captain) < BOT_CAPTAIN_HUNTERS) G_BotCaptainReturn(captain, BOT_CAPTAIN_RETURNING);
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

/* It lets its enemy go: those who fought him say so, and the fight is over. */
void G_BotCaptainLetGo(botCaptain_t *captain) {
    if (G_BotCaptainFoe(captain)) captain_report_loss(captain, captain->foe, 0);
    if (captain->foe) captain_end_fight(captain, false);
}

/* One of a captain's own is dead or off the map and leaves him in that instant. A Hero that was revived came back into our
 * group and was called over the whole map; 1.29.2's belonged to nobody (ai-captain-regroup.j, scene 10). Away from home the
 * others may be too few now and run there, whether they fought or not (ai-captain-losses.j). Ours only asked that after a
 * kill of theirs: the last two of a wave went on into the enemy's base, and when they had died their captain did. */
static void captain_lose_member(edict_t *unit) {
    botCaptain_t *captain = G_BotCaptainOf(unit);
    G_BotLeaveCaptains(unit);
    if (captain) G_BotCaptainReconsider(captain);
}

/* A unit is lost: killed (unit_die, its life already 0), taken off the map by a script or no longer to be hurt. The
 * captain that fought it goes on with the next one its group has taken up in that tick, unless the group is too weak for
 * that (ours went for him with two left of four, #3390), or is through, also while a member still fights somebody else
 * (ai-captain-kills.j, scene 3). The loss of any other enemy changes nothing: 1.29.2's captain walked on past a Farm that
 * died 500 ahead of it (ai-captain-pass.j). Runs on every death, so a captain at peace costs one look. */
void G_BotCaptainLost(edict_t *foe, bool killed) {
    if (!foe || !(foe->svflags & SVF_MONSTER)) return;
    if (!G_BotUnitAlive(foe) || G_IsDeferredFree(foe)) captain_lose_member(foe), G_BotHallLost(foe);
    FOR_LOOP(i, MAX_PLAYERS * BOT_CAPTAIN_COUNT) {
        botCaptain_t *captain = level.bots[i / BOT_CAPTAIN_COUNT].captains + i % BOT_CAPTAIN_COUNT;
        if (captain->foe != foe || captain->foe_born != foe->spawn_time) continue;
        captain->blow = level.time;
        captain->foe_at = foe->s.origin2;
        edict_t *next = captain_report_loss(captain, foe, BOT_CAPTAIN_OWN) && captain->foe ? captain_fought(captain) : NULL;
        if (next && !G_BotCaptainGivesUp(captain)) {
            G_BotThreatOver(G_BotCaptainBot(captain), foe);
            G_BotCaptainSetFoe(captain, next);
            G_BotArmyTook(captain);
        } else if (captain->foe) {
            captain_end_fight(captain, killed);
        }
        G_RunEventsNow();
    }
}

/* The captain whose group `unit` is in, or NULL. */
botCaptain_t *G_BotCaptainOf(edict_t const *unit) {
    bot_t *bot = unit ? G_BotState(unit->s.player) : NULL;
    FOR_LOOP(i, bot ? BOT_CAPTAIN_COUNT : 0) if (G_BotCaptainLeads(bot, i, unit)) return bot->captains + i;
    return NULL;
}

/* An attack of `attacker`'s hit `unit`, which lives and may have begun to step back. The captain whose group struck stays in
 * its fight. The one whose group was struck takes the attacker, on its way home too, but not on its run home while it
 * is still away from there. In a fight away from home it turns round when its group is too weak for it. A group without a
 * fighter goes home at any hit there, as if its script had called it: ours stood and died (0xacdd93). The defence captain
 * takes him however weak its group is. */
void G_BotCaptainHit(edict_t *unit, edict_t *attacker) {
    botCaptain_t *striker = G_BotCaptainOf(attacker), *captain = G_BotCaptainOf(unit);
    if (striker && striker->foe && S_SpellIsEnemy(attacker, unit)) striker->blow = level.time;
    if (!captain || level.time - captain->turned < BOT_CAPTAIN_TURN) return;
    bool const away = !G_BotCaptainDefends(captain) && G_BotCaptainAway(captain);
    bool const flees = away && (G_BotCaptainBot(captain)->flags & BOT_GROUPS_FLEE);
    if (away && captain->state == BOT_CAPTAIN_RETREATING) return;
    if (flees && captain->foe && captain->weak) G_BotCaptainReturn(captain, BOT_CAPTAIN_RETREATING);
    else if (flees && !G_BotCaptainFighters(captain)) G_BotCaptainReturn(captain, BOT_CAPTAIN_RETURNING);
    else if (!captain->foe && captain_can_fight(captain, attacker)) captain_take(captain, attacker);
}

/* The captain is where its script sent it in the middle of a fight. After CaptainGoHome the group, which went along, is
 * told to attack the same enemy again. */
void G_BotCaptainRejoin(botCaptain_t *captain) {
    edict_t *foe = G_BotCaptainFoe(captain);
    captain->apart = false;
    if (captain->state == BOT_CAPTAIN_RETURNING && foe) captain_take(captain, foe);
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
        if (!captain->apart) G_BotCaptainSetFoe(captain, fought);
    }
    if (fought && !captain->blow) captain->blow = level.time;
}

/* The captain's look round each half second. It takes the nearest enemy, but for its run home, and goes with the one its
 * group is on. One that is gone or has taken no blow for a while it lets go. When the defence captain does is
 * G_BotThreatTick's to say. */
void G_BotCaptainLook(botCaptain_t *captain) {
    bool const guards = G_BotCaptainDefends(captain);
    edict_t *fought = captain->foe ? captain_fought(captain) : NULL, *prey;
    if (!captain->foe) {
        if (captain->state != BOT_CAPTAIN_RETREATING && (prey = captain_prey(captain))) captain_take(captain, prey);
        return;
    }
    if (fought && !captain->apart) G_BotCaptainSetFoe(captain, fought);
    if ((guards || G_BotCaptainLead(captain)) && (fought || G_BotCaptainFoe(captain))) {
        captain_join_all(captain);
        if (guards || level.time - (captain->blow ? captain->blow : captain->turned) < BOT_CAPTAIN_PATIENCE) return;
    }
    G_BotCaptainLetGo(captain);
}
