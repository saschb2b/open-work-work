#include "s_skills.h"
#include "hud/command_card_refresh.h"

cstring_t const stone_form_orders[] = { "stoneform", "unstoneform", NULL };

/* Down into the stone, 2.5 s in the stock model, and out of it, 0.8 s, in a cloud that leaves the shards. */
static umove_t stone_form_landing = { "morph", NULL, unit_stand, CAbilityStoneForm };
static umove_t stone_form_takeoff = { "morph alternate", NULL, unit_stand, CAbilityStoneForm };

static bool stone_form_types(uint32_t code, uint32_t *base, uint32_t *stone) {
    AbilityData_t const *ability = G_AbilityData(code);
    if (!ability || !ability->id || !ability->level[0].data[0].id || !ability->level[0].unitID) return false;
    *base = ability->level[0].data[0].id;
    *stone = ability->level[0].unitID;
    return true;
}

static bool stone_form_is_on(edict_t const *unit, uint32_t code) {
    uint32_t base, stone;
    return unit && stone_form_types(code, &base, &stone) && unit->class_id == stone;
}

static bool stone_form_can_transform(edict_t const *unit, uint32_t code) {
    uint32_t base, stone;
    return unit && stone_form_types(code, &base, &stone) && (unit->class_id == base || unit->class_id == stone);
}

/* Altitude Adjustment Duration (DataC): how long the picture takes to the ground or up from it. */
static float stone_form_climb(edict_t const *unit, uint32_t code) {
    return S_SpellData(code, MAX(1u, S_SpellLevel(unit, code)), 3);
}

/* Fix (#3222): the two forms changed into each other without a clip. Both are one model, whose clips between them have
 * no tag: the statue's is lifted to select them and is back at once for whatever comes next (raven_play_morph). */
static void stone_form_play(edict_t *unit, umove_t *move, bool stone) {
    animation_t const *clip;
    G_AddUnitAnimationProperties(unit, "alternate", false);
    unit_setmove(unit, move);
    clip = unit->animation;
    G_AddUnitAnimationProperties(unit, "alternate", stone);
    if (!clip) {
        unit_stand(unit); /* a custom model may have none */
        return;
    }
    unit->animation = clip;
    unit->s.frame = clip->interval[0];
}

/* The unit takes its other type. A statue goes on with the clip and the way down the Gargoyle began, a Gargoyle rises
 * once its order is over, Dur after it (input-stone-form.j). */
static bool stone_form_turn(edict_t *unit, uint32_t code) {
    bool const landing = !stone_form_is_on(unit, code);
    animation_t const *const clip = unit->currentmove == &stone_form_landing ? unit->animation : NULL;
    uint32_t const frame = unit->s.frame, level = MAX(1u, S_SpellLevel(unit, code));
    float const height = unit->unitinfo.FlyHeight;
    uint32_t base, stone;
    if (!stone_form_can_transform(unit, code) || !stone_form_types(code, &base, &stone) ||
        !G_TransformUnitType(unit, landing ? stone : base)) return false;
    /* The 30 s cooldown (Cool1) belongs to leaving: 1.29.2's statues took `unstoneform` 3 s and 14 s after
     * `stoneform` (ai-spell-casting.md, #1671). The commit started it before this effect; entering clears it, and the
     * cast back starts it. The order back was refused until it ran out, and only the computer's Gargoyles cleared it. */
    if (landing) S_SpellEndCooldown(unit, code);
    /* Gargoyle Stone Form keeps the Gargoyle model and selects its authored
     * Alternate animation set for the statue presentation.  The alternate
     * unit type supplies gameplay stats; the model tag supplies the visible
     * stone form, matching Warcraft's Required Animation Names behavior. */
    G_AddUnitAnimationProperties(unit, "alternate", landing);
    unit->goalentity = NULL;
    unit->orders->resource_goal = NULL;
    move_reset_progress(unit);
    unit_stand(unit);
    float const to = unit->unitinfo.FlyHeight;
    uint32_t const hold = (uint32_t)(MAX(0.0f, S_SpellNumber(code, ABILITY_NUMBER_DURATION, level)) * 1000.0f + 0.5f);
    unit->unitinfo.FlyHeight = height;
    if (!landing) {
        S_ChangeHeight(unit, to, hold, stone_form_climb(unit, code));
        stone_form_play(unit, &stone_form_takeoff, false);
    } else if (clip) {
        stone_form_play(unit, &stone_form_landing, true);
        if (unit->animation == clip) unit->s.frame = frame;
    }
    return true;
}

/* A landing (stoneform) keeps the Gargoyle until the morph's hold ends (S_SpellMorphMs, #1670), a takeoff (unstoneform)
 * has none and turns it now. The landing's clip has the flight in it: its root climbs while the unit's own height goes
 * to 0, which a script reads from the order on, and comes down over the change of type. */
static bool stone_form_execute(edict_t *unit, uint32_t code) {
    if (stone_form_is_on(unit, code)) return stone_form_turn(unit, code);
    S_ChangeHeight(unit, 0.0f, 0, stone_form_climb(unit, code));
    if (!S_SpellMorphMs(unit, code)) return stone_form_turn(unit, code);
    stone_form_play(unit, &stone_form_landing, false);
    return true;
}

BZ_ABILITY_PROC(CAbilityStoneForm) {
    uint32_t code = call && call->item ? call->item->code : 0;
    switch (msg) {
    case A_COMMAND:
        return ent && call && call->entity && call->entity->client && S_FormCommand(call->entity, ent, code);
    case A_ORDER:
        /* Immediate orders use shared cast validation, preserving ownership and cooldown checks. */
        return false;
    /* Fix (#3313): a statue's button is Gargoyle Form (Unart, Untip); it showed the Stone Form the unit already has. */
    case A_TOGGLE_ON:
        return stone_form_is_on(ent, code);
    case A_VALIDATE:
        return stone_form_can_transform(ent, code);
    case A_EXECUTE:
        return ent && code && stone_form_execute(ent, code);
    case A_MORPH_END:
        return ent && code && stone_form_turn(ent, code);
    /* Fix (#3213): a statue a script creates is one from birth; only the cast set the tag, so it flapped its wings. */
    case A_UNIT_INIT:
        if (!code || ent->class_id != S_SpellUnitId(code, MAX(1u, S_SpellLevel(ent, code)))) return false;
        G_AddUnitAnimationProperties(ent, "alternate", true);
        return true;
    /* Fix (#1672): the statue regains DataE (Life Regeneration Rate, 8) a second on any ground; 1.29.2's went 228, 268,
     * 308 at 5, 10, 15 s while both forms' regenHP is blight-only. The engine's statue regained nothing. */
    case A_LIFE_REGEN: {
        uint32_t const level = MAX(1u, S_SpellLevel(ent, code));
        if (!code || ent->class_id != S_SpellUnitId(code, level)) return 0;
        return (intptr_t)(MAX(0.0f, S_SpellData(code, level, 5)) * 1000.0f + 0.5f);
    }
    default:
        return CAbilitySimpleSpell(ent, msg, call);
    }
}
