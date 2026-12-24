/*
 * test_hud_multiboard.c — where the multiboard lands on screen. The game authors the layer through the real HUD path
 * (UI_WriteMultiboard on the fixture MultiBoard.fdf) and the server's write hook; the client parses it and lays it out
 * on 4:3 and 16:9 canvases (docs/games/warcraft-3/multiboard-and-texttag.md#hud).
 */
#include "client/client.h"
#include "server/server.h"
#include "shared/test.h"

void CL_ParseLayout(sizeBuf_t *msg);
bool G_TestAuthorMultiboard(uint32_t cols, bool minimized, bool modern, uint32_t numbers[6]);

/* Frames G_TestAuthorMultiboard reports, in its order. */
typedef enum { MB_CORNER, MB_ROOT, MB_BUTTON, MB_STRIP, MB_TITLE, MB_BODY, MB_FRAMES } multiboardTestFrame_t;

#define MB_TOP 0.0233f        // FDF units; HUD_MULTIBOARD_TOP_Y, just below the 0.0218-tall resource bar
#define MB_SQUARE 0.026f      // FDF units; the fixture's Multiboard/minimize button square (retail 0.024)
#define MB_OVERLAP 0.0061f    // FDF units; the fixture's strip and body overlap into the button (retail 0.0057)
#define MB_TITLE_PAD 0.015f   // FDF units; each side of a title that is wider than the cells (#2987)
#define MB_CELL 0.05f         // FDF units; MultiboardSetItemWidth 0.05, which 1.29.2 draws as FDF units unscaled
#define MB_COLUMN 0.052f      // FDF units; what the strip takes for such a cell of row 0
#define MB_INSET 0.0125f      // FDF units; the first cell from the body's left edge (#531, #2987)
#define MB_ROW 0.013f         // FDF units; a cell row, Warcraft III.exe 1.29.2's list (#515), whatever the title font
#define MB_PITCH 0.014f       // FDF units; a row and the 0.001 gap below it
#define MB_LIST_TOP 0.001f    // FDF units; the list's top inset inside MultiboardListContainer
#define MB_BODY_PAD 0.012f    // FDF units; the body's height beyond its rows: the 0.001 list top inset and 0.011
#define MB_LIST_Y 0.0052f     // FDF units; the fixture's MultiboardListContainer top offset (retail 0.0048)
#define MB_TEXT_W 0.005f      // UI units per byte; the stub text measure below
#define MB_EPS 0.0005f        // UI units; float tolerance for anchors summed through several frames
#define MB_LAYER LAYER_GAME_3 // WC3_LAYER_MULTIBOARD in game/g_local.h, which engine code does not include

static size2_t mb_window;
static size2_t mb_window_size(void) { return mb_window; }
static void mb_set_scene(rect_t const *scene) { (void)scene; }
/* The headless binary has no renderer; text measures MB_TEXT_W per byte so the title's width is known. */
static vec2_t mb_text_size(drawText_t const *text) {
    return MAKE(vec2_t, (text->text ? (float)strlen(text->text) : 0.0f) * MB_TEXT_W, 0.011f);
}

/* Authors the board, hands the layer to the client as svc_layout would and lays it out on a window of `size`.
 * rects[] gets each reported frame's resolved rect in UI units (y down); false when the layer did not arrive. */
static bool mb_layout(size2_t size, uint32_t cols, bool minimized, bool modern, rect_t rects[MB_FRAMES]) {
    uint32_t numbers[MB_FRAMES] = { 0 };
    refExport_t const old = re;
    sizeBuf_t const multicast = sv.multicast;
    bool ok;

    mb_window = size;
    re.GetWindowSize = mb_window_size;
    re.SetUIScene = mb_set_scene;
    re.GetTextSize = mb_text_size;
    CL_CanvasInit();
    SZ_Init(&sv.multicast, sv.multicast_buf, MAX_MSGLEN);
    ok = G_TestAuthorMultiboard(cols, minimized, modern, numbers);
    if (ok) {
        sizeBuf_t msg = sv.multicast;
        msg.readcount = 0;
        ok = MSG_ReadByte(&msg) == svc_layout;
        if (ok) CL_ParseLayout(&msg);
        ok = ok && cl.layout[MB_LAYER];
    }
    if (ok) {
        SCR_ClearLayer(cl.layout[MB_LAYER], MB_LAYER);
        FOR_LOOP(i, MB_FRAMES)
            rects[i] = numbers[i] ? *SCR_LayoutRect(SCR_Frame(numbers[i])) : MAKE(rect_t, 0, 0, 0, 0);
    }
    SCR_ClearLayoutLayer(MB_LAYER);
    SAFE_DELETE(cl.layout[MB_LAYER], MemFree);
    sv.multicast = multicast;
    re = old;
    return ok;
}

static float mb_right(rect_t r) { return r.x + r.w; }

/* The board hangs under the resource bar, flush with its right edge (1.29.2 at 16:9, #466): in the Classic HUD that
 * is the centered 4:3 HUD's edge, in the Modern HUD, which pins the resource bar to the screen's edge, the screen's.
 * The title strip ends inside the minimize button, the cells' backdrop spans from the strip's left edge to the
 * button's right edge, and the strip is as wide as the title or the cells. */
TEST(wc3_multiboard_layout, board_hangs_under_the_resource_bar_in_classic_and_modern) {
    struct { size2_t size; float width; bool modern; } const screens[] = {
        { {1024, 768}, 0.8f, false },
        { {1280, 720}, 1.0666667f, false },
        { {1280, 720}, 1.0666667f, true },
    };
    FOR_LOOP(s, sizeof(screens) / sizeof(screens[0])) {
        rect_t r[MB_FRAMES];
        float const title = strlen("Battle Ships - Normal Play") * MB_TEXT_W + 2.0f * MB_TITLE_PAD;
        float const column = screens[s].modern ? screens[s].width : 0.8f;
        T_ASSERT(mb_layout(screens[s].size, 2, false, screens[s].modern, r));
        T_FEQ(SCR_UICanvasWidth(), screens[s].width, 0.0001f);
        T_FEQ(r[MB_CORNER].x, (screens[s].width - column) / 2.0f, MB_EPS);
        T_FEQ(r[MB_CORNER].w, column, MB_EPS);
        T_FEQ(mb_right(r[MB_ROOT]), (screens[s].width + column) / 2.0f, MB_EPS);
        T_FEQ(r[MB_ROOT].y, MB_TOP, MB_EPS);
        T_FEQ(r[MB_ROOT].w, MB_SQUARE, MB_EPS);
        T_FEQ(r[MB_ROOT].h, MB_SQUARE, MB_EPS);
        T_FEQ(r[MB_BUTTON].x, r[MB_ROOT].x, MB_EPS);
        T_FEQ(r[MB_BUTTON].w, MB_SQUARE, MB_EPS);
        /* Two 0.05 cells are narrower than the title, so the title sets the strip. */
        T_FEQ(mb_right(r[MB_STRIP]), r[MB_ROOT].x + MB_OVERLAP, MB_EPS);
        T_FEQ(r[MB_STRIP].w, title, MB_EPS);
        T_FEQ(r[MB_STRIP].y, r[MB_ROOT].y, MB_EPS);
        T_FEQ(r[MB_STRIP].h, MB_SQUARE, MB_EPS);
        /* The title fills its strip top to bottom and centers there, clear of the backdrop's overlap below. */
        T_FEQ(r[MB_TITLE].x, r[MB_STRIP].x, MB_EPS);
        T_FEQ(r[MB_TITLE].w, r[MB_STRIP].w, MB_EPS);
        T_FEQ(r[MB_TITLE].y, r[MB_STRIP].y, MB_EPS);
        T_FEQ(r[MB_TITLE].h, r[MB_STRIP].h, MB_EPS);
        T_FEQ(r[MB_BODY].x, r[MB_STRIP].x, MB_EPS);
        T_FEQ(mb_right(r[MB_BODY]), mb_right(r[MB_ROOT]), MB_EPS);
        T_FEQ(r[MB_BODY].y, r[MB_STRIP].y + r[MB_STRIP].h - MB_OVERLAP, MB_EPS);
        T_FEQ(r[MB_BODY].h, MB_BODY_PAD + 2.0f * MB_PITCH, MB_EPS);
    }
}

/* Eight 0.05 cells outgrow the title: the strip is as wide as they are and 0.002 a column, the backdrop below spans it
 * and the rest of the button. */
TEST(wc3_multiboard_layout, wide_cells_widen_the_title_strip_and_backdrop) {
    rect_t r[MB_FRAMES];
    T_ASSERT(mb_layout(MAKE(size2_t, 1280, 720), 8, false, false, r));
    T_FEQ(r[MB_STRIP].w, 8.0f * MB_COLUMN, MB_EPS);
    T_FEQ(r[MB_BODY].w, 8.0f * MB_COLUMN + MB_SQUARE - MB_OVERLAP, MB_EPS);
    T_FEQ(mb_right(r[MB_ROOT]), (1.0666667f + 0.8f) / 2.0f, MB_EPS);
    T_FEQ(r[MB_BODY].x, r[MB_STRIP].x, MB_EPS);
}

/* Cells clear MultiboardBackdrop's left border inset; top and bottom follow 1.29.2's list: rows start the list's 0.001
 * top inset inside MultiboardListContainer and the body ends 0.012 + 0.014 a row below its top (#515). */
TEST(wc3_multiboard_layout, cells_clear_backdrop_border_insets) {
    uint32_t numbers[MB_FRAMES] = { 0 };
    refExport_t const old = re;
    sizeBuf_t const multicast = sv.multicast;
    rect_t body = { 0 }, first = { 0 }, last = { 0 };
    uint32_t cells = 0;

    mb_window = MAKE(size2_t, 1280, 720);
    re.GetWindowSize = mb_window_size;
    re.SetUIScene = mb_set_scene;
    re.GetTextSize = mb_text_size;
    CL_CanvasInit();
    SZ_Init(&sv.multicast, sv.multicast_buf, MAX_MSGLEN);
    T_ASSERT(G_TestAuthorMultiboard(4, false, false, numbers));
    {
        sizeBuf_t msg = sv.multicast;
        msg.readcount = 0;
        T_EQ(MSG_ReadByte(&msg), svc_layout);
        CL_ParseLayout(&msg);
    }
    T_NOT_NULL(cl.layout[MB_LAYER]);
    SCR_ClearLayer(cl.layout[MB_LAYER], MB_LAYER);
    body = *SCR_LayoutRect(SCR_Frame(numbers[MB_BODY]));
    for (uint32_t i = 1; i < SCR_NumFrames(); i++) {
        uiFrame_t const *f = SCR_Frame(i);
        if (!f || f->flags.type != FT_STRING) continue;
        if (cells++ == 0) first = *SCR_LayoutRect(f);
        last = *SCR_LayoutRect(f);
    }
    SCR_ClearLayoutLayer(MB_LAYER);
    SAFE_DELETE(cl.layout[MB_LAYER], MemFree);
    sv.multicast = multicast;
    re = old;

    T_ASSERT(cells > 1);
    T_FEQ(first.x, body.x + MB_INSET, MB_EPS);
    T_FEQ(first.y, body.y + MB_LIST_Y + MB_LIST_TOP, MB_EPS);
    T_FEQ(body.y + body.h - (last.y + last.h), MB_BODY_PAD + MB_PITCH - MB_LIST_Y - MB_LIST_TOP - MB_ROW, MB_EPS);
}

/* A minimized board keeps its button in place and writes no backdrop below; its title strip still ends inside the
 * button but is as wide as the title, not the cells (1.29.2 probe mb.w3m: "AB" in a strip of its own size over
 * three 0.06 cells, the cells' width again once opened). Four 0.05 cells are wider than this title. */
TEST(wc3_multiboard_layout, minimized_board_keeps_the_strip_in_the_corner) {
    float const title = strlen("Battle Ships - Normal Play") * MB_TEXT_W + 2.0f * MB_TITLE_PAD;
    rect_t open[MB_FRAMES], folded[MB_FRAMES];
    T_ASSERT(mb_layout(MAKE(size2_t, 1280, 720), 4, false, false, open));
    T_ASSERT(mb_layout(MAKE(size2_t, 1280, 720), 4, true, false, folded));
    T_ASSERT(open[MB_STRIP].w > title + MB_EPS);
    T_FEQ(mb_right(folded[MB_STRIP]), mb_right(open[MB_STRIP]), MB_EPS);
    T_FEQ(folded[MB_STRIP].w, title, MB_EPS);
    T_FEQ(mb_right(folded[MB_ROOT]), mb_right(open[MB_ROOT]), MB_EPS);
    T_FEQ(folded[MB_BODY].w, 0.0f, MB_EPS);
    T_FEQ(folded[MB_BODY].h, 0.0f, MB_EPS);
}
