/*
 * look_at.c -- a script turns a part of a unit's model to another unit: SetUnitLookAt and ResetUnitLookAt (#2935).
 *
 * 1.29.2 (tools/parity/probes/input-look-at.j, Warcraft III.exe 0x4ab650 and 0x69ddd0):
 * - The text names a bone, by the words of common/attach_words.h with spaces between them. A word it does not know means
 *   "bone_head", and an empty text does nothing. The unit type's Boneprops come after them, "alternate" on the six
 *   morphed forms whose model has a second head.
 * - The bone points at the target and follows it, walking or standing, in every direction and without a limit, up and
 *   down too. The offset is in the world, from the target's own place, its flying height included.
 * - Once the target is removed the bone keeps the place where it was. ResetUnitLookAt gives it back to the animation.
 * - A unit has one such part. The next call replaces it, and so does the attack of a tower, which aims its head.
 * Both natives did nothing in ours. The renderer turns the part (renderer/mdx/r_mdx_aim.c); what the unit does and
 * where it faces stay as they are. See docs/games/warcraft-3/turret-heads.md.
 */
#include "g_local.h"
#include "skills/s_skills.h"
#include "common/replay.h"
#include "games/warcraft-3/common/attach_words.h"

/* Adds a text's words to those of the part; false when it had none. */
static bool look_add_words(lookAt_t *look, cstring_t text, cstring_t breaks) {
    size_t len = strlen(look->part);
    bool any = false;
    for (int word; WC3_NextBoneWord(&text, breaks, &word); any = true) {
        cstring_t const name = wc3_bone_words[word < 0 ? WC3_BONE_HEAD : word];
        if (len + 1 + strlen(name) >= sizeof(look->part)) break;
        len += (size_t)snprintf(look->part + len, sizeof(look->part) - len, "%s%s", len ? " " : "", name);
    }
    return any;
}

void G_SetUnitLookAt(edict_t *unit, cstring_t bone, edict_t const *target, vec3_t const *offset) {
    lookAt_t look = { .target = target->s.number, .target_serial = target->serial, .at = target->s.origin,
                      .offset = *offset };
    cstring_t const more = unit->data.UnitProfile ? unit->data.UnitProfile->boneProps : NULL;
    if (!bone || !look_add_words(&look, bone, " ")) return;
    if (more) look_add_words(&look, more, WC3_BONE_BREAKS);
    lookAt_t *held = G_AddLookAt(unit);
    look.component = held->component;
    *held = look;
}

static edict_t const *look_target(lookAt_t const *look) {
    edict_t const *target = &g_edicts[look->target];
    return target->inuse && target->serial == look->target_serial ? target : NULL;
}

void G_RunLookAt(edict_t *unit) {
    lookAt_t *look = G_GetLookAt(unit);
    entityState_t aim = { 0 };
    if (!look) return;
    edict_t const *target = look_target(look);
    if (target) look->at = target->s.origin;
    S_CustomizeAttackAim(BZ_REPLAY_OBSERVER, unit, &aim); /* who sees every target */
    if (aim.look_at) G_FreeLookAt(unit);
}

/* What the unit's model points at in one viewer's copy of its state. A target the viewer does not see stays out, as for
 * a tower's head: 1.29.2 goes on pointing there and gives the hidden unit away. No client is sent a dummy without a
 * model, so the place where it stands goes instead. */
void G_CustomizeLookAt(uint32_t player, edict_t const *unit, entityState_t *state) {
    lookAt_t const *look = G_GetLookAt(unit);
    S_CustomizeAttackAim(player, unit, state);
    if (!look || state->look_at) return;
    edict_t const *target = look_target(look);
    vec3_t const at = target ? target->s.origin : look->at;
    vec3_t offset = look->offset;
    if (target && target->s.model && !(target->svflags & SVF_NOCLIENT)) {
        if (!G_FowPlayerCanSeeEntity(player, target)) return;
        state->look_at = target->s.number;
    } else {
        state->look_at = LookAtPackPoint(&(vec2_t){ at.x, at.y });
        offset.z += at.z;
    }
    state->look_part = G_NameConfigstring(look->part);
    FOR_LOOP(i, 3) state->look_offset[i] = (int16_t)MAX(-INT16_MAX, MIN(INT16_MAX, (&offset.x)[i]));
}
