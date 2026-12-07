#include "s_skills.h"

#include <float.h>

/* The spells a computer player's units and Neutral Hostile's creeps use on their own.
 *
 * 1.29.2's AI scripts teach hero skills (the skill arrays of Scripts\human.ai and the other races) and build the
 * casters, but neither they nor common.ai contain one cast or item-use call, and creeps have no script at all. In
 * retail an enemy Mountain King still throws Storm Bolt and a Granite Golem hurls its boulder: the engine decides.
 * This file is that decision. Autocast (s_skills.c) stays what the unit's one autocast slot does; everything here
 * is for the spells without one.
 *
 * A spell is classified by its data and its registry row, never by rawcode, so a map's own abilities are cast
 * like the stock ones. Each class is one row of ai_cast_classes. docs/games/warcraft-3/ai-spell-casting.md has
 * the rules and what is left out. */

/* One class of spell the policy knows how to use, owned by this file and tried in table order by S_TryUnitAICast
 * for every spell the caster could pay for now. `cast` decides whether the spell is of the class, picks a target
 * and casts through the ordinary cast path; true when a cast was made. */
typedef struct {
    bool (*cast)(edict_t *caster, abilityitem_t const *item, uint32_t level);
} aiCastClass_t;

/* The enemy unit `unit` is attacking now, or NULL: an attack-move's waypoint and a stale goal are no target. */
static edict_t *ai_cast_attack_target(edict_t const *unit) {
    edict_t *goal = unit->goalentity;
    if (!unit->currentmove || unit->currentmove->proc != CAbilityAttack || !S_SpellIsAliveTarget(goal)) return NULL;
    return unit->unit_state->attack_target_spawn_time == goal->spawn_time ? goal : NULL;
}

/* Would the cast only repeat what the target already suffers? True when the target carries one of the buffs the
 * spell's row names in BuffID (a stun on a stunned unit, Hex on a hexed one). G_UnitStatusBuffCode gives each
 * status its retail buff, so the engine's own stun status counts as the rows' BPSE. */
static bool ai_cast_wasted(uint32_t code, uint32_t level, edict_t *target) {
    cstring_t const buffs = S_SpellBuffId(code, level);
    cstring_t buff;
    for (uint32_t i = 0; (buff = S_SpellBuffToken(buffs, i)); i++) {
        uint32_t id;
        memcpy(&id, buff, sizeof(id));
        FOR_LOOP(k, target->unit_state ? MAX_UNIT_STATUSES : 0)
            if (G_UnitStatusBuffCode(target->unit_state->statuses + k) == id) return true;
    }
    return false;
}

/* Everything the order itself checks for this target (relation, cast range, the row's target list with magic
 * immunity and visibility, the ability's own validation) plus the waste rule. */
static bool ai_cast_enemy_valid(edict_t *caster, abilityitem_t const *item, uint32_t level, edict_t *target) {
    spellTarget_t st = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = target);
    abilityCall_t call = MAKE(abilityCall_t, .item = item, .target = &st);
    return target != caster && S_SpellIsAliveTarget(target) && S_SpellIsEnemy(caster, target) &&
        S_SpellTargetInRange(caster, target, S_SpellRange(item->code, level)) &&
        S_SpellAllowsTarget(item->code, caster, target) && S_AbilityMessage(caster, A_VALIDATE, &call) &&
        !ai_cast_wasted(item->code, level, target);
}

/* Spells that target one enemy unit: the registry row takes a unit target and the row's target list names
 * `enemy` and no friendly relation (Storm Bolt, Hex, Ensnare, Mana Burn, Devour).
 *
 * BZ_COMPAT_GUESS: which unit retail picks, and when, is not known; no data or script states it. The rule here is
 * the simplest that fits what is seen in play: the unit the caster is attacking, or, when the spell cannot be
 * used on that one, the nearest enemy it can be used on inside the spell's cast range. The caster does not walk
 * to a target. */
static bool ai_cast_enemy_unit(edict_t *caster, abilityitem_t const *item, uint32_t level) {
    cstring_t const targs = G_AbilityLevel(item->code, level)->targs;
    edict_t *best = ai_cast_attack_target(caster);
    float best_dist = FLT_MAX;

    if (S_SpellTargetTypeForCode(item->ability, item->code) != SPELL_TARGET_UNIT || !targs ||
        !S_SpellTargetHasToken(targs, "enemy", NULL) || S_SpellTargetHasToken(targs, "friend", NULL) ||
        S_SpellTargetHasToken(targs, "self", NULL) || S_SpellTargetHasToken(targs, "player", NULL) ||
        S_SpellTargetHasToken(targs, "ally", NULL)) return false;
    if (!ai_cast_enemy_valid(caster, item, level, best)) {
        best = NULL;
        FILTER_EDICTS(target, ai_cast_enemy_valid(caster, item, level, target)) {
            float const dist = Vector2_distance(&target->s.origin2, &caster->s.origin2);
            if (dist < best_dist) best = target, best_dist = dist;
        }
    }
    return best && S_CastUnitTargetSpell(caster, item->code, best);
}

/* Add a class as a row: area spells and heals, buffs and summons are not written yet. */
static aiCastClass_t const ai_cast_classes[] = {
    { ai_cast_enemy_unit },
};

/* Can `unit` use `code` by itself now? A spell on the shared cast processor that it owns at a level, has the
 * research for and can pay, and that is neither the autocast scheduler's (AB_AUTOCAST: its switch is the
 * player's or the unit's default) nor a toggle, nor a channel. A channel puts its caster to stand
 * (spell_begin_channel), which ends the fight this turn belongs to; channelled spells need their own rules. */
static bool ai_cast_usable(edict_t *unit, abilityitem_t const *item, uint32_t level) {
    return level && item->ability && (item->ability->flags & AB_SPELL) && item->ability->proc &&
        !(item->ability->flags & (AB_AUTOCAST | AB_TOGGLE | AB_CHANNEL | AB_PASSIVE)) &&
        G_UnitAbilityResearchAvailable(unit, item->code) && S_SpellCanActivate(unit, item->code, level, false);
}

static bool ai_cast_code(edict_t *unit, uint32_t code) {
    abilityitem_t const item = S_AbilityItem(code);
    uint32_t const level = G_UnitAbilityLevel(unit, code);
    if (!ai_cast_usable(unit, &item, level)) return false;
    FOR_LOOP(i, sizeof(ai_cast_classes) / sizeof(*ai_cast_classes))
        if (ai_cast_classes[i].cast(unit, &item, level)) return true;
    return false;
}

/* The unit's spells in the order it carries them: the unit type's list, abilities added at run time, then a
 * hero's learned skills. */
static bool ai_cast_any(edict_t *unit) {
    uint32_t codes[MAX_ABILITIES * 2 + MAX_HERO_ABILITIES], count = 0;
    uint32_t const capacity = sizeof(codes) / sizeof(*codes), *added = unit->unit_state->overrides.added;

    if (unit->data.UnitAbilities && unit->data.UnitAbilities->abilList) {
        PARSE_LIST(unit->data.UnitAbilities->abilList, token, parse_segment)
            if (strlen(token) == 4 && count < capacity) memcpy(codes + count++, token, 4);
    }
    FOR_LOOP(i, MAX_ABILITIES)
        if (added[i] && count < capacity) codes[count++] = added[i];
    FOR_LOOP(i, MAX_HERO_ABILITIES)
        if (unit->unit_state->ranks[i].level && count < capacity) codes[count++] = unit->unit_state->ranks[i].code;
    FOR_LOOP(i, count)
        if (ai_cast_code(unit, codes[i])) return true;
    return false;
}

/* The cast turn of a fighting unit that no player micro-manages: a unit of a computer player whose AI script
 * runs, or of Neutral Hostile. Called from G_TryUnitCombatAutocast, so at the autocast cadence, between two
 * swings or shots of an attack. A human player's units are never touched, and neither are a computer slot's
 * without a running script (a campaign's scripted army, a custom map's triggered units). An illusion casts
 * nothing: it is a copy that only attacks. True when a cast was made; the caller ends its tick. */
bool S_TryUnitAICast(edict_t *unit) {
    umove_t *move;
    edict_t *goal;
    animation_t const *anim;

    if (!unit || !unit->unit_state || unit->s.player >= MAX_PLAYERS || (unit->aiflags & AI_ILLUSION) ||
        (unit->s.player != PLAYER_NEUTRAL_AGGRESSIVE && !level.bots[unit->s.player].vm) ||
        !ai_cast_attack_target(unit)) return false;
    move = unit->currentmove, goal = unit->goalentity;
    if (!ai_cast_any(unit)) return false;
    if (!unit->inuse || M_IsDead(unit) || !unit->currentmove || unit->currentmove == move) return true;
    /* Most spells resolve where the caster stands and leave its move alone. A few (Thunder Bolt's family) put the
     * caster into a cast pose: a move that only idles and has no end, which would end the attack and with it a
     * creep's guard combat. Put the attack back, with its target and cooldown as they were, so the next swing
     * follows. A move that does something (Devour walking up to its victim) is the spell's own and is left alone.
     * HACK: the cast's animation is kept over the attack's cooldown move and repeats until the next swing,
     * because those cast poses have no end of their own; a cast point and backswing in the cast pipeline would
     * end them, for a player's cast as well. */
    if (unit->currentmove->think != ai_idle || unit->currentmove->endfunc) return true;
    anim = unit->animation;
    unit_setmove(unit, move);
    unit->goalentity = goal;
    if (anim) unit->animation = anim, unit->s.frame = anim->interval[0];
    return true;
}
