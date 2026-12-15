#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_texttag_suspend, holds_age_through_hide_and_reload_then_resumes) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  texttag held = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set held = CreateTextTag()\n"
        "  call SetTextTagVelocity(held, 0.075, 0.)\n"
        "  call SetTextTagLifespan(held, 1.)\n"
        "  call SetTextTagPermanent(held, false)\n"
        "  call SetTextTagAge(held, 0.65)\n"
        "  call SetTextTagSuspended(held, true)\n"
        "  call SetTextTagVisibility(held, false)\n"
        "endfunction\n"
        "function ResumeTag takes nothing returns nothing\n"
        "  call SetTextTagVisibility(held, true)\n"
        "  call SetTextTagSuspended(held, false)\n"
        "endfunction\n"));
    if (jass_rterror_pending(level.vm)) return;
    level.started = level.scriptsStarted = true;
    texttag_t *tag = level.texttags;
    T_ASSERT(!G_IsTextTagVisible(tag, NULL));
    cstring_t file = Test_TempPath("held-tag.bin");
    T_ASSERT(WriteGame(file));
    G_FreeTextTag(tag);
    T_ASSERT(ReadGame(file));
    remove(file);
    FOR_LOOP(i, 12) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
    T_ASSERT(tag->inuse);
    T_FEQ(tag->age, 0.65f, 0.001f);
    T_FEQ(tag->xvel, 0.075f, 0.001f);
    jass_callbyname(level.vm, "ResumeTag", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_ASSERT(G_IsTextTagVisible(tag, NULL));
    FOR_LOOP(i, 4) {
        level.time += FRAMETIME;
        globals.RunFrame();
        T_EQ(tag->inuse, i < 3);
    }
}
#endif
