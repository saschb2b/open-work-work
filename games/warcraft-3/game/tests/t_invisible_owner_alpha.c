#ifdef BZ_TESTS
/* The body of a friendly invisible unit matches a 128/255 vertex-alpha control in 1.29.2 (#2335), also when a script
 * gave it another alpha (tint-order.j, #2989: 64 and 0 both show at half). */
#include "test.h"
#include "t_utils.h"

TEST(wc3_invisible_owner_alpha, permanent_invisibility_is_half_whatever_the_script_set) {
    uint8_t bytes[128];
    uint16_t header, count, number;
    color32_t tint;

    reset_entities();
    setup_test_world();
    memset(level.weather_effects, 0, sizeof(level.weather_effects));
    memset(level.lightning_effects, 0, sizeof(level.lightning_effects));
    edict_t *view = &g_edicts[0];
    view->client = &game.clients[0];
    view->client->ps.number = 0;
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','r','i','f'), 0, 0);
    unit->s.player = 0;
    unit->svflags |= SVF_MONSTER;
    G_InitUnitState(unit);
    /* A Rifleman after Apiv's transition elapsed, as in the paired visibility frames. */
    unit->runtime.flags |= UNIT_BALANCE_PERMANENT_INVISIBLE;
    T_ASSERT(S_UnitHasInvisibilityState(unit));

    G_SetUnitFlag(unit, UNIT_FLAG_VERTEX_COLOR_SET, true);
    unit->vertex_color = MAKE(color32_t, 210, 180, 150, 255);
    uint8_t const authored_alphas[] = { 255, 201 };
    uint8_t const owner_alphas[] = { 128, 128 };
    FOR_LOOP(i, sizeof(authored_alphas)) {
        unit->vertex_color.a = authored_alphas[i];
        uint32_t size = G_WriteClientDatagram(view, bytes, sizeof(bytes));
        T_ASSERT(size >= sizeof(header) + sizeof(count) + sizeof(number) + sizeof(tint));
        memcpy(&header, bytes, sizeof(header));
        T_ASSERT(header & BZ_GAME_DATAGRAM_ENTITY_TINTS);
        memcpy(&count, bytes + sizeof(header), sizeof(count));
        T_EQ(count, 1);
        memcpy(&number, bytes + sizeof(header) + sizeof(count), sizeof(number));
        T_EQ(number, unit->s.number);
        memcpy(&tint, bytes + sizeof(header) + sizeof(count) + sizeof(number), sizeof(tint));
        T_EQ(tint.r, 210);
        T_EQ(tint.g, 180);
        T_EQ(tint.b, 150);
        T_EQ(tint.a, owner_alphas[i]);
        T_EQ(unit->vertex_color.a, authored_alphas[i]);
    }
}
#endif
