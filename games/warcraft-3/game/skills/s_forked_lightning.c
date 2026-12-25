/*
 * s_forked_lightning.c - Forked Lightning (ANfl, ACfl).
 */
#include "skills/s_forked_lightning.h"
#include "skills/s_skills.h"
#include "world/lightning.h"

/* Retail Forked Lightning always strikes the primary selected target, then
 * fills remaining forks from the closest eligible units in the cone. */
uint32_t S_ForkedLightningHits(forkCast_t const *cast, edict_t **hits) {
    edict_t *const caster = cast->caster, *const aimed = cast->target;
    uint32_t const code = cast->code, level = cast->level;
    uint32_t const most = MIN(FORK_MAX_TARGETS, (uint32_t)MAX(1.0f, S_SpellData(code, level, 2)));
    float const range = S_SpellRange(code, level), authored = S_SpellData(code, level, 3);
    float const length = authored > range ? authored : range;
    float const near_width = S_SpellNumber(code, ABILITY_NUMBER_AREA, level), wide = S_SpellData(code, level, 4);
    float const far_width = wide > 0.0f ? wide : near_width;
    float distances[FORK_MAX_TARGETS];
    uint32_t count = 0;
    if (!caster || !aimed || length <= 0.0f) return 0;
    vec2_t const aim = Vector2_sub(&aimed->s.origin2, &caster->s.origin2);
    float const aim_length = Vector2_len(&aim);
    if (aim_length <= 0.0f) return 0;
    vec2_t const direction = Vector2_scale(&aim, 1.0f / aim_length);

    if (S_SpellIsAliveTarget(aimed) && !S_SharesSpells(caster, aimed) && S_SpellAllowsTarget(code, caster, aimed))
        hits[count] = aimed, distances[count++] = 0.0f;
    FILTER_EDICTS(target, target != aimed && target != caster && S_SpellAreaReaches(target) && S_SpellIsEnemy(caster, target) &&
                  S_SpellAllowsTarget(code, caster, target)) {
        vec2_t const offset = Vector2_sub(&target->s.origin2, &caster->s.origin2);
        float const along = Vector2_dot(&offset, &direction), distance = Vector2_len(&offset);
        float const across = fabsf(offset.x * direction.y - offset.y * direction.x);
        float const width = near_width + (far_width - near_width) * MIN(1.0f, MAX(0.0f, along / length));
        if (along < 0.0f || distance > length || along > length || across > width) continue;
        uint32_t insert = count;
        while (insert > 1 && distances[insert - 1] > distance) {
            if (insert < most) distances[insert] = distances[insert - 1], hits[insert] = hits[insert - 1];
            insert--;
        }
        if (insert >= most) continue;
        distances[insert] = distance, hits[insert] = target;
        if (count < most) count++;
    }
    return count;
}

/* Name=Forked Lightning
 * Ubertip="Strikes multiple enemy units with lightning."
 */
BZ_SIMPLE_SPELL_PROC(AbilityForkedLightning) {
    uint32_t const level = S_SpellLevel(caster, spell->code);
    forkCast_t const cast = { .caster = caster, .target = st.entity, .code = spell->code, .level = level };
    edict_t *targets[FORK_MAX_TARGETS];
    uint32_t const count = S_ForkedLightningHits(&cast, targets);

    FOR_LOOP(i, count) {
        edict_t *target = targets[i];
        G_SpawnAbilityLightning(&(abilityLightningParams_t){
            .ability_id = spell->code, .index = 0,
            .source = caster, .target = target, /* 1.29.2 cuts it off at Dur (0.7 s), before it has faded (#3165) */
            .duration_ms = G_LightningMs(S_SpellDuration(spell->code, level, false)), .fade_ms = LIGHTNING_FADE_MS,
        });
        S_SpellDamage(target, caster, MAX(1.0f, S_SpellData(spell->code, level, 1)));
        G_SpawnAbilityEffectTarget(spell->code, WC3_EFFECT_SPECIAL, 0, target, NULL, true);
    }
}
