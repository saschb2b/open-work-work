#include "s_skills.h"
#include "hud/command_card_refresh.h"

cstring_t const crypt_fiend_burrow_orders[] = { "burrow", "unburrow", NULL };

#define FIEND_NORMAL MAKEFOURCC('u','c','r','y')
#define FIEND_BURROWED MAKEFOURCC('u','c','r','m')
#define FIEND_BURROW_ABILITY MAKEFOURCC('A','b','u','r')

/* The end of a morph clip stands the fiend in the form it is becoming: buried (Alternate) after Burrow, risen after
 * Unburrow. The clips (1.0 s) end before the type changes (1.45 s, #1670), so the unit's type cannot tell. */
static void crypt_fiend_burrow_morph_end(edict_t *unit) {
    G_AddUnitAnimationProperties(unit, "alternate", true);
    unit_stand(unit);
}

static void crypt_fiend_unburrow_morph_end(edict_t *unit) {
    G_AddUnitAnimationProperties(unit, "alternate", false);
    unit_stand(unit);
}

static umove_t crypt_fiend_burrow_morph = {
    "morph", NULL, crypt_fiend_burrow_morph_end, CAbilityCryptFiendBurrow
};

static umove_t crypt_fiend_unburrow_morph = {
    "morph alternate", NULL, crypt_fiend_unburrow_morph_end, CAbilityCryptFiendBurrow
};

static void crypt_fiend_burrow_play_morph(edict_t *unit, bool burrowed) {
    animation_t const *morph;
    /* Both stock forms use CryptFiend.mdx. The destination's Alternate tag
     * selects the buried idle, while the transition itself is untagged. */
    if (burrowed) G_AddUnitAnimationProperties(unit, "alternate", false);
    unit_setmove(unit, burrowed ? &crypt_fiend_burrow_morph : &crypt_fiend_unburrow_morph);
    morph = unit->animation;
    G_AddUnitAnimationProperties(unit, "alternate", true);
    if (morph) {
        /* Keep the untagged Morph clip selected while the burrow tag is active. */
        unit->animation = morph;
        unit->s.frame = morph->interval[0];
    } else {
        /* Custom models may omit morph clips; retain the correct form and
         * immediately settle into its matching stand animation. */
        (burrowed ? crypt_fiend_burrow_morph_end : crypt_fiend_unburrow_morph_end)(unit);
    }
}

/* The fiend takes its other type at the morph's end (A_MORPH_END, #1670), in place, standing in that form. */
static bool crypt_fiend_burrow_turn(edict_t *unit) {
    uint32_t const target = unit->class_id == FIEND_NORMAL ? FIEND_BURROWED : FIEND_NORMAL;
    if (!G_TransformUnitType(unit, target)) return false;
    (target == FIEND_BURROWED ? crypt_fiend_burrow_morph_end : crypt_fiend_unburrow_morph_end)(unit);
    return true;
}

static bool crypt_fiend_burrow_can_cast(edict_t const *unit) {
    return unit && (unit->class_id == FIEND_NORMAL || unit->class_id == FIEND_BURROWED) &&
           G_UnitAbilityResearchAvailable(unit, FIEND_BURROW_ABILITY);
}

BZ_ABILITY_PROC(CAbilityCryptFiendBurrow) {
    switch (msg) {
    case A_COMMAND: {
        gameClient_t *client;
        uint32_t subgroup;
        bool executed = false;
        if (!ent || !call || !call->entity || !(client = call->entity->client)) return false;
        subgroup = ent->class_id;
        FOR_CONTROLLABLE_SELECTED_UNITS(client, unit) {
            if (unit->class_id != subgroup || !crypt_fiend_burrow_can_cast(unit)) continue;
            if (S_CastNoTargetSpell(unit, FIEND_BURROW_ABILITY)) executed = true;
        }
        if (executed) G_RefreshCommandCardPreservingMode(call->entity);
        return executed;
    }
    case A_ORDER:
        if (!call || !call->order || !crypt_fiend_burrow_can_cast(ent)) return false;
        if (!strcmp(call->order, "burrow") && ent->class_id != FIEND_NORMAL) return false;
        if (!strcmp(call->order, "unburrow") && ent->class_id != FIEND_BURROWED) return false;
        if (strcmp(call->order, "burrow") && strcmp(call->order, "unburrow")) return false;
        return S_CastNoTargetSpell(ent, FIEND_BURROW_ABILITY);
    case A_TOGGLE_ON:
        return ent && ent->class_id == FIEND_BURROWED;
    case A_VALIDATE:
        return crypt_fiend_burrow_can_cast(ent);
    case A_EXECUTE: {
        bool const burrowed = ent && ent->class_id == FIEND_NORMAL;
        if (!crypt_fiend_burrow_can_cast(ent)) return false;
        ent->goalentity = NULL;
        if (ent->orders) ent->orders->resource_goal = NULL;
        move_reset_progress(ent);
        /* The fiend keeps its type through the morph's hold (S_SpellMorphMs, #1670); a row without a Dur turns it now. */
        if (!S_SpellMorphMs(ent, FIEND_BURROW_ABILITY) && !crypt_fiend_burrow_turn(ent)) return false;
        crypt_fiend_burrow_play_morph(ent, burrowed);
        return true;
    }
    case A_MORPH_END:
        return crypt_fiend_burrow_turn(ent);
    /* Fix (#1685): the burrowed form is invisible to enemies from the moment it is that type, at the burrow's end and
     * when placed so. 1.29.2's Fiends turned invisible at 1.5 s and stayed so; neither form's data lists Permanent
     * Invisibility, and the engine's stayed visible. SP_SpawnUnit clears runtime.flags and sends A_UNIT_INIT on every
     * type rebind, so rising clears it. It shares Permanent Invisibility's flag; with no Apiv, a cast (unburrow) ends it
     * (S_PermanentInvisibilityReveal). */
    case A_UNIT_INIT: {
        uint32_t const code = call && call->item ? call->item->code : 0;
        if (!ent || !code || ent->class_id != S_SpellUnitId(code, MAX(1u, S_SpellLevel(ent, code)))) return false;
        ent->runtime.flags |= UNIT_BALANCE_PERMANENT_INVISIBLE;
        if (ent->vision) ent->vision->reveal_until = 0;
        return true;
    }
    default:
        return CAbilitySimpleSpell(ent, msg, call);
    }
}
