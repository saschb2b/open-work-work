#ifdef BZ_TESTS
/* t_ghost_draw.c — the units 1.29.2 adds onto the scene (#2177, #2215): a dissipating Hero's spirit and an ethereal
 * unit (Spirit Walker's form, a Banished one) reach every viewer with EF_ADDITIVE, a plain living unit without it. */
#include "test.h"
#include "t_utils.h"
#include "../units/ghost_draw.h"

#define GD_OSPM MAKEFOURCC('o','s','p','m') // Spirit Walker's ethereal form, ethereal by unit type
#define GD_HPAL MAKEFOURCC('H','p','a','l') // a Hero, to dissipate

static bool gd_additive(edict_t const *ent) {
    entityState_t state = ent->s;
    game.clients[0].ps.number = 0;
    globals.CustomizeEntity(0, ent, &state);
    return state.flags & EF_ADDITIVE;
}

static edict_t *gd_unit(uint32_t class_id) {
    edict_t *unit;
    reset_entities(), setup_test_world(), level.time = 1000;
    unit = alloc_test_unit(class_id, 0, 0);
    unit->s.player = 0, unit->svflags |= SVF_MONSTER;
    G_InitUnitState(unit);
    return unit;
}

TEST(wc3_ghost_draw, banish_and_spirit_form_draw_additive_a_plain_unit_does_not) {
    edict_t *unit = gd_unit(MAKEFOURCC('h','f','o','o'));
    T_ASSERT(!gd_additive(unit));
    T_NOT_NULL(unit_applystatus(unit, &MAKE(status_application_t, .buff = "BHbn", .level = 1, .duration = 5.0f)));
    T_ASSERT(gd_additive(unit));
    T_ASSERT(gd_additive(gd_unit(GD_OSPM)));
}

TEST(wc3_ghost_draw, a_dissipating_hero_draws_additive) {
    edict_t *hero = gd_unit(GD_HPAL);
    game.constants.dissipateTime = 1.0f;
    T_ASSERT(!gd_additive(hero));
    hero->health.value = 0.0f, hero->svflags |= SVF_DEADMONSTER, hero->think = monster_think;
    unit_begin_decay(hero);
    T_ASSERT(G_UnitIsDissipating(hero));
    T_ASSERT(gd_additive(hero));
}
#endif
