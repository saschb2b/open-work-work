#ifdef BZ_TESTS

#include "t_utils.h"

static char hxt_text[64];
static float hxt_fill;

static void hxt_capture(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type != PF_UIFRAME || !frame || frame->flags.type != FT_SIMPLESTATUSBAR) return;
    strlcpy(hxt_text, frame->tooltip ? frame->tooltip : "", sizeof(hxt_text));
    hxt_fill = frame->value;
}

static void hxt_check(edict_t *hero, uint32_t level_value, uint32_t xp, cstring_t totals, float fill) {
    frameDef_t bar = { .Type = FT_SIMPLESTATUSBAR, .Width = 0.18f, .Height = 0.008f, .Tip = "Other title" };
    hero->unit_state->hero.level = level_value;
    hero->unit_state->hero.xp = xp;
    hxt_text[0] = '\0';
    hxt_fill = -1.0f;
    UI_ResetFrameWriteList();
    UI_TestWriteHeroLevelBar(&bar, hero);
    T_EQ(hxt_text[0], UI_TOOLTIP_NEAR_SOURCE);
    T_STREQ(hxt_text + 1, totals);
    T_FEQ(hxt_fill, fill, 0.001f);
    T_STREQ(bar.Tip, "Other title");
    T_EQ(hero->unit_state->hero.xp, xp);
}

TEST(wc3_hero_xp_tooltip, cumulative_totals_and_level_progress) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    setup_test_world();
    edict_t *hero = alloc_test_unit(FS_SLKKey("Hpal"), 0, 0);

    gi.Write = hxt_capture;
    hxt_check(hero, 3, 500, "500 / 900", 0.0f);
    hxt_check(hero, 3, 700, "700 / 900", 0.5f);
    hxt_check(hero, 10, 5400, "5400 / 5400", 1.0f);
    hxt_check(hero, 10, 6400, "5400 / 5400", 1.0f);
    gi.Write = old_write;
}

#endif
