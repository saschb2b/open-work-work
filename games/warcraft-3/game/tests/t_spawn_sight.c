#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

/* spawn-sight.j (#1136). A new unit reveals the ground in the creating callback. The next
 * fog pass replaces that sight after a move, even for an ally receiving shared vision. */
TEST(wc3_spawn_sight, create_unit_reveals_its_position_before_the_next_fog_pass) {
    reset_entities();
    setup_test_world();
    slkTestData_t *old = G_SetSLKRows("UnitBalance", parse_slk_string(
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"HP\"\nC;Y1;X3;K\"sight\"\nC;Y1;X4;K\"nsight\"\n"
        "C;Y2;X1;K\"hpea\"\nC;Y2;X2;K220\nC;Y2;X3;K512\nC;Y2;X4;K512\nE\n"));
    G_FowInit();
    FOR_LOOP(i, 3) G_FowConnectPlayer(i);
    uint32_t const saved = level.alliances[0][2];
    level.alliances[0][2] |= 1u << ALLIANCE_SHARED_VISION;
    vec2_t const start = { 128, 128 }, near = { 256, 128 }, far = { 896, 896 };
    T_EQ(G_FowPointState(0, &start), WC3_FOG_STATE_MASKED);
    edict_t *unit = unit_create(0, MAKEFOURCC('h','p','e','a'), &start, 0);
    T_NOT_NULL(unit);
    T_FEQ(unit->runtime.sight_radius.day, 512.0f, 0.01f);
    T_EQ(G_FowPointState(0, &start), WC3_FOG_STATE_VISIBLE);
    T_EQ(G_FowPointState(0, &near), WC3_FOG_STATE_VISIBLE);
    T_EQ(G_FowPointState(0, &far), WC3_FOG_STATE_MASKED);
    T_EQ(G_FowPointState(1, &start), WC3_FOG_STATE_MASKED);
    T_EQ(G_FowPointState(2, &start), WC3_FOG_STATE_VISIBLE);
    unit->s.origin2 = far;
    T_EQ(G_FowPointState(0, &far), WC3_FOG_STATE_MASKED);
    G_FowUpdate();
    T_EQ(G_FowPointState(0, &start), WC3_FOG_STATE_FOGGED);
    T_EQ(G_FowPointState(2, &start), WC3_FOG_STATE_FOGGED);
    T_EQ(G_FowPointState(0, &far), WC3_FOG_STATE_VISIBLE);
    level.alliances[0][2] = saved;
    G_FowShutdown();
    reset_entities();
    free_slk_rows(G_SetSLKRows("UnitBalance", old));
}
#endif
