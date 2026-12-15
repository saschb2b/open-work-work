#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "common/replay.h"

TEST(wc3_effect_boundary_tint, only_live_point_art_requests_the_boundary_exception) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    G_FowInit();
    G_FowConnectPlayer(0);
    vec2_t const near = { 256, 0 }, far = { 2000, 0 };
    cstring_t const model = "TestUI\\Models\\anim_projectile.mdx";
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    unit->svflags |= SVF_MONSTER;
    unit->s.player = 0;
    unit->health.value = unit->health.max_value = 100;
    unit->runtime.sight_radius.day = unit->runtime.sight_radius.night = 600;
    edict_t *point = G_SpawnModelEffect(model, &near, NULL, NULL, false);
    edict_t *hidden = G_SpawnModelEffect(model, &far, NULL, NULL, false);
    edict_t *attached = G_SpawnModelEffect(model, NULL, unit, "origin", false);
    edict_t *temporary = G_SpawnModelEffect(model, &near, NULL, NULL, true);
    edict_t *scenery = alloc_test_unit(MAKEFOURCC('L','T','c','r'), near.x, near.y);
    scenery->svflags |= SVF_STATIC_SCENERY;
    T_ASSERT(point && hidden && attached && temporary);
    if (point && hidden && attached && temporary) {
        G_FowUpdate();
        T_ASSERT(globals.CanSeeEntity(0, point));
        T_ASSERT(!globals.CanSeeEntity(0, hidden));
        T_ASSERT(globals.CanSeeEntity(BZ_REPLAY_OBSERVER, hidden));
        entityState_t state = point->s;
        globals.CustomizeEntity(0, point, &state);
        T_ASSERT(state.flags & EF_NO_BOUNDARY_TINT);
        T_ASSERT(!(state.renderfx & RF_NO_FOGOFWAR));
        T_ASSERT(!(point->s.flags & EF_NO_BOUNDARY_TINT));
        state = hidden->s;
        globals.CustomizeEntity(BZ_REPLAY_OBSERVER, hidden, &state);
        T_ASSERT(state.flags & EF_NO_BOUNDARY_TINT);

        state = scenery->s;
        state.flags |= EF_NO_BOUNDARY_TINT;
        globals.CustomizeEntity(0, scenery, &state);
        T_ASSERT(!(state.flags & EF_NO_BOUNDARY_TINT));
        state = temporary->s;
        globals.CustomizeEntity(0, temporary, &state);
        T_ASSERT(!(state.flags & EF_NO_BOUNDARY_TINT));
        state = attached->s;
        globals.CustomizeEntity(0, attached, &state);
        T_ASSERT(!(state.flags & EF_NO_BOUNDARY_TINT));
        G_DestroyEffect(attached);
        T_ASSERT(attached->inuse && attached->animation && !attached->goalentity);
        state = attached->s;
        globals.CustomizeEntity(0, attached, &state);
        T_ASSERT(!(state.flags & EF_NO_BOUNDARY_TINT));
    }
    G_FowShutdown();
}
#endif
