#ifdef BZ_TESTS
#include "t_utils.h"

static cstring_t const edsf_birth = "TestUI\\Models\\anim_pulse.mdx";
static cstring_t const edsf_stand = "TestUI\\Models\\anim_oneshot.mdx";
static cstring_t const edsf_death = "TestUI\\Models\\anim_projectile.mdx";

static void edsf_check_retired_point(cstring_t model, uint32_t now) {
    reset_entities();
    setup_test_world();
    level.time = now;

    vec2_t const point = { 64.0f, 64.0f };
    edict_t *effect = G_SpawnModelEffect(model, &point, NULL, NULL, false);
    T_ASSERT(effect && effect->animation);
    if (!effect || !effect->animation) return;
    uint32_t const first = effect->animation->interval[0];

    G_DestroyEffect(effect);
    T_ASSERT(effect->inuse);
    if (!effect->inuse) return;
    T_EQ(effect->s.frame, first);
    T_ASSERT(!(effect->s.renderfx & RF_HIDDEN));
    G_DestroyEffect(effect);
    G_RunEntities();
    T_ASSERT(effect->inuse);
    T_EQ(effect->s.frame, first);

    level.time += FRAMETIME;
    G_RunEntities();
    T_ASSERT(effect->inuse);
    T_EQ(effect->s.frame, first + FRAMETIME);
    G_DestroyEffect(effect);
    T_ASSERT(effect->inuse);
    T_EQ(effect->s.frame, first + FRAMETIME);

    FOR_LOOP(i, 8) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_ASSERT(effect->inuse);
    level.time += FRAMETIME;
    G_RunEntities();
    T_ASSERT(!effect->inuse);
}

TEST(wc3_effect_destroy_same_frame, birth_at_nonzero_clock_and_stand_at_zero_play_once) {
    edsf_check_retired_point(edsf_birth, 3000);
    edsf_check_retired_point(edsf_stand, 0);
}

TEST(wc3_effect_destroy_same_frame, death_attachment_and_explicit_cleanup_keep_their_paths) {
    reset_entities();
    setup_test_world();
    level.time = 3000;

    vec2_t const point = { 64.0f, 64.0f };
    edict_t *target = G_Spawn();
    edict_t *attached = G_SpawnModelEffect(edsf_birth, NULL, target, "origin", false);
    edict_t *without_model = G_SpawnModelEffect("", &point, NULL, NULL, false);
    edict_t *dying = G_SpawnModelEffect(edsf_death, &point, NULL, NULL, false);
    edict_t *held = G_SpawnModelEffect(edsf_birth, &point, NULL, NULL, false);
    edict_t *temporary = G_SpawnModelEffect(edsf_birth, &point, NULL, NULL, true);
    T_ASSERT(target && attached && without_model && dying && held && temporary);
    if (!target || !attached || !without_model || !dying || !held || !temporary) return;

    G_DestroyEffect(attached);
    G_DestroyEffect(without_model);
    G_DestroyEffect(dying);
    G_DestroyEffect(temporary);
    T_ASSERT(!attached->inuse);
    T_ASSERT(!without_model->inuse);
    T_ASSERT(dying->inuse);
    T_ASSERT(dying->animation && G_AnimationHasPrimary(dying->animation, "death"));
    T_ASSERT(!temporary->inuse);

    level.time += FRAMETIME;
    G_RunEntities();
    T_ASSERT(held->inuse);
    G_DestroyEffect(held);
    G_DestroyEffect(held);
    T_ASSERT(!held->inuse);
}
#endif
