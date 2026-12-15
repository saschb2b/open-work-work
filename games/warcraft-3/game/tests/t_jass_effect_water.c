#ifdef BZ_TESTS
#include "t_utils.h"

/* The dry control has the same stored water level as its wet neighbour. The far bank is above water. */
TEST(wc3_jass_effect_water, location_and_point_art_cross_the_shore_at_half_a_tile) {
    setup_test_world();
    float const old = CM_W3WaterHeight();
    CM_W3SetWaterHeight(-0.7f);
    war3mapVertex_t *v = world.map->vertices;
    v[0] = (war3mapVertex_t){ .level = 2, .accurate_height = 8192 - 192 * 4, .waterlevel = 8192 + 96 * 4 };
    v[1] = v[0];
    v[1].water = 1;
    v[2] = v[1];
    v[2].accurate_height = 8192 + 128 * 4;
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local location p = Location(64., 0.)\n"
        "  local effect a = AddSpecialEffect(\"TestUI\\\\Models\\\\anim_pulse.mdx\", 128., 0.)\n"
        "  local effect b = AddSpecialEffectLoc(\"\", p)\n"
        "  call BJassAssert(GetLocationZ(Location(32., 0.)) == -192., \"dry bed\")\n"
        "  call BJassAssert(RAbsBJ(GetLocationZ(p) - 6.4) < 0.001, \"wet midpoint\")\n"
        "  call BJassAssert(GetLocationZ(Location(192., 0.)) == -32., \"raised bank midpoint\")\n"
        "  call BJassAssert(RAbsBJ(BlzGetLocalSpecialEffectZ(a) - 6.4) < 0.001, \"point art\")\n"
        "  call BJassAssert(RAbsBJ(BlzGetLocalSpecialEffectZ(b) - 6.4) < 0.001, \"location art\")\n"
        "  call BlzSetSpecialEffectZ(a, -128.)\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectZ(a) == -128., \"explicit submerged Z\")\n"
        "  call DestroyEffect(a)\n"
        "  call DestroyEffect(b)\n"
        "  call RemoveLocation(p)\n"
        "endfunction\n"));
    T_EQ(CM_GetHeightAtPoint(128, 0), -192);
    v[1].waterlevel += 64 * 4;
    vec2_t const mid = { 64, 0 };
    T_FEQ(CM_W3LocationHeight(&mid), 70.4f, 0.001f);
    CM_W3SetWaterHeight(old);
}
#endif
