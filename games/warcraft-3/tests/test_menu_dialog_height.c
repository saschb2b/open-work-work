/* test_menu_dialog_height.c — the menu's message box is as tall as what it says (menu_dialog.c, issue #3428).
 *
 * 1.29.2 gives the box its text's height and 0.133375 more, and never less than 0.1613 (docs/architecture/ui-system.md,
 * "Glue message box"). Ours kept the FDF's one height, so a long reason ran under the OK button. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

static refExport_t mdh_renderer; /* the fixture's, with a measure that knows lines */
static refExport_t *mdh_get_renderer(void) { return &mdh_renderer; }

/* Twenty letters to a wrapped line, and a line box 1.215 times the 0.013 font, as the game's own font has it. */
static vec2_t mdh_text_size(drawText_t const *text) {
    uint32_t lines = 1, letters = 0, longest = 0;

    for (cstring_t p = text->text; *p; p++) {
        bool const full = (text->flags & DRAW_WORD_WRAP) && letters == 20;
        if (*p == '\n' || full) lines++, letters = 0;
        if (*p != '\n') letters++;
        longest = MAX(longest, letters);
    }
    return MAKE(vec2_t, longest * 0.012f, lines * 0.013f * 1.215f * (text->lineHeight > 0 ? text->lineHeight : 1));
}

static cstring_t mdh_reason;
static cstring_t mdh_cvar_string(cstring_t name, cstring_t fallback) {
    return strcmp(name, "cl_reject_reason") ? fallback : mdh_reason;
}
static void mdh_cvar_set(cstring_t name, cstring_t value) { (void)name; (void)value; }

/* The laid-out box of the main menu that says why a game ended. */
static rect_t mdh_box(cstring_t reason) {
    rect_t box = { 0 };

    mdh_reason = reason;
    Cmd_ExecuteString("menu_disconnected");
    test_glue_tick(16);
    T_STREQ(UI_FindChildFrame(UI_FindFrame("DialogWar3"), "DialogText")->Text, reason);
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("DialogWar3"), &box));
    return box;
}

TEST(menu_dialog_height, the_box_is_as_tall_as_what_it_says) {
    menuImport_t saved = mi;
    test_glue_setup();
    mdh_renderer = *mi.GetRenderer(), mdh_renderer.GetTextSize = mdh_text_size;
    mi.GetRenderer = mdh_get_renderer, mi.Cvar_String = mdh_cvar_string, mi.Cvar_Set = mdh_cvar_set;
    Cmd_ExecuteString("menu_main");
    test_glue_tick(667);
    test_glue_tick(1000);

    T_FEQ(mdh_box("Short.").h, 0.1613f, 0.00001f);
    T_FEQ(mdh_box("One line.\nTwo lines.").h, 0.1613f, 0.00001f); /* 0.026 and 0.133375 are less */
    T_FEQ(mdh_box("One line.\n\nThree lines.").h, 3 * 0.013f + 0.133375f, 0.00001f);
    rect_t const box = mdh_box("The first line, which wraps.\n\nThe fourth line, which wraps too."); /* 2 + 1 + 2 lines */
    T_FEQ(box.h, 5 * 0.013f + 0.133375f, 0.00001f);
    T_FEQ(box.y + box.h / 2, 0.3f, 0.00001f); /* it grows both ways: the box stays in the middle */
    T_FEQ(mdh_box("Short.").h, 0.1613f, 0.00001f); /* and the next one is small again */
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
