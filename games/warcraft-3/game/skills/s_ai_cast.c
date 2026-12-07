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

#define AI_CAST_AREA_UNITS 2 // units; BZ_COMPAT_GUESS, retail's count is unknown; enemies an area spell must reach
#define AI_CAST_LINE_INSET 1.0f // world units; keeps a line spell's cast point inside Rng against float rounding
#define AI_CAST_HEAL_MISSING 0.25f // fraction of max life; BZ_COMPAT_GUESS, retail's is unknown; a friend must have lost this much before a heal is spent on it
#define AI_CAST_SAVE_LIFE 0.25f // fraction of max life; BZ_COMPAT_GUESS, retail's is unknown; at or under it a caster raises its self-preservation spell

/* Where the hostile area of a behaviour class lies. Owned by the area class of this file: it decides the point
 * of the cast and which units a cast would reach. */
typedef enum {
    AI_AREA_CASTER, /* around the caster, radius Area: a no-target spell (War Stomp, Thunder Clap) */
    AI_AREA_POINT,  /* around the cast point, radius Area (Flame Strike, Silence) */
    AI_AREA_LINE,   /* from the caster through the cast point, half-width Area (Shockwave, Carrion Swarm) */
} aiAreaShape_t;

/* One behaviour class whose effect is an area that harms enemies, read by ai_cast_enemy_area. AbilityData cannot
 * say this: War Stomp's target list is `ground`, Blizzard's is empty like Far Sight's, and Flame Strike names
 * `friend` and `self` because it burns them too. The registered procedure can, and every alias of a class, a
 * map's own included, is cast with it. Channelled classes (Blizzard, Starfall) are not listed: see the doc. */
typedef struct {
    abilityProc_t proc;
    aiAreaShape_t shape;
} aiAreaClass_t;

/* The area one cast would reach: `from` is the caster for a line and the centre otherwise; `dir` and `len`
 * describe a line only. */
typedef struct {
    aiAreaShape_t shape;
    vec2_t from, dir;
    float len, radius;
} aiArea_t;

/* One behaviour class of supporting spell, read by ai_cast_support: the registered procedure, the target shape its
 * rule casts with and the rule, which picks a target (a friend in need, the caster, nothing) and casts. */
typedef struct {
    abilityProc_t proc;
    spellTargetType_t type;
    bool (*cast)(edict_t *caster, abilityitem_t const *item, uint32_t level);
} aiSupportClass_t;

static aiAreaClass_t const ai_area_classes[] = {
    { CAbilityStomp, AI_AREA_CASTER },
    { CAbilityWarStompCampaign, AI_AREA_CASTER },
    { CAbilityThunderClap, AI_AREA_CASTER },
    { CAbilityFanOfKnives, AI_AREA_CASTER },
    { CAbilityHowlOfTerror, AI_AREA_CASTER },
    { CAbilityTaunt, AI_AREA_CASTER },
    { CAbilityLocustSwarm, AI_AREA_CASTER },
    { CAbilityFlameStrike, AI_AREA_POINT },
    { CAbilityFlameStrikeNeutral, AI_AREA_POINT },
    { CAbilitySilence, AI_AREA_POINT },
    { CAbilityClusterRockets, AI_AREA_POINT },
    { CAbilityCloudOfFog, AI_AREA_POINT },
    { CAbilityInferno, AI_AREA_POINT },
    { CAbilityDreadLordInferno, AI_AREA_POINT },
    { CAbilityShockwave, AI_AREA_LINE },
    { CAbilityShockwaveCairne, AI_AREA_LINE },
    { CAbilityShockwaveCampaign, AI_AREA_LINE },
    { CAbilityCarrionSwarm, AI_AREA_LINE },
    { CAbilityBreathOfFire, AI_AREA_LINE },
    { CAbilityBreathOfFireCampaign, AI_AREA_LINE },
    { CAbilityImpale, AI_AREA_LINE },
};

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

/* Everything the order itself checks for this target (an enemy when `enemy`, else a friend or the caster itself;
 * cast range, the row's target list with magic immunity and visibility, the ability's own validation) plus the
 * waste rule. */
static bool ai_cast_target_valid(edict_t *caster, abilityitem_t const *item, uint32_t level, edict_t *target,
                                 bool enemy) {
    spellTarget_t st = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = target);
    abilityCall_t call = MAKE(abilityCall_t, .item = item, .target = &st);
    return S_SpellIsAliveTarget(target) &&
        (enemy ? S_SpellIsEnemy(caster, target) : S_SpellIsFriend(caster, target)) &&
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
    if (!ai_cast_target_valid(caster, item, level, best, true)) {
        best = NULL;
        FILTER_EDICTS(target, ai_cast_target_valid(caster, item, level, target, true)) {
            float const dist = Vector2_distance(&target->s.origin2, &caster->s.origin2);
            if (dist < best_dist) best = target, best_dist = dist;
        }
    }
    return best && S_CastUnitTargetSpell(caster, item->code, best);
}

/* Does `unit` stand inside `area`? A line reaches from the caster `len` along `dir` and `radius` to each side. */
static bool ai_area_covers(aiArea_t const *area, edict_t const *unit) {
    vec2_t const off = Vector2_sub(&unit->s.origin2, &area->from);
    float const along = Vector2_dot(&off, &area->dir);
    if (area->shape != AI_AREA_LINE) return Vector2_len(&off) <= area->radius;
    return along >= 0.0f && along <= area->len && fabsf(off.x * area->dir.y - off.y * area->dir.x) <= area->radius;
}

/* A unit an area spell is cast for: a live enemy the row's target list lets the effect reach (land or air,
 * structure, magic immunity), that the caster's player can see and that does not carry the spell's buff yet. The
 * last rule is also what keeps an effect that is still running from being cast again on the same units. */
static bool ai_area_target(edict_t *caster, abilityitem_t const *item, uint32_t level, edict_t *target) {
    return target != caster && S_SpellIsAliveTarget(target) && S_SpellIsEnemy(caster, target) &&
        S_SpellAllowsAreaTarget(item->code, caster, target) && !S_UnitIsInvisibleToPlayer(target, caster->s.player) &&
        !ai_cast_wasted(item->code, level, target);
}

/* BZ_COMPAT_GUESS: how many units retail wants inside an area before it casts is not known; no data or script
 * states it. The rule here: AI_CAST_AREA_UNITS targets, or one hero, which is what a creep's War Stomp on a lone
 * hero shows in play. */
static bool ai_area_worth(edict_t *caster, abilityitem_t const *item, uint32_t level, aiArea_t const *area) {
    uint32_t count = 0;
    FILTER_EDICTS(target, ai_area_covers(area, target) && ai_area_target(caster, item, level, target))
        if (G_UnitIsHero(target) || ++count >= AI_CAST_AREA_UNITS) return true;
    return false;
}

/* Area spells that harm enemies: the registered procedure is a row of ai_area_classes and the registry row's
 * target type fits the row's shape (no target for an area around the caster, a point otherwise).
 *
 * A spell around the caster is cast where the caster stands. A point spell is cast for the unit the caster is
 * attacking, when the spell can reach that unit and it stands inside the cast range: a round area on the unit's
 * position, a line through it to the end of the cast range, as the wave travels on behind its target. Either is
 * cast only when the area is worth it (ai_area_worth). The caster does not walk to a better point. */
static bool ai_cast_enemy_area(edict_t *caster, abilityitem_t const *item, uint32_t level) {
    aiAreaClass_t const *row = NULL;
    edict_t *goal = ai_cast_attack_target(caster);
    float const range = S_SpellRange(item->code, level);
    aiArea_t area = { .from = caster->s.origin2, .radius = S_SpellNumber(item->code, ABILITY_NUMBER_AREA, level) };
    vec2_t point;

    FOR_LOOP(i, sizeof(ai_area_classes) / sizeof(*ai_area_classes))
        if (ai_area_classes[i].proc == item->ability->proc) row = ai_area_classes + i;
    if (!row || (row->shape == AI_AREA_CASTER ? SPELL_TARGET_NONE : SPELL_TARGET_POINT) !=
        S_SpellTargetTypeForCode(item->ability, item->code)) return false;
    area.shape = row->shape;
    if (row->shape == AI_AREA_CASTER)
        return ai_area_worth(caster, item, level, &area) && S_CastNoTargetSpell(caster, item->code);
    if (!ai_area_target(caster, item, level, goal)) return false;
    area.dir = Vector2_sub(&goal->s.origin2, &caster->s.origin2);
    area.len = Vector2_len(&area.dir);
    if ((range > 0.0f && area.len > range) || (row->shape == AI_AREA_LINE && area.len <= AI_CAST_LINE_INSET))
        return false;
    point = area.from = goal->s.origin2;
    if (row->shape == AI_AREA_LINE) {
        area.from = caster->s.origin2;
        area.dir = Vector2_scale(&area.dir, 1.0f / area.len);
        area.len = MAX(area.len, range);
        point = Vector2_mad(&area.from, area.len - AI_CAST_LINE_INSET, &area.dir);
    }
    return ai_area_worth(caster, item, level, &area) && S_CastPointTargetSpell(caster, item->code, &point);
}

static float ai_life(edict_t const *unit) { return unit->health.max_value > 0.0f ? unit->health.value / unit->health.max_value : 1.0f; }

/* Does a target list name a side? Holy Light's and Death Coil's (`notself`) name none: they are for both. */
static bool ai_targs_name_side(cstring_t targs) {
    static cstring_t const sides[] = { "friend", "self", "player", "ally", "enemy", "neutral" };
    FOR_LOOP(i, targs ? sizeof(sides) / sizeof(*sides) : 0)
        if (S_SpellTargetHasToken(targs, sides[i], NULL)) return true;
    return false;
}

/* Heals: the friend, the caster too where the row allows it, that has lost AI_CAST_HEAL_MISSING of its life and has
 * the least left. A row that names no side is for enemies too, and the ability's own validation says which (Holy
 * Light hurts the undead, Death Coil all others): with no friend to heal, the unit the caster is attacking takes it
 * when that validation lets it. BZ_COMPAT_GUESS: retail's threshold and choice are not known. */
static bool ai_cast_heal(edict_t *caster, abilityitem_t const *item, uint32_t level) {
    edict_t *best = NULL, *goal = ai_cast_attack_target(caster);
    FILTER_EDICTS(target, ai_life(target) <= 1.0f - AI_CAST_HEAL_MISSING &&
                  ai_cast_target_valid(caster, item, level, target, false))
        if (!best || ai_life(target) < ai_life(best)) best = target;
    if (!best && !ai_targs_name_side(G_AbilityLevel(item->code, level)->targs) &&
        ai_cast_target_valid(caster, item, level, goal, true)) best = goal;
    return best && S_CastUnitTargetSpell(caster, item->code, best);
}

/* Buffs on a friend (Anti-magic Shell): the nearest of the caster and the friends that are fighting, that does not
 * carry the buff yet. */
static bool ai_cast_buff(edict_t *caster, abilityitem_t const *item, uint32_t level) {
    edict_t *best = NULL;
    float best_dist = FLT_MAX;
    FILTER_EDICTS(target, (target == caster || ai_cast_attack_target(target)) &&
                  ai_cast_target_valid(caster, item, level, target, false)) {
        float const dist = Vector2_distance(&target->s.origin2, &caster->s.origin2);
        if (dist < best_dist) best = target, best_dist = dist;
    }
    return best && S_CastUnitTargetSpell(caster, item->code, best);
}

/* Buffs the caster casts around or on itself (Berserk, Roar, Avatar): while it does not carry the buff yet. A row
 * without a BuffID (Avatar's) is held back by the ability's own validation while it lasts. */
static bool ai_cast_self(edict_t *caster, abilityitem_t const *item, uint32_t level) {
    return !ai_cast_wasted(item->code, level, caster) && S_CastNoTargetSpell(caster, item->code);
}

/* Self-preservation (Divine Shield, Wind Walk): the same, only at or under AI_CAST_SAVE_LIFE of the caster's life. */
static bool ai_cast_save(edict_t *caster, abilityitem_t const *item, uint32_t level) {
    return ai_life(caster) <= AI_CAST_SAVE_LIFE && ai_cast_self(caster, item, level);
}

/* Is `unit` alive and made by the caster's `code`? A summon carries the ability that made it (summon_ability), a
 * Phoenix is the row's UnitID with the caster as owner, and an illusion carries the buff of the ability. */
static bool ai_summon_of(edict_t *caster, uint32_t code, uint32_t level, edict_t *unit) {
    if (unit->owner != caster || !S_SpellIsAliveTarget(unit)) return false;
    if (unit->summon_ability == code || unit->class_id == S_SpellUnitId(code, level)) return true;
    FOR_LOOP(i, (unit->aiflags & AI_ILLUSION) && unit->unit_state ? MAX_UNIT_STATUSES : 0)
        if (unit->unit_state->statuses[i].level && unit->unit_state->statuses[i].source_ability == code) return true;
    return false;
}

/* Summons: in a fight, when none of the caster's summons from this ability is out. Most of them replace the last
 * cast's summons, so a second cast would only buy them new timed life. */
static bool ai_cast_summon(edict_t *caster, abilityitem_t const *item, uint32_t level) {
    FILTER_EDICTS(unit, ai_summon_of(caster, item->code, level, unit)) return false;
    return S_CastNoTargetSpell(caster, item->code);
}

/* Dispels on an area (Dispel Magic, Disenchant, Devour Magic): on the nearest unit in cast range the area could
 * reach that carries what Abolish Magic's autocast would take off it (a positive buff on an enemy, a negative one on
 * a friend) or is an enemy summon it hurts. BZ_COMPAT_GUESS: the area also strips the buffs of the caster's own
 * units beside that unit; retail's weighing is not known. */
static bool ai_cast_dispel(edict_t *caster, abilityitem_t const *item, uint32_t level) {
    edict_t *best = NULL;
    float best_dist = FLT_MAX, range = S_SpellRange(item->code, level);
    FILTER_EDICTS(target, S_SpellIsAliveTarget(target) && S_SpellTargetInRange(caster, target, range) &&
                  S_SpellAllowsAreaTarget(item->code, caster, target) &&
                  !S_UnitIsInvisibleToPlayer(target, caster->s.player) && S_DispelSense(caster, item->code, target)) {
        float const dist = Vector2_distance(&target->s.origin2, &caster->s.origin2);
        if (dist < best_dist) best = target, best_dist = dist;
    }
    return best && S_CastPointTargetSpell(caster, item->code, &best->s.origin2);
}

/* The behaviour classes of supporting spells, read by ai_cast_support. AbilityData cannot name these either: Holy
 * Light's target list is `notself` like Death Coil's, Water Elemental's and Berserk's are `_` like Far Sight's,
 * Dispel Magic's names no side, and `friend` is Invisibility's as much as Rejuvenation's. `type` is the target shape
 * the rule casts with; an alias of another shape is not cast. Left out, with the reasons, in the doc. */
static aiSupportClass_t const ai_support_classes[] = {
    { CAbilityHolyBolt, SPELL_TARGET_UNIT, ai_cast_heal },
    { CAbilityDeathCoil, SPELL_TARGET_UNIT, ai_cast_heal },
    { CAbilityHealingWave, SPELL_TARGET_UNIT, ai_cast_heal },
    { CAbilityRejuvination, SPELL_TARGET_UNIT, ai_cast_heal },
    { CAbilityAntiMagicShell, SPELL_TARGET_UNIT, ai_cast_buff },
    { CAbilityFrenzy, SPELL_TARGET_NONE, ai_cast_self },
    { CAbilityRoar, SPELL_TARGET_NONE, ai_cast_self },
    { CAbilityBattleRoar, SPELL_TARGET_NONE, ai_cast_self },
    { CAbilityAvatar, SPELL_TARGET_NONE, ai_cast_self },
    { CAbilityDivineShield, SPELL_TARGET_NONE, ai_cast_save },
    { CAbilityWindWalk, SPELL_TARGET_NONE, ai_cast_save },
    { CAbilityWaterElemental, SPELL_TARGET_NONE, ai_cast_summon },
    { CAbilitySpiritWolf, SPELL_TARGET_NONE, ai_cast_summon },
    { CAbilitySpiritBeast, SPELL_TARGET_NONE, ai_cast_summon },
    { CAbilitySummonGrizzly, SPELL_TARGET_NONE, ai_cast_summon },
    { CAbilitySummonQuillbeast, SPELL_TARGET_NONE, ai_cast_summon },
    { CAbilitySummonWarEagle, SPELL_TARGET_NONE, ai_cast_summon },
    { CAbilitySummonPhoenix, SPELL_TARGET_NONE, ai_cast_summon },
    { CAbilitySpiritOfVengeance, SPELL_TARGET_NONE, ai_cast_summon },
    { CAbilityMirrorImage, SPELL_TARGET_NONE, ai_cast_summon },
    { CAbilityDispelMagic, SPELL_TARGET_POINT, ai_cast_dispel },
};

/* Spells that support the caster's side: heals, buffs, summons, dispels and self-preservation. The registered
 * procedure is a row of ai_support_classes and the registry row's target type is the row's. */
static bool ai_cast_support(edict_t *caster, abilityitem_t const *item, uint32_t level) {
    FOR_LOOP(i, sizeof(ai_support_classes) / sizeof(*ai_support_classes))
        if (ai_support_classes[i].proc == item->ability->proc)
            return ai_support_classes[i].type == S_SpellTargetTypeForCode(item->ability, item->code) &&
                ai_support_classes[i].cast(caster, item, level);
    return false;
}

/* Add a class as a row. */
static aiCastClass_t const ai_cast_classes[] = {
    { ai_cast_enemy_unit },
    { ai_cast_enemy_area },
    { ai_cast_support },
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
    /* Most spells resolve where the caster stands and leave its move alone. A few put the caster into a cast pose, a
     * move that only idles: Thunder Bolt's family with no end, Holy Light's with an end that only stands the caster.
     * Either would end the attack and with it a creep's guard combat. Put the attack back, with its target and
     * cooldown as they were, so the next swing follows; Holy Light's end is not needed, the attack is where it
     * would have led. A move that does something (Devour walking up to its victim) is the spell's own and stays.
     * HACK: the cast's animation is kept over the attack's cooldown move and repeats until the next swing,
     * because those cast poses have no end of their own; a cast point and backswing in the cast pipeline would
     * end them, for a player's cast as well. */
    if (unit->currentmove->think != ai_idle) return true;
    anim = unit->animation;
    unit_setmove(unit, move);
    unit->goalentity = goal;
    if (anim) unit->animation = anim, unit->s.frame = anim->interval[0];
    return true;
}
