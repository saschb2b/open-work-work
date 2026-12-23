/* test_menu_edit_scroll.c — a text wider than the main menu's edit box, as measured in 1.29.2 (#2938): it is cut at the
 * box and follows the caret, which comes back in the middle when it leaves. It ran on out of the box, over whatever stood
 * beside it. The boxes of a running game: tests/test_net_window_edit_scroll.c. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "client/keys.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

#define MES_LETTER 0.02f // FDF units; a letter's width here, so that about 18 fit in the LAN browser's name box
#define MES_TEXT "012345678901234567890123456789"

static refExport_t mes_renderer;
static drawText_t mes_words, mes_caret; /* the box's text and its caret as drawn last */
static drawImage_t mes_marked; /* the plate behind the selection */

static vec2_t mes_text_size(drawText_t const *dt) { return MAKE(vec2_t, strlen(dt->text) * MES_LETTER, 0.02f); }
static refExport_t *mes_get_renderer(void) { return &mes_renderer; }

static void mes_draw_text(drawText_t const *dt) {
    if (!strcmp(dt->text, "|")) mes_caret = *dt;
    else if (!strncmp(dt->text, MES_TEXT, 3)) mes_words = *dt;
}

static void mes_draw_image(drawImage_t const *image) { if (image->flags & DRAW_CLIP) mes_marked = *image; }

/* The caret's letter and the text's place, in letters from the left of the box, once the screen is drawn. */
static void mes_check(rect_t const *box, float caret, float left) {
    mes_words = mes_caret = (drawText_t){ 0 };
    test_glue_tick(0);
    UI_DrawFrame(UI_FindFrame("LocalMultiplayerJoin"));
    T_FEQ((mes_caret.rect.x - box->x) / MES_LETTER, caret, 0.01f);
    T_FEQ((mes_words.rect.x - box->x) / MES_LETTER, left, 0.01f);
    T_ASSERT(mes_words.flags & DRAW_CLIP);
    T_FEQ(mes_words.clip.x, box->x, 0.0001f);
    T_FEQ(mes_words.clip.w, box->w, 0.0001f);
}

static void mes_key(int key, uint32_t mods) { M_GetAPI(mi).KeyEvent(key, mods, true, 0); }

TEST(menu_edit_scroll, a_long_text_is_cut_at_the_box_and_follows_the_caret) {
    menuImport_t saved = mi;
    rect_t box;
    test_glue_setup();
    mes_renderer = *mi.GetRenderer(), mi.GetRenderer = mes_get_renderer;
    mes_renderer.GetTextSize = mes_text_size;
    mes_renderer.DrawText = mes_draw_text, mes_renderer.DrawImageEx = mes_draw_image;
    Cmd_ExecuteString("menu_multiplayer");
    test_glue_tick(1000);
    frameDef_t *edit = UI_FindFrame("PlayerNameEditBox");
    T_ASSERT(edit && UI_FrameLaidOutRect(edit, &box));
    edit->Edit.MaxChars = 60;
    box.x += edit->Edit.BorderSize + edit->Edit.TextOffset.x, box.w -= edit->Edit.BorderSize * 2.0f;
    /* What fits beside the caret, and the caret's place once it has left the box. */
    float const wide = (box.w - MES_LETTER) / MES_LETTER, middle = wide * 0.5f;
    T_ASSERT(wide > 12.0f && wide < 29.0f);
    UI_SetEditValue(edit, "");
    UI_SetEditFocus(edit);
    UI_EditTextInput("0123456789");
    mes_check(&box, 10.0f, 0.0f);
    UI_EditTextInput(MES_TEXT + 10); /* typed on past the right edge: 30 letters */
    mes_check(&box, middle, middle - 30.0f);
    FOR_LOOP(i, 3) mes_key(K_LEFTARROW, 0); /* inside the box the caret walks and the text stays */
    mes_check(&box, middle - 3.0f, middle - 30.0f);
    /* A click falls on the letter that is drawn under it. */
    M_GetAPI(mi).KeyEvent(K_END, 0, true, 0);
    UI_EditDragEvent(MENU_MOUSE_MOVE, 0.0f, 0, 0);
    edit->event_handler(edit, MENU_MOUSE_DOWN, box.x + (middle - 5.0f) * MES_LETTER, box.y, 1);
    UI_EditDragEvent(MENU_MOUSE_UP, box.x + (middle - 5.0f) * MES_LETTER, 1, 0);
    mes_check(&box, middle - 5.0f, middle - 30.0f);
    mes_key(K_HOME, 0);
    mes_check(&box, 0.0f, 0.0f);
    /* From the start to the end the selection reaches past the left edge, where the box cuts it like the letters. */
    mes_key(K_END, KEY_MOD_SHIFT);
    mes_marked = (drawImage_t){ 0 };
    mes_check(&box, middle, middle - 30.0f);
    T_FEQ(mes_marked.screen.x, mes_words.rect.x, 0.0001f);
    T_FEQ(mes_marked.screen.w, 30 * MES_LETTER, 0.0001f);
    T_FEQ(mes_marked.clip.x, box.x, 0.0001f);
    /* Without the caret the box shows the start of its text. */
    UI_ClearEditFocus();
    mes_words = (drawText_t){ 0 };
    UI_DrawFrame(UI_FindFrame("LocalMultiplayerJoin"));
    T_FEQ(mes_words.rect.x, box.x, 0.0001f);
    T_ASSERT(mes_words.flags & DRAW_CLIP);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
