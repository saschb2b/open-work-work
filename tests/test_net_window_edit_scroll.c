/* test_net_window_edit_scroll.c — a name wider than the edit box of a window (the save dialog's), as measured in 1.29.2:
 * the text is cut at the box and follows the caret, which comes back in the middle when it leaves (#2938). Both ran on
 * out of sight at the right. */
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"
#include "keys.h"

void test_client_stubs_init(void);
void test_client_stubs_clear_cvars(void);
void Test_WindowChooser(uint32_t id, cstring_t rows, cstring_t fetch);
cstring_t Test_WindowChooserClick(float y);

#define WES_LETTER 0.01f // canvas units; a letter's width here: 19 fit in the box beside the caret
#define WES_LEFT 0.05f // canvas units; the left of Test_WindowChooser's box, which is 0.2 wide

static drawText_t wes_words, wes_caret;

static vec2_t wes_text_size(drawText_t const *dt) { return MAKE(vec2_t, strlen(dt->text) * WES_LETTER, 0.02f); }

static void wes_draw_text(drawText_t const *dt) {
    if (!strcmp(dt->text, "|")) wes_caret = *dt;
    else if (!strncmp(dt->text, "0123", 4)) wes_words = *dt;
}

/* Where the caret and the text's first letter are drawn, in letters from the left of the box. */
static void wes_check(float caret, float left) {
    wes_words = wes_caret = (drawText_t){ 0 };
    CL_WindowDraw();
    T_FEQ((wes_caret.rect.x - WES_LEFT) / WES_LETTER, caret, 0.01f);
    T_FEQ((wes_words.rect.x - WES_LEFT) / WES_LETTER, left, 0.01f);
    T_ASSERT(wes_words.flags & DRAW_CLIP);
    T_FEQ(wes_words.clip.x, WES_LEFT, 0.0001f);
    T_FEQ(wes_words.clip.w, 0.2f, 0.0001f);
}

TEST(net, window_edit_box_shows_the_part_of_a_long_name_around_the_caret) {
    test_client_stubs_init(); CL_WindowClear(); test_client_stubs_clear_cvars();
    refExport_t const saved = re;
    re.GetTextSize = wes_text_size, re.DrawText = wes_draw_text;
    cl.fonts[0] = (font_t *)(uintptr_t)1; /* the chooser's texts name no font, and none draws no caret */
    Test_WindowChooser(75, "alpha\nbeta", "");
    Test_WindowChooserClick(0.17f); /* the caret is in the box */
    T_ASSERT(CL_WindowTextInput("0123456789"));
    wes_check(10.0f, 0.0f);
    T_ASSERT(CL_WindowTextInput("01234567890123456789")); /* 30 letters */
    wes_check(9.5f, 9.5f - 30.0f);
    FOR_LOOP(i, 3) CL_WindowKeyEvent(K_LEFTARROW, 0);
    wes_check(6.5f, 9.5f - 30.0f); /* inside the box the caret walks and the text stays */
    /* The click at 0.15, half the box, falls between the letters drawn there. */
    Test_WindowChooserClick(0.17f);
    wes_check(9.5f, 9.5f - 30.0f);
    CL_WindowKeyEvent(K_HOME, 0);
    wes_check(0.0f, 0.0f);
    re = saved, cl.fonts[0] = NULL;
    CL_WindowClear();
}
