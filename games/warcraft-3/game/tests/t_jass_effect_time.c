#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_effect_time, seek_frozen_birth_relative_to_sequence_start) {
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local effect e = AddSpecialEffect(\"TestUI\\\\Models\\\\anim_pulse.mdx\", 100., 200.)\n"
        "  call BlzSetSpecialEffectTimeScale(e, 0.)\n"
        "  call BlzSetSpecialEffectTime(e, 0.125)\n"
        "  call BlzSetSpecialEffectTime(e, 0.4)\n"
        "  call BlzSetSpecialEffectHeight(e, 90.)\n"
        "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *e = &g_edicts[i];
        if (!e->inuse || !G_UnitHasFlag(e, UNIT_FLAG_SPECIAL_EFFECT)) continue;
        T_ASSERT(e->animation && e->animation->interval[0] > 0);
        if (!e->animation) return;
        T_EQ(e->s.origin.z, 90);
        T_EQ(e->s.frame, e->animation->interval[0] + 400);
        G_RunEntities();
        T_EQ(e->s.frame, e->animation->interval[0] + 400);
        return;
    }
    T_ASSERT(false);
}
#endif
