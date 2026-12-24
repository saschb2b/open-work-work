#ifdef BZ_TESTS
/* 1.29.2 draws a leaderboard row's label and value in its player's colour unless the script sets one: a probe map's
 * LeaderboardAddItemBJ rows drew Player 1 at (255,3,3), Player 2 at (0,66,255) and Player 5 at (255,252,0), and the
 * rows of the four neutral players (24-27) drew black, invisible on the board. We drew every row in the title's gold.
 * A player's colour goes out as its index with UIFLAG_TEAM_COLOR, for the viewer's palette (r_player_colors). */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

static uiFrame_t lpc_frames[32];
static char lpc_text[32][32];
static uint32_t lpc_count;

static void lpc_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame || !frame->text || lpc_count >= sizeof(lpc_frames) / sizeof(lpc_frames[0])) return;
    lpc_frames[lpc_count] = *frame;
    strlcpy(lpc_text[lpc_count++], frame->text, sizeof(lpc_text[0]));
}

static void lpc_unicast(edict_t *ent) { (void)ent; }

static color32_t lpc_colour(cstring_t text) {
    FOR_LOOP(i, lpc_count) if (!strcmp(lpc_text[i], text)) return lpc_frames[i].color;
    return (color32_t){ 0 };
}

static bool lpc_team(cstring_t text) {
    FOR_LOOP(i, lpc_count) if (!strcmp(lpc_text[i], text)) return lpc_frames[i].flagsvalue & UIFLAG_TEAM_COLOR;
    return false;
}

static void lpc_item(leaderboard_t *board, int32_t player, cstring_t label, int32_t value) {
    struct gleaderboarditem_s *item = &board->items[board->item_count++];
    *item = (struct gleaderboarditem_s){ .player = player, .value = value, .show_label = true, .show_value = true };
    strlcpy(item->label, label, sizeof(item->label));
}

TEST(wc3_leaderboard_player_colours, rows_take_their_players_colour) {
    FRAMEDEF root = { .Type = FT_SIMPLEFRAME };
    FRAMEDEF backdrop = { .Type = FT_BACKDROP, .Parent = &root };
    FRAMEDEF title = { .Type = FT_STRING, .Parent = &root };
    FRAMEDEF container = { .Type = FT_SIMPLEFRAME, .Parent = &root };
    LeaderBoard_t old_bind = hud.leaderboard;
    color32_t old_item = hud.leaderboard_default_item_color;
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    player_t *first, *fifth;
    uint32_t old_first, old_fifth;
    leaderboard_t *board;
    color32_t gold = { 252, 210, 17, 255 }, black = { 0, 0, 0, 255 };

    setup_test_world();
    T_NOT_NULL(first = G_GetPlayerByNumber(0));
    T_NOT_NULL(fifth = G_GetPlayerByNumber(4));
    T_NOT_NULL(board = G_AllocLeaderboard());
    if (!first || !fifth || !board) return;
    old_first = first->color; old_fifth = fifth->color;
    first->color = 0; fifth->color = 7; /* a colour that is not the player's number */
    board->displayed_clients = board->laid_out_clients = 1u; /* displayed with no timer dialog: drawn (#485) */
    board->show_label = board->show_names = board->show_values = true;
    lpc_item(board, 0, "first row", 11);
    lpc_item(board, 4, "fifth row", 55);
    lpc_item(board, PLAYER_NEUTRAL_AGGRESSIVE, "hostile row", 66);
    lpc_item(board, 1, "scripted row", 77);
    board->items[3].label_color_set = true; board->items[3].label_color = (color32_t){ 100, 100, 100, 255 };
    board->size_by_item_count = 4; /* room for each row, as LeaderboardResizeBJ makes it */
    G_SetPlayerLeaderboard(0, board);
    hud.leaderboard = (LeaderBoard_t){
        .Leaderboard = &root, .LeaderboardBackdrop = &backdrop,
        .LeaderboardTitle = &title, .LeaderboardListContainer = &container,
    };
    hud.leaderboard_default_item_color = gold;
    lpc_count = 0;
    gi.Write = lpc_write; gi.unicast = lpc_unicast;
    UI_WriteLeaderboard(&g_edicts[0]);
    gi.Write = old_write; gi.unicast = old_unicast;
    hud.leaderboard = old_bind; hud.leaderboard_default_item_color = old_item;
    first->color = old_first; fifth->color = old_fifth;
    G_SetPlayerLeaderboard(0, NULL);
    G_FreeLeaderboard(board);

    T_ASSERT(lpc_team("first row"));
    T_EQ(lpc_colour("first row").r, 0);
    T_ASSERT(lpc_team("11"));
    T_EQ(lpc_colour("11").r, 0);
    T_ASSERT(lpc_team("fifth row"));
    T_EQ(lpc_colour("fifth row").r, 7);
    T_EQ(lpc_colour("55").r, 7);
    T_ASSERT(!lpc_team("hostile row"));
    T_EQ(lpc_colour("hostile row").r, black.r);
    T_EQ(lpc_colour("hostile row").g, black.g);
    T_EQ(lpc_colour("66").g, black.g);
    T_ASSERT(!lpc_team("scripted row"));
    T_EQ(lpc_colour("scripted row").r, 100);
    T_ASSERT(lpc_team("77")); /* only the label was set */
    T_EQ(lpc_colour("77").r, G_GetPlayerByNumber(1)->color);
}

#endif
