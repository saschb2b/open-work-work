#ifdef BZ_TESTS
/* 1.29.2's LeaderboardSetLabelColor and LeaderboardSetValueColor colour the rows a board has when they are called,
 * over a row's own colour, and leave the title and later rows alone. A probe map (tools/parity/probes/
 * leaderboard-colours.j) drew "before" and "red first" green, "after" in its player's purple, "red after" red, and the
 * title gold. Gem TD's LeaderboardSetLabelColorBJ(board, 100, 100, 100, 0) so draws its gem rows white. We coloured
 * the title with the label colour and kept each row in its player's colour. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

static uiFrame_t llc_frames[32];
static char llc_text[32][32];
static uint32_t llc_count;

static void llc_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame || !frame->text || llc_count >= sizeof(llc_frames) / sizeof(llc_frames[0])) return;
    llc_frames[llc_count] = *frame;
    strlcpy(llc_text[llc_count++], frame->text, sizeof(llc_text[0]));
}

static void llc_unicast(edict_t *ent) { (void)ent; }

static uiFrame_t const *llc_frame(cstring_t text) {
    FOR_LOOP(i, llc_count) if (!strcmp(llc_text[i], text)) return &llc_frames[i];
    return NULL;
}

/* A row's text is drawn in its own colour (r, g, b), not as a player's palette index. */
static bool llc_drawn_in(cstring_t text, uint8_t r, uint8_t g, uint8_t b) {
    uiFrame_t const *frame = llc_frame(text);
    return frame && !(frame->flagsvalue & UIFLAG_TEAM_COLOR) && frame->color.r == r && frame->color.g == g
        && frame->color.b == b;
}

static bool llc_drawn_as_player(cstring_t text, uint32_t colour) {
    uiFrame_t const *frame = llc_frame(text);
    return frame && (frame->flagsvalue & UIFLAG_TEAM_COLOR) && frame->color.r == colour;
}

TEST(wc3_leaderboard_label_colour, colours_the_rows_it_has_and_not_the_title) {
    FRAMEDEF root = { .Type = FT_SIMPLEFRAME };
    FRAMEDEF backdrop = { .Type = FT_BACKDROP, .Parent = &root };
    FRAMEDEF title = { .Type = FT_STRING, .Parent = &root };
    FRAMEDEF container = { .Type = FT_SIMPLEFRAME, .Parent = &root };
    LeaderBoard_t old_bind = hud.leaderboard;
    color32_t old_title = hud.leaderboard_default_title_color, gold = { 252, 210, 17, 255 };
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    player_t *saved = currentplayer, *fourth;
    leaderboard_t *board = NULL;

    setup_test_world();
    currentplayer = NULL;
    T_ASSERT(run_test_jass(
        "type leaderboard extends handle\n"
        "globals\n"
        "  leaderboard llcBoard = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set llcBoard = CreateLeaderboard()\n"
        "  call LeaderboardSetLabel(llcBoard, \"Probe Title\")\n"
        "  call LeaderboardAddItem(llcBoard, \"before\", 1, Player(1))\n"
        "  call LeaderboardAddItem(llcBoard, \"red first\", 2, Player(2))\n"
        "  call LeaderboardSetItemLabelColor(llcBoard, 1, 255, 0, 0, 255)\n"
        "  call LeaderboardSetItemValueColor(llcBoard, 1, 255, 0, 0, 255)\n"
        "  call LeaderboardSetLabelColor(llcBoard, 0, 255, 0, 255)\n"
        "  call LeaderboardSetValueColor(llcBoard, 0, 255, 0, 255)\n"
        "  call LeaderboardAddItem(llcBoard, \"after\", 3, Player(3))\n"
        "  call LeaderboardAddItem(llcBoard, \"red after\", 4, Player(4))\n"
        "  call LeaderboardSetItemLabelColor(llcBoard, 3, 255, 0, 0, 255)\n"
        "  call LeaderboardSetItemValueColor(llcBoard, 3, 255, 0, 0, 255)\n"
        "  call LeaderboardSetSizeByItemCount(llcBoard, 4)\n"
        "  call PlayerSetLeaderboard(Player(0), llcBoard)\n"
        "  call LeaderboardDisplay(llcBoard, true)\n"
        "endfunction\n"));
    T_ASSERT(level.player_leaderboards[0] >= 0);
    T_NOT_NULL(fourth = G_GetPlayerByNumber(3));
    if (level.player_leaderboards[0] < 0 || !fourth) return;
    board = level.leaderboards[level.player_leaderboards[0]];
    board->displayed_clients = board->laid_out_clients = 1u; /* drawn for client 0 (#485) */
    hud.leaderboard = (LeaderBoard_t){
        .Leaderboard = &root, .LeaderboardBackdrop = &backdrop,
        .LeaderboardTitle = &title, .LeaderboardListContainer = &container,
    };
    hud.leaderboard_default_title_color = gold;
    llc_count = 0;
    gi.Write = llc_write; gi.unicast = llc_unicast;
    UI_WriteLeaderboard(&g_edicts[0]);
    gi.Write = old_write; gi.unicast = old_unicast;
    hud.leaderboard = old_bind; hud.leaderboard_default_title_color = old_title;
    G_SetPlayerLeaderboard(0, NULL);
    currentplayer = saved;

    T_ASSERT(llc_drawn_in("before", 0, 255, 0));
    T_ASSERT(llc_drawn_in("1", 0, 255, 0));
    T_ASSERT(llc_drawn_in("red first", 0, 255, 0)); /* the board's colour over the row's own */
    T_ASSERT(llc_drawn_in("2", 0, 255, 0));
    T_ASSERT(llc_drawn_as_player("after", fourth->color)); /* added later: its player's colour */
    T_ASSERT(llc_drawn_as_player("3", fourth->color));
    T_ASSERT(llc_drawn_in("red after", 255, 0, 0));
    T_ASSERT(llc_drawn_in("4", 255, 0, 0));
    T_EQ(title.Font.Color.r, gold.r); /* the title keeps LeaderBoard.fdf's gold */
    T_EQ(title.Font.Color.g, gold.g);
    T_EQ(title.Font.Color.b, gold.b);
}

#endif
