/* 1.29.2 draws at most twelve lines of a map's loading-screen text, wrapped lines counted, and any number of title
 * and subtitle lines (a probe map with 20 lines under a 1- and a 4-line subtitle; #516,
 * docs/games/warcraft-3/loading-screen.md). The game authors that cap on LoadingText's label for the client. */
#ifdef BZ_TESTS
#include "shared/test.h"
#include "../hud/hud_local.h"

static uint16_t textlines_flags[3]; /* uiLabel_t.flags of the title, subtitle and text as written */
static uint32_t textlines_seen;

static void textlines_write(pfWriteType_t type, void const *data) {
    static cstring_t const texts[] = { "Chapter", "Subtitle", "Description" };
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || frame->flags.type != FT_TEXT || !frame->text) return;
    FOR_LOOP(i, 3) {
        if (strcmp(frame->text, texts[i]) || frame->buffer.size < sizeof(uiLabel_t)) continue;
        textlines_flags[i] = ((uiLabel_t const *)frame->buffer.data)->flags;
        textlines_seen |= 1u << i;
    }
}

static void textlines_unicast(edict_t *ent) { (void)ent; }

TEST(wc3_loading, loading_text_draws_at_most_twelve_lines) {
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_send = gi.unicast;
    mapInfo_t const *old_info = level.mapinfo;
    mapInfo_t info = { .mapName = "Chapter", .loadingScreenTitle = "Chapter", .loadingScreenSubtitle = "Subtitle",
                       .loadingScreenText = "Description", .campaignBackgroundNumber = 0 };

    UI_ResetHud(); UI_LoadHudLoading();
    T_NOT_NULL(hud.loading.LoadingText);
    if (!hud.loading.LoadingText) return;
    gi.Write = textlines_write; gi.unicast = textlines_unicast; level.mapinfo = &info;
    textlines_seen = 0;
    memset(textlines_flags, 0, sizeof(textlines_flags));
    UI_WriteLoadingLayout(g_edicts, &info);
    T_EQ(textlines_seen, 7u);
    T_EQ(textlines_flags[2] >> UILABEL_LINES_SHIFT, 12);
    T_EQ(textlines_flags[0] >> UILABEL_LINES_SHIFT, 0);
    T_EQ(textlines_flags[1] >> UILABEL_LINES_SHIFT, 0);
    gi.Write = old_write; gi.unicast = old_send; level.mapinfo = old_info;
    UI_ResetHud();
}
#endif
