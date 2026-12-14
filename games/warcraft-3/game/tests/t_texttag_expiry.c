#ifdef BZ_TESTS
/*
 * t_texttag_expiry.c - a text tag that is not permanent ends when its age reaches its lifespan, and its slot of the
 * 100 is free again. The leak tutorial custom maps learnt from ("Triggers - Memory Leaks and Custom Scripts") calls
 * SetTextTagPermanent(false) with SetTextTagLifespan as clean as DestroyTextTag; damage and bounty texts rely on it.
 * The client faded such a tag, but the game kept its slot, so the 101st CreateTextTag of a game ended its thread
 * with "texttag registry is full". docs/games/warcraft-3/multiboard-and-texttag.md#text-tag-lifetime.
 */
#include "test.h"
#include "../g_local.h"
#include "t_utils.h"

#define TTE_FRAMES_PER_S 10 // frames; FRAMETIME is 100 ms

/* The game's own frame, as the server runs it. */
static void tte_frames(uint32_t count) {
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, count) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

static uint32_t tte_live(void) {
    uint32_t n = 0;
    FOR_LOOP(i, MAX_TEXTTAGS) n += level.texttags[i].inuse;
    return n;
}

/* A damage-text system floating one tag every 0.1 s, each living 2 s, plays for 30 s (300 tags) without an error,
 * with never more than its 2 s worth alive. */
TEST(wc3_texttag_expiry, floating_text_stream_reuses_expired_slots) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer udg_made = 0\n"
        "endglobals\n"
        "function Float takes nothing returns nothing\n"
        "  local texttag t = CreateTextTag()\n"
        "  call SetTextTagText(t, \"+15\", 0.023)\n"
        "  call SetTextTagPos(t, 0.0, 0.0, 0.0)\n"
        "  call SetTextTagVelocity(t, 0.0, 0.04)\n"
        "  call SetTextTagPermanent(t, false)\n"
        "  call SetTextTagLifespan(t, 2.0)\n"
        "  call SetTextTagFadepoint(t, 1.0)\n"
        "  if t != null then\n"
        "    set udg_made = udg_made + 1\n"
        "  endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call TimerStart(CreateTimer(), 0.1, true, function Float)\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "  call BJassAssert(udg_made >= 290, \"a floating text every 0.1 s for 30 s\")\n"
        "endfunction\n"));
    tte_frames(30 * TTE_FRAMES_PER_S);
    T_ASSERT(!jass_rterror_pending(level.vm));
    jass_callbyname(level.vm, "Check", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_ASSERT(tte_live() <= 22);
}

/* The tag lives its lifespan and no longer; a permanent tag with a lifespan, and the default (permanent) tag, stay
 * until DestroyTextTag. SetTextTagAge counts towards the lifespan. */
TEST(wc3_texttag_expiry, only_a_tag_that_is_not_permanent_expires) {
    texttag_t *brief, *aged, *kept, *plain;

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  texttag udg_brief = null\n"
        "  texttag udg_aged = null\n"
        "  texttag udg_kept = null\n"
        "  texttag udg_plain = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set udg_brief = CreateTextTag()\n"
        "  call SetTextTagPermanent(udg_brief, false)\n"
        "  call SetTextTagLifespan(udg_brief, 1.0)\n"
        "  set udg_aged = CreateTextTag()\n"
        "  call SetTextTagPermanent(udg_aged, false)\n"
        "  call SetTextTagLifespan(udg_aged, 1.0)\n"
        "  call SetTextTagAge(udg_aged, 0.5)\n"
        "  set udg_kept = CreateTextTag()\n"
        "  call SetTextTagLifespan(udg_kept, 1.0)\n"
        "  set udg_plain = CreateTextTag()\n"
        "endfunction\n"));
    brief = &level.texttags[0], aged = &level.texttags[1], kept = &level.texttags[2], plain = &level.texttags[3];
    T_ASSERT(brief->inuse && aged->inuse && kept->inuse && plain->inuse);
    tte_frames(4);
    T_ASSERT(brief->inuse && aged->inuse);
    tte_frames(2);
    T_ASSERT(brief->inuse);
    T_ASSERT(!aged->inuse);
    tte_frames(5);
    T_ASSERT(!brief->inuse);
    tte_frames(5 * TTE_FRAMES_PER_S);
    T_ASSERT(kept->inuse && plain->inuse);
}

/* With all 100 taken, 1.29.2's CreateTextTag returns null and the script goes on (measured: tags 100 to 104 null,
 * no error); destroying one gives its slot to the next create. */
TEST(wc3_texttag_expiry, full_pool_returns_null_and_the_script_runs_on) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer udg_made = 0\n"
        "  integer udg_null = 0\n"
        "  boolean udg_after = false\n"
        "  texttag udg_first = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  local texttag t\n"
        "  loop\n"
        "    exitwhen i >= 104\n"
        "    set t = CreateTextTag()\n"
        "    if t == null then\n"
        "      set udg_null = udg_null + 1\n"
        "    else\n"
        "      set udg_made = udg_made + 1\n"
        "    endif\n"
        "    if i == 0 then\n"
        "      set udg_first = t\n"
        "    endif\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  set udg_after = true\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "  call BJassAssert(udg_after, \"the thread ran past the full pool\")\n"
        "  call BJassAssert(udg_made == 100 and udg_null == 4, \"100 tags, then null\")\n"
        "  call DestroyTextTag(udg_first)\n"
        "  call BJassAssert(CreateTextTag() != null, \"a destroyed tag frees its slot\")\n"
        "  call BJassAssert(CreateTextTag() == null, \"and only that one\")\n"
        "endfunction\n"));
    T_ASSERT(!jass_rterror_pending(level.vm));
    jass_callbyname(level.vm, "Check", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(tte_live(), MAX_TEXTTAGS);
}
#endif
