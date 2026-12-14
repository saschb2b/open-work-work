#ifdef BZ_TESTS
/* t_shadow_fade.c — whose shadow fades with the unit (#2278): 1.29.2 lightens an invisible unit's ground shadow for
 * its owner as it fades the body, but leaves the shadow of a unit made translucent by SetUnitVertexColor alone
 * (tools/parity/probes/shadow-fade.j). The game marks the first with EF_FADE_SHADOW in that recipient's snapshot. */
#include "test.h"
#include "t_utils.h"

/* EF_FADE_SHADOW in `player`'s copy of the unit's state. */
static bool sf_fades(edict_t const *ent, uint32_t player) {
    entityState_t state = ent->s;
    game.clients[player].ps.number = player;
    globals.CustomizeEntity(player, ent, &state);
    return state.flags & EF_FADE_SHADOW;
}

TEST(wc3_shadow_fade, the_owner_sees_an_invisible_units_shadow_fade_an_enemy_and_a_tint_do_not) {
    abilityitem_t item = S_AbilityItem(MAKEFOURCC('A','g','h','o'));
    abilityCall_t call = MAKE(abilityCall_t, .item = &item);
    edict_t *unit;
    reset_entities(), setup_test_world(), level.time = 1000;
    unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    unit->s.player = 0, unit->svflags |= SVF_MONSTER;
    G_InitUnitState(unit);
    unit->vertex_color = MAKE(color32_t, 255, 255, 255, 0);
    G_SetUnitFlag(unit, UNIT_FLAG_VERTEX_COLOR_SET, true);
    T_ASSERT(!sf_fades(unit, 0));
    T_ASSERT(S_AbilityMessage(unit, A_UNIT_INIT, &call));
    T_ASSERT(sf_fades(unit, 0));
    T_ASSERT(!sf_fades(unit, 1));
}
#endif
