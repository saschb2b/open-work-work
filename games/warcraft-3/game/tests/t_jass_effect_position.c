#ifdef BZ_TESTS
#include "t_utils.h"

static void jass_effect_position_setup(void) {
    setup_test_world();
    war3mapVertex_t *vertices = world.map->vertices;
    vertices[world.map->width] = vertices[world.map->width + 1] =
        (war3mapVertex_t){ .accurate_height = 8190, .level = 3 };
}

TEST(wc3_jass_effect_position, height_sets_absolute_z) {
    jass_effect_position_setup();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local effect e = AddSpecialEffect(\"TestUI\\\\Models\\\\anim_pulse.mdx\", 77.0, 128.0)\n"
        "  call BJassAssert(e != null, \"effect was created\")\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectZ(e) == 127.5, \"creation keeps the loaded ground height\")\n"
        "  call BlzSetSpecialEffectPosition(e, 80.0, 128.0, 30.0)\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectZ(e) == 30.0, \"full position uses world Z\")\n"
        "  call BlzSetSpecialEffectHeight(e, 90.0)\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectZ(e) == 90.0, \"height uses absolute Z above world zero\")\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectX(e) == 80.0 and BlzGetLocalSpecialEffectY(e) == 128.0, \"height preserves XY\")\n"
        "  call DestroyEffect(e)\n"
        "endfunction\n"));
}

TEST(wc3_jass_effect_position, position_loc_moves_xy_and_restores_creation_z) {
    jass_effect_position_setup();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local effect e = AddSpecialEffect(\"TestUI\\\\Models\\\\anim_pulse.mdx\", 512.0, 512.0)\n"
        "  local location dest = Location(77.0, 128.0)\n"
        "  local real start = BlzGetLocalSpecialEffectZ(e)\n"
        "  call BJassAssert(e != null, \"effect was created\")\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectZ(e) != 127.5, \"source and destination have different ground\")\n"
        "  call BlzSetSpecialEffectPosition(e, 512.0, 512.0, 30.0)\n"
        "  call BlzSetSpecialEffectPositionLoc(e, dest)\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectX(e) == 77.0 and BlzGetLocalSpecialEffectY(e) == 128.0, \"destination XY\")\n"
        "  call BJassAssert(BlzGetLocalSpecialEffectZ(e) == start, \"location restores creation height\")\n"
        "  call BJassAssert(GetLocationZ(dest) == 127.5, \"setter preserves the input location\")\n"
        "  call RemoveLocation(dest)\n"
        "  call DestroyEffect(e)\n"
        "endfunction\n"));
}
#endif
