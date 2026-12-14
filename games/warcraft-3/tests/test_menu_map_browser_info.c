/* test_menu_map_browser_info.c — the online map browser's info pane for a map not on disk (docs/map-browser.md):
 * its description is Battle.net's TEXTAREA, wrapped in whole lines inside the panel, read from its top and scrolled
 * by the wheel, and the preview's box says whether the picture is on its way or there is none. The description was
 * a TEXT 0.17 high that ran past the panel's bottom, and the box stayed empty either way. The renderer here measures
 * a text as its line count times the line advance it is given, so the scroll range is exact. */
#include <math.h>
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

#define MBI_LINES 12 // lines of the long description; more than the box shows

static refExport_t mbi_renderer, *mbi_base;
static menuMapSiteRow_t mbi_rows[2];
static uint32_t mbi_serial = 1;

static uint32_t mbi_lines(cstring_t text) {
    uint32_t n = 1;
    for (cstring_t p = text; p && *p; p++) n += *p == '\n';
    return n;
}

static vec2_t mbi_text_size(drawText_t const *dt) {
    if (dt->lineAdvance > 0.0f && dt->text && *dt->text) return MAKE(vec2_t, dt->textWidth, mbi_lines(dt->text) * dt->lineAdvance);
    return mbi_base->GetTextSize(dt);
}

static refExport_t *mbi_get_renderer(void) { return &mbi_renderer; }

static void mbi_status(menuMapSite_t *out) {
    *out = (menuMapSite_t){ .serial = mbi_serial, .count = 2, .page = 1, .pages = 1, .available = true };
}

static bool mbi_row(uint32_t index, menuMapSiteRow_t *out) {
    if (index >= 2) return false;
    *out = mbi_rows[index];
    return true;
}

/* Wheel ticks over a frame's middle, through the menu's own mouse dispatch. */
static void mbi_wheel(frameDef_t const *frame, int ticks) {
    rect_t box, scene = mbi_renderer.GetUISceneRect();
    size2_t const win = mbi_renderer.GetWindowSize();
    T_ASSERT(UI_FrameLaidOutRect(frame, &box));
    M_MouseEvent(MENU_MOUSE_SCROLL, (int)((box.x + box.w * 0.5f - scene.x) / scene.w * win.width),
                 (int)((box.y + box.h * 0.5f - scene.y) / scene.h * win.height), MENU_MOUSE_PARAM(0, ticks), 0);
}

static void mbi_draw(void) { UI_DrawFrame(UI_FindFrame("MapBrowser")); }

TEST(menu_map_browser_info, description_scrolls_inside_the_panel_and_the_preview_box_says_why_it_is_empty) {
    menuImport_t saved = mi;
    frameDef_t *desc, *bar, *note;
    rect_t box;
    char *text = mbi_rows[0].desc;

    test_glue_setup();
    mbi_base = mi.GetRenderer();
    mbi_renderer = *mbi_base;
    mbi_renderer.GetTextSize = mbi_text_size;
    mi.GetRenderer = mbi_get_renderer;
    mi.MapSiteStatus = mbi_status;
    mi.MapSiteRow = mbi_row;
    mbi_rows[0] = (menuMapSiteRow_t){ .id = 7, .players = 12, .detailed = true };
    snprintf(mbi_rows[0].name, sizeof(mbi_rows[0].name), "Footmen Frenzy: Ancient Shire 7.60");
    FOR_LOOP(i, MBI_LINES) text += sprintf(text, i ? "\nLine %02u" : "Line %02u", (unsigned)i);
    mbi_rows[1] = (menuMapSiteRow_t){ .id = 8, .players = 4, .detailed = true, .no_preview = true, .desc = "Short." };
    snprintf(mbi_rows[1].name, sizeof(mbi_rows[1].name), "Lost Temple");
    mbi_serial++;
    Cmd_ExecuteString("menu_map_browser");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &mapBrowserScreen);
    desc = UI_FindFrame("MapBrowserDesc"), note = UI_FindFrame("MapBrowserPreviewNote");
    T_NOT_NULL(desc); T_NOT_NULL(note);
    if (!desc || !note) goto done;
    bar = UI_FindFrameNear(desc, desc->TextArea.ScrollBar);
    T_NOT_NULL(bar);
    if (!bar) goto done;
    mbi_draw();

    /* The whole description, in whole lines of the pane's small text, inside the panel; its first line on top. */
    T_EQ(desc->Type, FT_TEXTAREA);
    T_STREQ(desc->Text, mbi_rows[0].desc);
    float const step = desc->TextArea.LineHeight + desc->TextArea.LineGap, shown = roundf(desc->Height / step);
    T_FEQ(desc->Height, shown * step, 0.0001f);
    T_ASSERT(shown >= 4.0f && shown < MBI_LINES);
    T_ASSERT(desc->Height <= 0.072f);
    T_ASSERT(UI_FrameLaidOutRect(desc, &box));
    T_FEQ(bar->Slider.MaxValue, MBI_LINES - shown, 0.001f);
    T_FEQ(bar->Slider.InitialValue, bar->Slider.MaxValue, 0.001f); /* a vertical slider's maximum is its top */

    /* The wheel down over the text shows later lines, up returns to the top. */
    mbi_wheel(desc, -2);
    T_FEQ(bar->Slider.InitialValue, bar->Slider.MaxValue - 2.0f, 0.001f);
    mbi_wheel(desc, 5);
    T_FEQ(bar->Slider.InitialValue, bar->Slider.MaxValue, 0.001f);

    /* No picture yet: the box says it is on its way; the next map has none, and shows its own short text on top. */
    T_STREQ(note->Text, "Loading preview...");
    Cmd_ExecuteString("menu_mapsite_select 1");
    T_STREQ(note->Text, "No preview");
    T_STREQ(desc->Text, "Short.");
    T_ASSERT(bar->Slider.MaxValue <= bar->Slider.MinValue); /* nothing to scroll */

done:
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
