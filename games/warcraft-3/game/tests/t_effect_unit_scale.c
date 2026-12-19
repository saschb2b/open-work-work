#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "games/warcraft-3/common/build_grid.h"

/* Issue #3109: art on a scaled unit kept its own size. 1.29.2 draws it at the unit's live scale
 * (input-effect-scale.j), at the origin and at every named socket. */
#define EUS_MODEL "TestUI\\Models\\anim_projectile.mdx" // fixture with a Death sequence, so destroyed art still draws

static edict_t *eus_unit(float scale) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    unit->svflags |= SVF_MONSTER;
    unit->s.scale = scale;
    return unit;
}

static float eus_drawn_scale(edict_t const *effect) {
    entityState_t state = effect->s;
    globals.CustomizeEntity(0, effect, &state);
    return state.scale;
}

TEST(wc3_effect_unit_scale, attached_art_follows_the_units_live_scale) {
    static cstring_t const sockets[] = { "origin", "overhead", "hand,left", "weapon" };
    FOR_LOOP(i, sizeof(sockets) / sizeof(sockets[0])) {
        edict_t *unit = eus_unit(2.0f);
        edict_t *art = G_SpawnModelEffect(EUS_MODEL, NULL, unit, sockets[i], false);
        T_NOT_NULL(art);
        if (!art) return;
        T_FEQ(eus_drawn_scale(art), 2.0f, 0.001f);
        unit->s.scale = 0.5f;
        T_FEQ(eus_drawn_scale(art), 0.5f, 0.001f);
        unit->s.scale = 1.0f;
        T_FEQ(eus_drawn_scale(art), 1.0f, 0.001f);
    }
}

/* BlzSetSpecialEffectScale(art, 3) changed nothing on a unit in 1.29.2, at once or a second later (stage s7). */
TEST(wc3_effect_unit_scale, the_arts_own_scale_does_not_count_on_a_unit) {
    edict_t *unit = eus_unit(2.0f);
    edict_t *art = G_SpawnModelEffect(EUS_MODEL, NULL, unit, "origin", false);
    T_NOT_NULL(art);
    if (!art) return;
    art->s.scale = 3.0f;
    T_FEQ(eus_drawn_scale(art), 2.0f, 0.001f);
}

/* The client draws a Footman (collision 31, an even footprint) half a cell south-west of its point and its art stood
 * on the point itself. An Archer (32, odd), a flyer and a building stand on theirs, and so does their art. */
TEST(wc3_effect_unit_scale, origin_art_stands_where_the_client_draws_the_unit) {
    struct { float collision, height; uint32_t flags; float shift; } const cases[] = {
        { 31, 0, EF_UNIT | EF_GROUND_CONFORM, WC3_BUILD_CELL * 0.5f },
        { 32, 0, EF_UNIT | EF_GROUND_CONFORM, 0 },
        { 31, 240, EF_UNIT | EF_GROUND_CONFORM, 0 },
        { 31, 0, EF_UNIT | EF_GROUND_CONFORM | EF_BUILDING, 0 },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(cases[0])) {
        edict_t *unit = eus_unit(1.0f);
        edict_t *art = G_SpawnModelEffect(EUS_MODEL, NULL, unit, "origin", false);
        T_NOT_NULL(art);
        if (!art) return;
        unit->s.collision = cases[i].collision;
        unit->s.ground_offset = cases[i].height;
        unit->s.flags = cases[i].flags;
        entityState_t state = art->s;
        globals.CustomizeEntity(0, art, &state);
        T_FEQ(state.origin.x, unit->s.origin.x - cases[i].shift, 0.001f);
        T_FEQ(state.origin.y, unit->s.origin.y - cases[i].shift, 0.001f);
        T_FEQ(art->s.origin.x, unit->s.origin.x, 0.001f); /* the script's BlzGetLocalSpecialEffectX */
        G_DestroyEffect(art);
        state = art->s;
        globals.CustomizeEntity(0, art, &state);
        T_FEQ(state.origin.x, unit->s.origin.x - cases[i].shift, 0.001f);
    }
}

TEST(wc3_effect_unit_scale, destroyed_art_keeps_the_size_it_had) {
    edict_t *unit = eus_unit(2.0f);
    edict_t *art = G_SpawnModelEffect(EUS_MODEL, NULL, unit, "origin", false);
    T_NOT_NULL(art);
    if (!art) return;
    G_DestroyEffect(art);
    T_ASSERT(art->inuse && !art->goalentity);
    T_FEQ(eus_drawn_scale(art), 2.0f, 0.001f);
}

TEST(wc3_effect_unit_scale, point_art_keeps_its_own_scale) {
    vec2_t const point = { 64, 64 };
    eus_unit(2.0f);
    edict_t *art = G_SpawnModelEffect(EUS_MODEL, &point, NULL, NULL, false);
    T_NOT_NULL(art);
    if (!art) return;
    T_FEQ(eus_drawn_scale(art), 1.0f, 0.001f);
    art->s.scale = 3.0f;
    T_FEQ(eus_drawn_scale(art), 3.0f, 0.001f);
}

#endif
