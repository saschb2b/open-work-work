#ifdef BZ_TESTS
#include "t_utils.h"
#include "games/warcraft-3/common/effect_rotation.h"

TEST(wc3_jass_effect_rotation, setters_continue_and_reach_the_snapshot) {
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local effect e = AddSpecialEffect(\"TestUI\\\\Models\\\\anim_pulse.mdx\", 100., 200.)\n"
        "  call BlzSetSpecialEffectYaw(e, 0.6)\n"
        "  call BlzSetSpecialEffectPitch(e, 0.9)\n"
        "  call BlzSetSpecialEffectRoll(e, 1.3)\n"
        "  call BlzSetSpecialEffectHeight(e, 90.)\n"
        "endfunction\n"));
    M_RunFacings();
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *e = &g_edicts[i];
        if (!e->inuse || !G_UnitHasFlag(e, UNIT_FLAG_SPECIAL_EFFECT)) continue;
        entityState_t state = e->s;
        globals.CustomizeEntity(0, e, &state);
        T_EQ(state.origin.z, 90);
        T_FEQ(state.angle, 1.3f, 0.0001f);
        T_EQ((uint16_t)state.hover_value, 6258);
        T_EQ(state.hover_value >> 16, 9387);
        return;
    }
    T_ASSERT(false);
}

TEST(wc3_jass_effect_rotation, orientation_replaces_all_axes_and_setters_preserve_the_others) {
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local effect a = AddSpecialEffect(\"\", 10., 20.)\n"
        "  local effect b = AddSpecialEffect(\"\", 30., 40.)\n"
        "  call BlzSetSpecialEffectOrientation(a, 0.2, 0.4, 0.6)\n"
        "  call BlzSetSpecialEffectOrientation(a, -1.5707963, 0.9, 1.3)\n"
        "  call BlzSetSpecialEffectPitch(a, 0.)\n"
        "  call BlzSetSpecialEffectRoll(b, 1.3)\n"
        "  call BlzSetSpecialEffectPitch(b, 0.9)\n"
        "  call BlzSetSpecialEffectYaw(b, 0.6)\n"
        "  call BlzSetSpecialEffectYaw(b, 0.6)\n"
        "endfunction\n"));
    M_RunFacings();
    int found = 0;
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *e = &g_edicts[i];
        if (!e->inuse || !G_UnitHasFlag(e, UNIT_FLAG_SPECIAL_EFFECT)) continue;
        entityState_t state = e->s;
        globals.CustomizeEntity(0, e, &state);
        T_FEQ(state.angle, 1.3f, 0.0001f);
        T_EQ(state.hover_value, state.origin.x == 10 ? 49152u : W3_EffectTilt(0.6f, 0.9f));
        found++;
    }
    T_EQ(found, 2);
}
#endif
