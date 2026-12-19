#include "s_skills.h"
#include <float.h>

/* Hippogryph couple: Acoa/Acoh merge two living same-owner units into UnitID;
 * Adec splits the rider into DataA+DataB. Not Defend, not cargo, not Raven Form. */

static bool couple_validate(edict_t *caster, spellTarget_t st, abilityitem_t const *spell) {
	edict_t *target = st.entity;
	uint32_t level, partner, rider;

	if (!caster || !spell || !target || target == caster ||
	    !G_UnitAbilityResearchAvailable(caster, spell->code)) return false;
	if (!S_SpellIsAliveTarget(target) || !S_SpellIsFriend(caster, target)) return false;
	level = S_SpellLevel(caster, spell->code);
	partner = S_SpellDataId(spell->code, level, 1);
	rider = S_SpellUnitId(spell->code, level);
	if (!partner || !rider || target->class_id != partner) return false;
	return true;
}

/* Couple abilities are command-card actions: execute directly on the nearest
 * valid partner rather than entering target mode. */
bool S_CastNearestCouplePartner(edict_t *caster, uint32_t code) {
	ability_t const *ability = S_SpellAbilityForCode(code);
	edict_t *best = NULL;
	float best_distance = FLT_MAX;
	uint32_t level, partner;
	float range;

	/* Keyed on the base class, so a map's own copy of Acoa/Acoh (its `code`) works; this accepted only the two
	 * stock rawcodes. */
	if (!caster || !ability ||
	    (ability->proc != CAbilityCoupleHippogryph && ability->proc != CAbilityCoupleArcher)) return false;
	if (!G_UnitAbilityLevel(caster, code) || !G_UnitAbilityResearchAvailable(caster, code)) return false;
	level = S_SpellLevel(caster, code);
	partner = S_SpellDataId(code, level, 1);
	range = S_SpellRange(code, level);
	if (!partner || !range) return false;
	FILTER_EDICTS(target, S_SpellIsAliveTarget(target) &&
	              target != caster && target->class_id == partner &&
	              S_SpellIsFriend(caster, target)) {
		float const distance = Vector2_distance(&caster->s.origin2, &target->s.origin2);
		if (distance > range || !S_SpellAllowsTarget(code, caster, target)) continue;
		if (distance >= best_distance) continue;
		best = target;
		best_distance = distance;
	}
	return best && S_CastUnitTargetSpell(caster, code, best);
}

/* Spawn the authored rider first, then remove both inputs (Warsmash CoupleInstant). */
static void couple_execute(edict_t *caster, spellTarget_t st, abilityitem_t const *spell) {
	edict_t *target = st.entity, *rider;
	uint32_t level, result;
	vec2_t origin;

	if (!caster || !spell || !target || !couple_validate(caster, st, spell)) return;
	level = S_SpellLevel(caster, spell->code);
	result = S_SpellUnitId(spell->code, level);
	origin = caster->s.origin2;
	rider = SP_SpawnAtLocationNoBirth(result, caster->s.player, &origin);
	if (!rider) {
		fprintf(stderr, "WC3_COUPLE: failed to spawn rider %.4s from %.4s\n",
		        (cstring_t)&result, (cstring_t)&spell->code);
		return;
	}
	rider->s.angle = rider->facing = caster->facing;
	G_ActivateUnitFood(rider);
	if (rider->stand) rider->stand(rider);
	if (spell->ability && spell->ability->proc == CAbilityCoupleInstant)
		S_SpellCommitCast(caster, spell->code, level);
	G_FreeEdict(target);
	G_FreeEdict(caster);
}

static bool decouple_validate(edict_t *caster, spellTarget_t st, abilityitem_t const *spell) {
	uint32_t level, a, b;

	(void)st;
	if (!caster || !spell || !S_SpellIsAliveTarget(caster)) return false;
	level = S_SpellLevel(caster, spell->code);
	a = S_SpellDataId(spell->code, level, 1);
	b = S_SpellDataId(spell->code, level, 2);
	return a && b;
}

/* The nearest unit Couple Instant may pair the caster with, or, given `only`, that unit if it is such a partner:
 * the button searches, the AI's MergeUnits names its partner, and both go through the same test. */
static edict_t *couple_instant_nearest(edict_t *caster, abilityitem_t const *spell, edict_t const *only) {
	edict_t *best = NULL;
	float best_distance = FLT_MAX;
	uint32_t level, partner;
	float radius;

	if (!caster || !spell) return NULL;
	level = S_SpellLevel(caster, spell->code);
	partner = S_SpellDataId(spell->code, level, 1);
	radius = S_SpellNumber(spell->code, ABILITY_NUMBER_AREA, level);
	if (!partner || radius <= 0.0f) {
		return NULL;
	}
	FILTER_EDICTS(target, (!only || target == only) && S_SpellIsAliveTarget(target) && target != caster &&
	              target->class_id == partner && S_SpellIsFriend(caster, target)) {
		float const distance = Vector2_distance(&caster->s.origin2, &target->s.origin2);
		if (distance > radius || distance >= best_distance ||
		    !S_SpellAllowsTarget(spell->code, caster, target)) continue;
		best = target;
		best_distance = distance;
	}
	return best;
}

/* Couple Instant's Area is an acquisition radius, not the distance at which
 * the two units can combine. Keep the normal collision-edge interaction
 * distance small so the mount walks up to its partner before merging. */
static float couple_instant_interaction_range(edict_t const *caster, edict_t const *target) {
	return MAX(32.0f, caster ? caster->collision : 0.0f) +
	       MAX(0.0f, target ? target->collision : 0.0f);
}

/* "Move To Partner" (DataB) of the casting row: set, the caster walks to its partner; clear, the partner comes to the
 * caster. 1.29.2 sets it on the Hippogryph's Aco3 only, so the Hippogryph goes whichever of the pair is ordered. The
 * caster always walked before, so an Archer's Aco2 sent the Archer. */
static edict_t *couple_instant_walker(edict_t *caster, edict_t *target, uint32_t code) {
	return S_SpellData(code, S_SpellLevel(caster, code), 2) ? caster : target;
}

/* Dispatch reaches this procedure for any row whose `code` is Acoi; it used to accept only the rawcodes Aco2 and
 * Aco3, so a map's own copy of Couple Instant could not be cast by a player. */
static bool couple_instant_validate(edict_t *caster, spellTarget_t st, abilityitem_t const *spell) {
	if (!caster || !spell || st.type != SPELL_TARGET_NONE) return false;
	if (!G_UnitAbilityResearchAvailable(caster, spell->code)) {
		return false;
	}
	return couple_instant_nearest(caster, spell, NULL) != NULL;
}

/* Couple Instant onto a chosen partner: the two merge at once when they touch, otherwise the unit "Move To Partner"
 * names walks to the other and S_CoupleInstantApproachThink merges on arrival. False when neither happened. */
static bool couple_instant_begin(edict_t *caster, edict_t *target, abilityitem_t const *spell) {
	spellTarget_t target_call;
	float distance = Vector2_distance(&caster->s.origin2, &target->s.origin2);
	if (distance > couple_instant_interaction_range(caster, target)) {
		edict_t *walker = couple_instant_walker(caster, target, spell->code);
		edict_t *goal = walker == caster ? target : caster;
		edict_t *thinker = G_Spawn();
		if (!thinker) return false;
		/* Replacing an order cancels any older couple approach first. */
		FILTER_EDICTS(other, other->inuse && other->think == S_CoupleInstantApproachThink &&
		              other->owner == caster)
			G_FreeEdict(other);
		order_move(walker, goal);
		if (walker->goalentity != goal || !move_is_active_order_walk(walker)) {
			G_FreeEdict(thinker);
			return false;
		}
		thinker->owner = caster;
		thinker->goalentity = target;
		thinker->class_id = spell->code;
		channel_t *cast = G_AddChannel(thinker);
		cast->owner_spawn_time = caster->spawn_time;
		cast->target_spawn_time = target->spawn_time;
		thinker->think = S_CoupleInstantApproachThink;
		return true;
	}
	target_call = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = target);
	couple_execute(caster, target_call, spell);
	return !caster->inuse; /* the merge frees both units once the rider stands */
}

static void couple_instant_execute(edict_t *caster, spellTarget_t st, abilityitem_t const *spell) {
	edict_t *target;
	if (!couple_instant_validate(caster, st, spell)) return;
	target = couple_instant_nearest(caster, spell, NULL);
	if (target) couple_instant_begin(caster, target, spell);
}

/* The AI's MergeUnits chooses both units of a pair, as the coupletarget order 1.29.2 authors for Aco2 names its
 * partner: this is the couple button's order onto that partner instead of the nearest one. Research, cooldown, cost
 * and reach (Area, or Rng for the targeted Acoa/Acoh shape, which has no approach) hold as they do for the button. */
bool S_CastCoupleWith(edict_t *caster, uint32_t code, edict_t *partner) {
	abilityitem_t const spell = S_AbilityItem(code);
	abilityProc_t const proc = spell.ability ? spell.ability->proc : NULL;
	if (!caster || !partner || !G_UnitAbilityLevel(caster, code)) return false;
	if (proc == CAbilityCoupleArcher || proc == CAbilityCoupleHippogryph)
		return S_CastUnitTargetSpell(caster, code, partner);
	if (proc != CAbilityCoupleInstant || !G_UnitAbilityResearchAvailable(caster, code) ||
	    !G_IsUnitAbilityAvailable(caster, code) || couple_instant_nearest(caster, &spell, partner) != partner ||
	    !S_SpellCanActivate(caster, code, S_SpellLevel(caster, code), false)) return false;
	return couple_instant_begin(caster, partner, &spell);
}

/* The Couple Instant approach a unit is part of, as the one walking or the one walked to; NULL when it has none.
 * MergeUnits reads it so a pair already on its way is counted and not ordered again. */
edict_t *S_CoupleApproach(edict_t const *unit) {
	FILTER_EDICTS(thinker, thinker->inuse && thinker->think == S_CoupleInstantApproachThink &&
	              (S_SpellChannelOwner(thinker) == unit || S_SpellChannelTarget(thinker) == unit))
		return thinker;
	return NULL;
}

void S_CoupleInstantApproachThink(edict_t *thinker) {
	edict_t *caster = S_SpellChannelOwner(thinker);
	edict_t *target = S_SpellChannelTarget(thinker);
	uint32_t code = thinker ? thinker->class_id : 0;
	abilityitem_t spell = S_AbilityItem(code);
	spellTarget_t target_call;
	edict_t *walker, *goal;
	float distance;

	/* The unit that walks is the one the casting row's "Move To Partner" names, the caster or its partner. */
	walker = caster && target ? couple_instant_walker(caster, target, code) : NULL;
	goal = walker == caster ? target : caster;
	if (!caster || !target || !spell.ability || spell.ability->proc != CAbilityCoupleInstant ||
	    !G_UnitAbilityResearchAvailable(caster, code) ||
	    !S_SpellIsAliveTarget(target) || !S_SpellIsFriend(caster, target) ||
	    target->class_id != S_SpellDataId(code, S_SpellLevel(caster, code), 1) ||
	    !S_SpellAllowsTarget(code, caster, target)) {
		if (walker && walker->goalentity == goal) {
			walker->goalentity = NULL;
			unit_stand(walker);
		}
		G_FreeEdict(thinker);
		return;
	}
	if (!G_IsUnitAbilityAvailable(caster, code)) {
		if (walker->goalentity == goal) {
			walker->goalentity = NULL;
			unit_stand(walker);
		}
		G_FreeEdict(thinker);
		return;
	}
	if (walker->goalentity != goal) {
		G_FreeEdict(thinker);
		return;
	}
	distance = Vector2_distance(&caster->s.origin2, &target->s.origin2);
		if (distance > couple_instant_interaction_range(caster, target)) {
		if (walker->movement && (walker->movement->flow_unreachable || walker->movement->flow_goal_reached)) {
			walker->goalentity = NULL;
			unit_stand(walker);
			G_FreeEdict(thinker);
			return;
		}
		if (!move_is_active_order_walk(walker)) {
			G_FreeEdict(thinker);
			return;
		}
		return;
	}
	walker->goalentity = NULL;
	unit_stand(walker);
	target_call = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = target);
	if (S_SpellCanActivate(caster, code, S_SpellLevel(caster, code), false)) {
		couple_execute(caster, target_call, &spell);
	}
	G_FreeEdict(thinker);
}

static edict_t *decouple_spawn(edict_t *rider, uint32_t unit_id, bool offset_from_partner) {
	edict_t *ent;

	if (!rider || !unit_id) return NULL;
	ent = SP_SpawnAtLocationNoBirth(unit_id, rider->s.player, &rider->s.origin2);
	if (!ent) {
		fprintf(stderr, "WC3_COUPLE: failed to spawn companion %.4s on dismount\n", (cstring_t)&unit_id);
		return NULL;
	}
	ent->s.angle = ent->facing = rider->facing;
	if (offset_from_partner) {
		vec2_t const requested = { rider->s.origin2.x + 64.0f, rider->s.origin2.y };
		vec2_t position;
		/* Prefer the nearest collision-safe spot. If static pathing data is
		 * unavailable, still place the Archer beside the mount instead of
		 * leaving both companions stacked at the rider's origin. */
		G_FindUnitUnstuckPosition(ent, &requested, &position);
		ent->s.origin2 = position;
		ent->s.origin.x = position.x;
		ent->s.origin.y = position.y;
		gi.LinkEntity(ent);
	}
	G_ActivateUnitFood(ent);
	if (ent->stand) ent->stand(ent);
	return ent;
}

static void decouple_execute(edict_t *caster, spellTarget_t st, abilityitem_t const *spell) {
	uint32_t level, a, b;
	edict_t *first, *second;

	(void)st;
	if (!caster || !spell || !decouple_validate(caster, st, spell)) return;
	level = S_SpellLevel(caster, spell->code);
	a = S_SpellDataId(spell->code, level, 1);
	b = S_SpellDataId(spell->code, level, 2);
	/* Place the mount first at the rider's position, then find a free nearby
	 * ground position for its Archer companion. */
	second = decouple_spawn(caster, b, false);
	first = decouple_spawn(caster, a, true);
	if (!first || !second) {
		if (first) G_FreeEdict(first);
		if (second) G_FreeEdict(second);
		return;
	}
	/* 1.29.2 reports the Archer to its regions before the mount (enter-ways.j). */
	G_UnitEnteredWorld(first), G_UnitEnteredWorld(second);
	G_FreeEdict(caster);
}

BZ_VALIDATED_SPELL_PROC(AbilityCoupleArcher, couple_validate, couple_execute)
BZ_VALIDATED_SPELL_PROC(AbilityCoupleHippogryph, couple_validate, couple_execute)
BZ_VALIDATED_SPELL_PROC(AbilityDecouple, decouple_validate, decouple_execute)
BZ_VALIDATED_SPELL_PROC(AbilityCoupleInstant, couple_instant_validate, couple_instant_execute)
