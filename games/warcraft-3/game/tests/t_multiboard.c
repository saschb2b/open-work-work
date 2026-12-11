#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "common/ui_constants.h"
#include <string.h>

bool run_test_jass(cstring_t src);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
extern player_t *currentplayer;

#define MB_MAX_LAYOUTS 16 // svc_layout messages one test captures
#define MB_MAX_TEXTS 64   // FT_STRING texts one test captures

/* svc_layout capture: one header (svc_layout byte + layer byte) per message,
 * then the frames until UI_WriteEnd.  Mirrors the client contract that one
 * message owns one layer, so a layer byte is read only after svc_layout. */
static int32_t mb_layout_layers[MB_MAX_LAYOUTS];
static uint32_t mb_layout_frames[MB_MAX_LAYOUTS];
static uint32_t mb_layout_count;
static bool mb_layer_pending;
static char mb_texts[MB_MAX_TEXTS][32];
static int32_t mb_text_layers[MB_MAX_TEXTS];
static uint32_t mb_text_count;
static uint32_t mb_unicast_count;
static edict_t *mb_unicast_target;
/* Whole-layer counters for boards larger than the text list: every text frame (the FDF title and the cell strings),
 * the highest frame number, and how many written texts equal mb_wanted. */
static uint32_t mb_string_frames, mb_highest_frame, mb_wanted_seen;
static cstring_t mb_wanted;
/* The minimize button as written: its click command and the image its normal backdrop shows; the backdrops written
 * beside it (title strip, and the body unless minimized). */
static char mb_button_click[32];
static uint32_t mb_button_art, mb_backdrops;
static float mb_min_strip_width;
/* Image paths by index while a test binds the skin, so a written image can be named. */
static PATHSTR mb_images[MAX_IMAGES];

static void mb_reset_capture(void) {
    memset(mb_layout_layers, 0, sizeof(mb_layout_layers));
    memset(mb_layout_frames, 0, sizeof(mb_layout_frames));
    memset(mb_texts, 0, sizeof(mb_texts));
    memset(mb_text_layers, 0, sizeof(mb_text_layers));
    mb_string_frames = mb_highest_frame = mb_wanted_seen = mb_button_art = mb_backdrops = 0;
    mb_min_strip_width = 0.0f;
    mb_button_click[0] = '\0';
    mb_layout_count = mb_text_count = mb_unicast_count = 0;
    mb_layer_pending = false;
    mb_unicast_target = NULL;
}

static void mb_capture_write(pfWriteType_t type, void const *data) {
    if (type == PF_BYTE && data) {
        int32_t const value = *(int32_t const *)data;
        if (mb_layer_pending) {
            if (mb_layout_count < MB_MAX_LAYOUTS) mb_layout_layers[mb_layout_count] = value;
            mb_layout_count++;
            mb_layer_pending = false;
        } else if (value == svc_layout) {
            mb_layer_pending = true;
        }
        return;
    }
    if (type == PF_UIFRAME && data && mb_layout_count && mb_layout_count <= MB_MAX_LAYOUTS) {
        uiFrame_t const *frame = data;
        bool const text = frame->flags.type == FT_STRING || frame->flags.type == FT_TEXT;
        mb_layout_frames[mb_layout_count - 1]++;
        mb_highest_frame = MAX(mb_highest_frame, frame->number);
        mb_backdrops += frame->flags.type == FT_BACKDROP;
        if (frame->flags.type == FT_GLUETEXTBUTTON && frame->buffer.size >= sizeof(uiGlueTextButton_t)) {
            mb_button_art = ((uiGlueTextButton_t const *)frame->buffer.data)->normal.Background;
            snprintf(mb_button_click, sizeof(mb_button_click), "%s", frame->onclick ? frame->onclick : "");
        }
        if (frame->flags.type == FT_FRAME && (frame->flagsvalue & UIFLAG_SIZE_TO_CONTENT) &&
            frame->buffer.size >= sizeof(uiNameTag_t))
            mb_min_strip_width = ((uiNameTag_t const *)frame->buffer.data)->min_width;
        if (text) mb_string_frames++;
        if (text && frame->text && mb_wanted && !strcmp(frame->text, mb_wanted))
            mb_wanted_seen++;
        if (text && frame->text && mb_text_count < MB_MAX_TEXTS) {
            mb_text_layers[mb_text_count] = mb_layout_layers[mb_layout_count - 1];
            snprintf(mb_texts[mb_text_count++], sizeof(mb_texts[0]), "%s", frame->text);
        }
    }
}

static void mb_capture_unicast(edict_t *ent) { mb_unicast_count++; mb_unicast_target = ent; }

static uint32_t mb_layouts_on(int32_t layer) {
    uint32_t count = 0;
    FOR_LOOP(i, MIN(mb_layout_count, (uint32_t)MB_MAX_LAYOUTS)) if (mb_layout_layers[i] == layer) count++;
    return count;
}

/* FT_STRING text written inside a message on `layer`. */
static bool mb_text_seen_on(int32_t layer, cstring_t text) {
    FOR_LOOP(i, mb_text_count) if (mb_text_layers[i] == layer && !strcmp(mb_texts[i], text)) return true;
    return false;
}

typedef struct {
    void (*write)(pfWriteType_t, void const *);
    void (*unicast)(edict_t *);
} mbCaptureSaved_t;

/* Binds the fixture MultiBoard.fdf (non-stock sizes, docs/games/warcraft-3/multiboard-and-texttag.md#hud) under the
 * shared top-right corner, as UI_LoadHud does per map, without resetting the rest of the HUD a test set up. */
static void mb_bind_chrome(void) {
    UI_LoadHudCorner();
    UI_LoadHudMultiboard();
}

static mbCaptureSaved_t mb_install_capture(void) {
    mbCaptureSaved_t saved = { gi.Write, gi.unicast };
    mb_bind_chrome();
    mb_reset_capture();
    gi.Write = mb_capture_write;
    gi.unicast = mb_capture_unicast;
    return saved;
}

static void mb_restore_capture(mbCaptureSaved_t saved) { gi.Write = saved.write; gi.unicast = saved.unicast; }

/* The viewer allies the owner, and the owner shares control (advanced or not) with the viewer: the edges Team
 * Resources reads. */
static void mb_grant_advanced(gameClient_t *viewer, gameClient_t *owner, bool advanced) {
    G_SetPlayerAlliance(&viewer->ps, &owner->ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&owner->ps, &viewer->ps, ALLIANCE_SHARED_CONTROL, true);
    G_SetPlayerAlliance(&owner->ps, &viewer->ps, ALLIANCE_SHARED_ADVANCED_CONTROL, advanced);
}

TEST(wc3_multiboard, team_resources_layer_is_distinct_from_command_error_layer) {
    edict_t *viewer = &g_edicts[0];
    mbCaptureSaved_t saved;

    setup_test_world();
    G_SetClientConnected(viewer, true);
    mb_grant_advanced(viewer->client, &game.clients[1], true);
    game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 321;

    saved = mb_install_capture();
    UI_WriteMultiboard(viewer);
    UI_WriteCommandError(viewer, "Not enough gold.");
    mb_restore_capture(saved);

    /* The client clears a layer before storing a message for it, so the
     * command-failure overlay must never share the Team Resources layer. */
    T_EQ(mb_layout_count, 2);
    T_EQ(mb_layout_layers[0], WC3_LAYER_MULTIBOARD);
    T_EQ(mb_layout_layers[1], WC3_LAYER_COMMAND_ERROR);
    T_NE(mb_layout_layers[0], mb_layout_layers[1]);
    T_ASSERT(mb_layout_frames[0] > 0);
    T_ASSERT(mb_text_seen_on(WC3_LAYER_MULTIBOARD, "321"));
    T_NE(WC3_LAYER_MULTIBOARD, WC3_LAYER_LEADERBOARD);
    T_NE(WC3_LAYER_MULTIBOARD, WC3_LAYER_TIMERDIALOG);
    T_ASSERT(WC3_LAYER_MULTIBOARD < MAX_LAYOUT_LAYERS);
}

static bool mb_gold_text_seen(gameClient_t const *owner) {
    char gold[32];
    snprintf(gold, sizeof(gold), "%ld", (long)owner->ps.stats[PLAYERSTATE_RESOURCE_GOLD]);
    return mb_text_seen_on(WC3_LAYER_MULTIBOARD, gold);
}

/* A Barracks the AI owner can afford to train from; SP_TrainUnit charges the
 * owner's gold directly, exactly like bot and map-script production. */
static edict_t *mb_alloc_ai_barracks(gameClient_t *owner, UnitProfile_t *profile) {
    edict_t *barracks = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 0, 0);
    barracks->s.player = owner->ps.number;
    barracks->data.UnitProfile = profile;
    owner->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    owner->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    return barracks;
}

/* Frames in the most recent WC3_LAYER_MULTIBOARD message; UINT32_MAX when none. */
static uint32_t mb_last_multiboard_frames(void) {
    uint32_t frames = UINT32_MAX;
    FOR_LOOP(i, MIN(mb_layout_count, (uint32_t)MB_MAX_LAYOUTS))
        if (mb_layout_layers[i] == WC3_LAYER_MULTIBOARD) frames = mb_layout_frames[i];
    return frames;
}

TEST(wc3_multiboard, team_resources_panel_follows_advanced_control) {
    edict_t *viewer = &g_edicts[0];
    gameClient_t *owner = &game.clients[1];
    mbCaptureSaved_t saved;

    setup_test_world();
    G_SetClientConnected(viewer, true);
    owner->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 777;
    owner->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 55;

    /* Basic shared control reveals nothing: the layer is written empty. */
    mb_grant_advanced(viewer->client, owner, false);
    saved = mb_install_capture();
    UI_WriteMultiboard(viewer);
    T_EQ(mb_layouts_on(WC3_LAYER_MULTIBOARD), 1);
    T_EQ(mb_last_multiboard_frames(), 0);
    T_ASSERT(mb_unicast_target == viewer);

    /* Advanced control shows the owner's name row with gold and lumber. */
    mb_grant_advanced(viewer->client, owner, true);
    mb_reset_capture();
    UI_WriteMultiboard(viewer);
    T_EQ(mb_layouts_on(WC3_LAYER_MULTIBOARD), 1);
    T_ASSERT(mb_last_multiboard_frames() > 0);
    T_ASSERT(mb_text_seen_on(WC3_LAYER_MULTIBOARD, "Team Resources"));
    T_ASSERT(mb_text_seen_on(WC3_LAYER_MULTIBOARD, "777"));
    T_ASSERT(mb_text_seen_on(WC3_LAYER_MULTIBOARD, "55"));

    /* The reverse edge grants nothing to the owner's own panel. */
    mb_reset_capture();
    G_SetClientConnected(&g_edicts[1], true);
    UI_WriteMultiboard(&g_edicts[1]);
    T_EQ(mb_last_multiboard_frames(), 0);

    /* Revoking advanced control clears the panel again. */
    G_SetPlayerAlliance(&owner->ps, &viewer->client->ps, ALLIANCE_SHARED_ADVANCED_CONTROL, false);
    mb_reset_capture();
    UI_WriteMultiboard(viewer);
    T_EQ(mb_layouts_on(WC3_LAYER_MULTIBOARD), 1);
    T_EQ(mb_last_multiboard_frames(), 0);
    mb_restore_capture(saved);
}

TEST(wc3_multiboard, run_frame_tracks_computer_ally_spending_for_team_resources) {
    edict_t *viewer = &g_edicts[0];
    gameClient_t *owner = &game.clients[1];
    UnitProfile_t profile = { .trains = "hpea" };
    edict_t *barracks;
    mbCaptureSaved_t saved;
    uint32_t gold_before;

    setup_test_world();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    G_SetClientConnected(viewer, true);
    owner->connected = false; /* computer ally: no console of its own */
    barracks = mb_alloc_ai_barracks(owner, &profile);
    mb_grant_advanced(viewer->client, owner, true);
    level.started = level.scriptsStarted = true;

    saved = mb_install_capture();
    /* The alliance grant dirtied the viewer; the scheduler consumes the bit. */
    T_ASSERT(level.multiboard_dirty_clients & 1u);
    globals.RunFrame();
    T_ASSERT(!(level.multiboard_dirty_clients & 1u));
    T_EQ(mb_layouts_on(WC3_LAYER_MULTIBOARD), 1);
    T_ASSERT(mb_text_seen_on(WC3_LAYER_MULTIBOARD, "Team Resources"));
    T_ASSERT(mb_gold_text_seen(owner));

    /* A quiet frame re-sends nothing. */
    mb_reset_capture();
    globals.RunFrame();
    T_EQ(mb_layouts_on(WC3_LAYER_MULTIBOARD), 0);

    /* The computer ally spends gold without any connected resource bar. */
    gold_before = owner->ps.stats[PLAYERSTATE_RESOURCE_GOLD];
    T_ASSERT(SP_TrainUnit(barracks, MAKEFOURCC('h','p','e','a')));
    T_ASSERT(owner->ps.stats[PLAYERSTATE_RESOURCE_GOLD] < gold_before);
    mb_reset_capture();
    globals.RunFrame();
    T_EQ(mb_layouts_on(WC3_LAYER_MULTIBOARD), 1);
    T_ASSERT(mb_gold_text_seen(owner));
    T_ASSERT(mb_unicast_target == viewer);
    T_ASSERT(!(level.multiboard_dirty_clients & 1u));
    mb_restore_capture(saved);
}

TEST(wc3_multiboard, run_frame_refreshes_team_resources_in_the_spending_frame) {
    edict_t *viewer = &g_edicts[0];
    edict_t *owner_ent = &g_edicts[1];
    gameClient_t *owner = owner_ent->client;
    mbCaptureSaved_t saved;

    setup_test_world();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    G_SetClientConnected(viewer, true);
    G_SetClientConnected(owner_ent, true);
    owner->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    mb_grant_advanced(viewer->client, owner, true);
    level.started = level.scriptsStarted = true;

    saved = mb_install_capture();
    /* The first frame authors the owner's console and the ally's panel from
     * the same resource snapshot; a quiet frame then re-sends neither. */
    globals.RunFrame();
    T_EQ(mb_layouts_on(LAYER_CONSOLE), 2); /* viewer and owner consoles */
    T_EQ(mb_layouts_on(WC3_LAYER_MULTIBOARD), 1);
    T_ASSERT(mb_gold_text_seen(owner));
    mb_reset_capture();
    globals.RunFrame();
    T_EQ(mb_layouts_on(LAYER_CONSOLE), 0);
    T_EQ(mb_layouts_on(WC3_LAYER_MULTIBOARD), 0);

    /* A map script changes the owner's gold without touching food or any
     * resource bar.  The owner's console and the ally's panel must both
     * follow in the same frame; the panel must not trail by a tick. */
    mb_restore_capture(saved);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 850)\n"
        "endfunction\n"));
    T_EQ(owner->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 850);
    saved = mb_install_capture();
    globals.RunFrame();
    T_EQ(mb_layouts_on(LAYER_CONSOLE), 1);
    T_EQ(mb_layouts_on(WC3_LAYER_MULTIBOARD), 1);
    T_ASSERT(mb_gold_text_seen(owner));
    mb_restore_capture(saved);
}

TEST(wc3_multiboard, team_resources_offset_follows_each_viewers_own_leaderboard) {
    /* A stale shared Height proves the offset is computed per viewer, not
     * read back from whichever leaderboard was authored last. */
    FRAMEDEF root = { .Type = FT_SIMPLEFRAME, .Height = 0.5f };
    FRAMEDEF backdrop = { .Type = FT_BACKDROP };
    FRAMEDEF title = { .Type = FT_STRING };
    FRAMEDEF container = { .Type = FT_SIMPLEFRAME };
    LeaderBoard_t const old_binding = hud.leaderboard;
    leaderboard_t *small, *large;
    float offset_small, offset_large;
    mbCaptureSaved_t saved;

    setup_test_world();
    hud.leaderboard.Leaderboard = &root;
    hud.leaderboard.LeaderboardBackdrop = &backdrop;
    hud.leaderboard.LeaderboardTitle = &title;
    hud.leaderboard.LeaderboardListContainer = &container;
    G_SetClientConnected(&g_edicts[0], true);
    G_SetClientConnected(&g_edicts[1], true);
    small = G_AllocLeaderboard();
    large = G_AllocLeaderboard();
    T_ASSERT(small && large);
    small->item_count = 1;
    large->item_count = 4;
    G_SetPlayerLeaderboard(0, small);
    G_SetPlayerLeaderboard(1, large);
    G_SetLeaderboardDisplayed(small, &game.clients[0].ps, true);
    G_SetLeaderboardDisplayed(large, &game.clients[1].ps, true);

    offset_small = UI_LeaderboardMultiboardOffset(0);
    offset_large = UI_LeaderboardMultiboardOffset(1);
    T_ASSERT(offset_small > 0.0f);
    T_ASSERT(offset_large > offset_small);
    T_ASSERT(offset_small < 0.5f);

    /* Authoring both boards through the scheduler pass neither moves the
     * other viewer's stack nor leaves the panels below them stale. */
    level.multiboard_dirty_clients = 0;
    saved = mb_install_capture();
    G_UpdateLeaderboards();
    mb_restore_capture(saved);
    T_EQ(mb_layouts_on(WC3_LAYER_LEADERBOARD), 2);
    T_FEQ(UI_LeaderboardMultiboardOffset(0), offset_small, 0.00001f);
    T_FEQ(UI_LeaderboardMultiboardOffset(1), offset_large, 0.00001f);
    T_EQ(level.multiboard_dirty_clients & 3u, 3u);

    /* Hidden or absent boards contribute no offset. */
    G_SetLeaderboardDisplayed(small, &game.clients[0].ps, false);
    T_FEQ(UI_LeaderboardMultiboardOffset(0), 0.0f, 0.00001f);
    T_FEQ(UI_LeaderboardMultiboardOffset(2), 0.0f, 0.00001f);

    hud.leaderboard = old_binding;
}

TEST(wc3_api, multiboard_natives_manage_cells_display_and_minimize) {
    player_t *saved = currentplayer;
    multiboard_t *board;
    struct gmultiboardcell_s *cell;
    multiboardItem_t *stale;
    setup_test_world();
    currentplayer = NULL;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  multiboard mb = null\n"
        "  multiboarditem mi = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set mb = CreateMultiboard()\n"
        "  call BJassAssert(mb != null, \"multiboard handle\")\n"
        "  call MultiboardSetTitleText(mb, \"Kills\")\n"
        "  call MultiboardSetRowCount(mb, 2)\n"
        "  call MultiboardSetColumnCount(mb, 3)\n"
        "  call MultiboardSetItemsStyle(mb, true, false)\n"
        "  call MultiboardSetItemsWidth(mb, 0.08)\n"
        "  set mi = MultiboardGetItem(mb, 0, 1)\n"
        "  call BJassAssert(mi != null, \"item handle\")\n"
        "  call MultiboardSetItemValue(mi, \"12\")\n"
        "  call MultiboardSetItemValueColor(mi, 255, 200, 0, 255)\n"
        "  call MultiboardSetItemWidth(mi, 0.05)\n"
        "  call MultiboardSetItemIcon(mi, \"ReplaceableTextures\\\\CommandButtons\\\\BTNHero.blp\")\n"
        "  call MultiboardSetItemStyle(mi, true, true)\n"
        "  call MultiboardReleaseItem(mi)\n"
        "  call MultiboardDisplay(mb, true)\n"
        "  call MultiboardMinimize(mb, true)\n"
        "  call BJassAssert(IsMultiboardMinimized(mb), \"minimized\")\n"
        "  call MultiboardMinimize(mb, false)\n"
        "  call BJassAssert(not IsMultiboardMinimized(mb), \"restored\")\n"
        "endfunction\n"));

    board = &level.multiboards[0];
    T_ASSERT(board->inuse);
    T_STREQ(board->title, "Kills");
    T_EQ(board->rows, 2);
    T_EQ(board->cols, 3);
    T_ASSERT(board->displayed_clients & 1u);
    cell = G_MultiboardCell(board, 0, 0);
    T_ASSERT(cell);
    T_ASSERT(cell->show_value);
    T_ASSERT(!cell->show_icon);
    T_FEQ(cell->width, 0.08f, 0.0001f);
    cell = G_MultiboardCell(board, 0, 1);
    T_ASSERT(cell);
    T_STREQ(cell->value, "12");
    T_ASSERT(cell->value_color_set);
    T_EQ(cell->value_color.r, 255);
    T_EQ(cell->value_color.g, 200);
    T_FEQ(cell->width, 0.05f, 0.0001f);
    T_ASSERT(cell->show_icon);
    T_ASSERT(strstr(cell->icon, "BTNHero.blp"));

    stale = G_MultiboardGetItem(board, 0, 1);
    T_ASSERT(stale);
    G_FreeMultiboard(board);
    T_ASSERT(stale->board < 0);
    T_NULL(G_MultiboardItemBoard(stale));
    G_MultiboardReleaseItem(stale);

    T_ASSERT(run_test_jass(
        "globals\n"
        "  multiboard mb = null\n"
        "  multiboarditem a = null\n"
        "  multiboarditem b = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set mb = CreateMultiboard()\n"
        "  call MultiboardSetRowCount(mb, 1)\n"
        "  call MultiboardSetColumnCount(mb, 1)\n"
        "  set a = MultiboardGetItem(mb, 0, 0)\n"
        "  set b = MultiboardGetItem(mb, 0, 0)\n"
        "  call BJassAssert(a != null and b != null and a != b, \"distinct item views\")\n"
        "  call MultiboardSetItemValue(a, \"A\")\n"
        "  call MultiboardReleaseItem(a)\n"
        "  call MultiboardReleaseItem(b)\n"
        "  call DestroyMultiboard(mb)\n"
        "  call MultiboardSetItemValue(a, \"gone\")\n"
        "endfunction\n"));
    currentplayer = saved;
}

/* Fills a rows x cols board with "r<row>c<col>" values; icon_row gets an icon in every cell. False when a cell the
 * board should have is missing. */
static bool mb_fill_board(multiboard_t *board, uint32_t rows, uint32_t cols, int32_t icon_row) {
    G_MultiboardSetRowCount(board, (int32_t)rows);
    G_MultiboardSetColumnCount(board, (int32_t)cols);
    FOR_LOOP(r, rows) FOR_LOOP(c, cols) {
        struct gmultiboardcell_s *cell = G_MultiboardCell(board, (int32_t)r, (int32_t)c);
        if (!cell) return false;
        snprintf(cell->value, sizeof(cell->value), "r%uc%u", (unsigned)r, (unsigned)c);
        cell->show_icon = (int32_t)r == icon_row;
        if (cell->show_icon) strlcpy(cell->icon, "ReplaceableTextures\\CommandButtons\\BTNHero.blp", sizeof(cell->icon));
    }
    return true;
}

/* DotA 6.78c's stats board is 29 rows x 21 columns with hero icons on one row. The whole board must reach the client
 * in one layer message whose frame numbers stay inside the client's per-layer frame table; empty cells draw nothing. */
TEST(wc3_multiboard, large_board_reaches_the_client_within_the_layer) {
    edict_t *viewer = &g_edicts[0];
    multiboard_t *board;
    mbCaptureSaved_t saved;
    setup_test_world();
    G_SetClientConnected(viewer, true);
    board = G_AllocMultiboard();
    T_NOT_NULL(board);
    if (!board || !mb_fill_board(board, 29, 21, 1)) { T_ASSERT(false); return; }
    G_MultiboardCell(board, 0, 0)->value[0] = '\0';
    G_SetMultiboardDisplayed(board, NULL, true);
    saved = mb_install_capture();
    mb_wanted = "r28c20";
    UI_WriteMultiboard(viewer);
    mb_wanted = NULL;
    mb_restore_capture(saved);
    T_EQ(mb_layouts_on(WC3_LAYER_MULTIBOARD), 1u);
    T_EQ(mb_wanted_seen, 1u);
    T_EQ(mb_string_frames, 29u * 21u); /* the title plus every cell but the empty one */
    T_ASSERT(mb_highest_frame < MAX_LAYOUT_OBJECTS);
    T_EQ(mb_unicast_count, 1u);
}

/* A board needing more frames than one layer holds (40 x 40 with an icon in every cell) still sends one layer whose
 * frame numbers fit the client's table, starting from the first row. */
TEST(wc3_multiboard, board_beyond_the_layer_budget_keeps_frames_inside_the_table) {
    edict_t *viewer = &g_edicts[0];
    multiboard_t *board;
    mbCaptureSaved_t saved;
    setup_test_world();
    G_SetClientConnected(viewer, true);
    board = G_AllocMultiboard();
    T_NOT_NULL(board);
    if (!board || !mb_fill_board(board, 40, 40, -1)) { T_ASSERT(false); return; }
    FOR_LOOP(r, 40u) FOR_LOOP(c, 40u) {
        struct gmultiboardcell_s *cell = G_MultiboardCell(board, (int32_t)r, (int32_t)c);
        cell->show_icon = true;
        strlcpy(cell->icon, "ReplaceableTextures\\CommandButtons\\BTNHero.blp", sizeof(cell->icon));
    }
    G_SetMultiboardDisplayed(board, NULL, true);
    saved = mb_install_capture();
    mb_wanted = "r0c0";
    UI_WriteMultiboard(viewer);
    mb_wanted = NULL;
    mb_restore_capture(saved);
    T_EQ(mb_layouts_on(WC3_LAYER_MULTIBOARD), 1u);
    T_EQ(mb_wanted_seen, 1u);
    T_ASSERT(mb_highest_frame < MAX_LAYOUT_OBJECTS);
    T_ASSERT(mb_highest_frame > MAX_LAYOUT_OBJECTS - 3);
}

/* Cells live in per-board storage sized rows x cols; a save carries every cell of a large board, and an item view
 * into its last cell still resolves after load. */
TEST(wc3_save, large_multiboard_round_trips) {
    PATHSTR filename;
    multiboard_t *board, *empty;
    multiboardItem_t *item;
    struct gmultiboardcell_s *cell;
    strlcpy(filename, Test_TempPath("wc3-multiboard-large-save.bin"), sizeof(filename));
    setup_test_world();
    board = G_AllocMultiboard();
    empty = G_AllocMultiboard();
    T_NOT_NULL(board);
    T_NOT_NULL(empty);
    if (!board || !empty || !mb_fill_board(board, 29, 31, 28)) { T_ASSERT(false); return; }
    strlcpy(board->title, "Warlock", sizeof(board->title));
    cell = G_MultiboardCell(board, 28, 30);
    cell->width = 0.04f;
    cell->value_color = MAKE(color32_t, 255, 200, 0, 255);
    cell->value_color_set = true;
    item = G_MultiboardGetItem(board, 28, 30);
    T_NOT_NULL(item);
    T_ASSERT(WriteGame(filename));

    G_MultiboardSetRowCount(board, 1);
    G_MultiboardSetColumnCount(board, 1);
    G_FreeMultiboard(empty);
    T_ASSERT(ReadGame(filename));

    board = &level.multiboards[0];
    T_ASSERT(board->inuse);
    T_STREQ(board->title, "Warlock");
    T_EQ(board->rows, 29u);
    T_EQ(board->cols, 31u);
    T_ASSERT(level.multiboards[1].inuse);
    T_EQ(level.multiboards[1].rows, 0u);
    T_NULL(G_MultiboardCell(&level.multiboards[1], 0, 0));
    {
        uint32_t wrong = 0;
        FOR_LOOP(r, 29u) FOR_LOOP(c, 31u) {
            char want[16];
            cell = G_MultiboardCell(board, (int32_t)r, (int32_t)c);
            snprintf(want, sizeof(want), "r%uc%u", (unsigned)r, (unsigned)c);
            if (!cell || strcmp(cell->value, want) || cell->show_icon != (r == 28)) wrong++;
        }
        T_EQ(wrong, 0u);
    }
    cell = G_MultiboardCell(board, 28, 30);
    T_NOT_NULL(cell);
    if (cell) {
        T_ASSERT(strstr(cell->icon, "BTNHero.blp"));
        T_FEQ(cell->width, 0.04f, 0.0001f);
        T_ASSERT(cell->value_color_set);
        T_EQ(cell->value_color.g, 200);
    }
    item = &level.multiboard_items[0];
    T_ASSERT(item->inuse);
    T_EQ(G_MultiboardItemBoard(item), board);
    T_EQ(item->row, 28);
    T_EQ(item->col, 30);
    remove(filename);
}

/* An unused registry slot owns no cells; a save claiming a size for one is rejected instead of sizing a dead board. */
TEST(wc3_save, multiboard_unused_slot_with_a_size_is_rejected) {
    PATHSTR filename;
    strlcpy(filename, Test_TempPath("wc3-multiboard-unused-size.bin"), sizeof(filename));
    setup_test_world();
    level.multiboards[3].rows = 2; /* cols stay 0: no cells follow, only the size is wrong */
    T_ASSERT(WriteGame(filename));
    T_ASSERT(!ReadGame(filename));
    level.multiboards[3].rows = 0;
    remove(filename);
}

TEST(wc3_api, multiboard_display_uses_client_slot_for_mapped_player) {
    multiboard_t *board;
    setup_test_world();
    game.clients[0].ps.number = 1;
    game.clients[1].ps.number = 0;
    board = G_AllocMultiboard();
    G_SetMultiboardDisplayed(board, &game.clients[1].ps, true);
    G_SetMultiboardMinimized(board, &game.clients[1].ps, true);
    T_ASSERT(board->displayed_clients & (1u << 1));
    T_ASSERT(!(board->displayed_clients & 1u));
    T_ASSERT(board->minimized_clients & (1u << 1));
    T_ASSERT(G_IsMultiboardDisplayed(board, &game.clients[1].ps));
    T_ASSERT(!G_IsMultiboardDisplayed(board, &game.clients[0].ps));
    T_ASSERT(G_IsMultiboardMinimized(board, &game.clients[1].ps));
}

TEST(wc3_api, multiboard_one_visible_board_per_client_and_suppression) {
    multiboard_t *first, *second;
    player_t *saved = currentplayer;
    setup_test_world();
    first = G_AllocMultiboard();
    second = G_AllocMultiboard();
    T_ASSERT(first && second);
    G_SetMultiboardDisplayed(first, &game.clients[0].ps, true);
    G_SetMultiboardDisplayed(first, &game.clients[1].ps, true);
    T_ASSERT(G_VisibleMultiboard(0) == first);
    T_ASSERT(G_VisibleMultiboard(1) == first);
    G_SetMultiboardDisplayed(second, &game.clients[0].ps, true);
    T_ASSERT(G_VisibleMultiboard(0) == second);
    T_ASSERT(G_VisibleMultiboard(1) == first);
    T_ASSERT(!G_IsMultiboardDisplayed(first, &game.clients[0].ps));
    G_SuppressMultiboardDisplay(&game.clients[0].ps, true);
    T_NULL(G_VisibleMultiboard(0));
    T_ASSERT(G_VisibleMultiboard(1) == first);
    G_SuppressMultiboardDisplay(&game.clients[0].ps, false);
    T_ASSERT(G_VisibleMultiboard(0) == second);
    G_FreeMultiboard(second);
    T_NULL(G_VisibleMultiboard(0));
    T_ASSERT(G_VisibleMultiboard(1) == first);
    currentplayer = saved;
}

TEST(wc3_api, multiboard_display_queries_and_suppress_native) {
    player_t *saved = currentplayer;
    setup_test_world();
    currentplayer = NULL;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  multiboard mb = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set mb = CreateMultiboard()\n"
        "  call MultiboardDisplay(mb, true)\n"
        "  call BJassAssert(IsMultiboardDisplayed(mb), \"displayed\")\n"
        "  call MultiboardSuppressDisplay(true)\n"
        "  call BJassAssert(IsMultiboardDisplayed(mb), \"suppression keeps requested display\")\n"
        "  call MultiboardSuppressDisplay(false)\n"
        "  call MultiboardDisplay(mb, false)\n"
        "  call BJassAssert(not IsMultiboardDisplayed(mb), \"hidden\")\n"
        "endfunction\n"));
    T_ASSERT(!level.multiboard_suppressed_clients);
    currentplayer = saved;
}

static int mb_image_index(cstring_t name) {
    if (!name || !*name) return 0;
    for (uint32_t i = 1; i < MAX_IMAGES; i++) if (mb_images[i][0] && !strcmp(mb_images[i], name)) return (int)i;
    for (uint32_t i = 1; i < MAX_IMAGES; i++) {
        if (mb_images[i][0]) continue;
        snprintf(mb_images[i], sizeof(mb_images[i]), "%s", name);
        return (int)i;
    }
    return 0;
}
static cstring_t mb_configstring(uint32_t index) {
    return index > CS_IMAGES && index < CS_IMAGES + MAX_IMAGES ? mb_images[index - CS_IMAGES] : "";
}
static cstring_t mb_image(uint32_t index) { return index && index < MAX_IMAGES ? mb_images[index] : ""; }

typedef struct {
    int (*image)(cstring_t);
    cstring_t (*configstring)(uint32_t);
    stbIniCache_t theme;
} mbSkinSaved_t;

/* The fixture skin gives every Multiboard* key its own path, so a written image names the key it came from. The HUD
 * is reset first so no image index a former test registered keeps its old name. */
static mbSkinSaved_t mb_load_skin(void) {
    mbSkinSaved_t saved = { game_test_media.ImageIndex, gi.GetConfigstring, game.config.theme };
    memset(mb_images, 0, sizeof(mb_images));
    game_test_media.ImageIndex = mb_image_index;
    gi.GetConfigstring = mb_configstring;
    memset(&game.config.theme, 0, sizeof(game.config.theme));
    T_ASSERT(Stb_IniCacheLoad(&game.config.theme, "UI\\war3skins.txt"));
    UI_ResetHud();
    return saved;
}

static void mb_unload_skin(mbSkinSaved_t saved) {
    UI_ResetHud();
    Stb_IniCacheFree(&game.config.theme);
    game.config.theme = saved.theme;
    game_test_media.ImageIndex = saved.image;
    gi.GetConfigstring = saved.configstring;
}

/* The board a map script shows every player: title "Kills", one row whose second cell reads "12". */
#define MB_KILLS_SCRIPT(extra) \
    "function main takes nothing returns nothing\n" \
    "  local multiboard mb = CreateMultiboard()\n" \
    "  call MultiboardSetTitleText(mb, \"Kills\")\n" \
    "  call MultiboardSetRowCount(mb, 1)\n" \
    "  call MultiboardSetColumnCount(mb, 2)\n" \
    "  call MultiboardSetItemsStyle(mb, true, false)\n" \
    "  call MultiboardSetItemValue(MultiboardGetItem(mb, 0, 1), \"12\")\n" \
    "  call MultiboardDisplay(mb, true)\n" extra \
    "endfunction\n"

/* `minimize` adds the script's own MultiboardMinimize. */
static multiboard_t *mb_kills_board(bool minimize) {
    T_ASSERT(run_test_jass(minimize ? MB_KILLS_SCRIPT("  call MultiboardMinimize(mb, true)\n") : MB_KILLS_SCRIPT("")));
    return G_VisibleMultiboard(0);
}

/* Retail's minimize button folds the board to its title strip for the player who clicks it and turns its up arrow
 * into a down arrow (war3skins MultiboardMaximizeButton*); a second click unfolds it. The click reaches the game as the
 * button's own command through the real client-command dispatcher. */
TEST(wc3_multiboard, minimize_button_folds_the_board_for_the_clicker_only) {
    cstring_t click[] = { "multiboard_minimize" };
    mbSkinSaved_t skin;
    mbCaptureSaved_t saved;
    multiboard_t *board;

    setup_test_world();
    skin = mb_load_skin();
    G_SetClientConnected(&g_edicts[0], true);
    G_SetClientConnected(&g_edicts[1], true);
    board = mb_kills_board(false);
    T_NOT_NULL(board);
    if (!board) { mb_unload_skin(skin); return; }

    saved = mb_install_capture();
    UI_WriteMultiboard(&g_edicts[0]);
    T_ASSERT(mb_text_seen_on(WC3_LAYER_MULTIBOARD, "Kills"));
    T_ASSERT(mb_text_seen_on(WC3_LAYER_MULTIBOARD, "12"));
    T_STREQ(mb_button_click, "multiboard_minimize");
    T_ASSERT(strstr(mb_image(mb_button_art), "multiboard-up-enabled"));
    T_EQ(mb_backdrops, 2u); /* title strip and body */

    globals.ClientCommand(&g_edicts[0], 1, click);
    T_ASSERT(G_IsMultiboardMinimized(board, &game.clients[0].ps));
    T_ASSERT(!G_IsMultiboardMinimized(board, &game.clients[1].ps));
    T_ASSERT(level.multiboard_dirty_clients & 1u);
    mb_reset_capture();
    UI_WriteMultiboard(&g_edicts[0]);
    T_ASSERT(mb_text_seen_on(WC3_LAYER_MULTIBOARD, "Kills"));
    T_ASSERT(!mb_text_seen_on(WC3_LAYER_MULTIBOARD, "12"));
    T_ASSERT(strstr(mb_image(mb_button_art), "multiboard-down-enabled"));
    T_EQ(mb_backdrops, 1u); /* the title strip alone */

    /* The other player's board stays open. */
    mb_reset_capture();
    UI_WriteMultiboard(&g_edicts[1]);
    T_ASSERT(mb_text_seen_on(WC3_LAYER_MULTIBOARD, "12"));
    T_ASSERT(strstr(mb_image(mb_button_art), "multiboard-up-enabled"));

    globals.ClientCommand(&g_edicts[0], 1, click);
    T_ASSERT(!G_IsMultiboardMinimized(board, &game.clients[0].ps));
    mb_reset_capture();
    UI_WriteMultiboard(&g_edicts[0]);
    T_ASSERT(mb_text_seen_on(WC3_LAYER_MULTIBOARD, "12"));
    T_ASSERT(strstr(mb_image(mb_button_art), "multiboard-up-enabled"));
    mb_restore_capture(saved);
    mb_unload_skin(skin);
}

/* MultiboardMinimize from a script folds the board the same way and the scheduler re-authors it. */
TEST(wc3_multiboard, script_minimize_folds_the_board_through_the_scheduler) {
    mbSkinSaved_t skin;
    mbCaptureSaved_t saved;

    setup_test_world();
    skin = mb_load_skin();
    G_SetClientConnected(&g_edicts[0], true);
    level.started = level.scriptsStarted = true;
    saved = mb_install_capture();
    T_NOT_NULL(mb_kills_board(true));
    T_ASSERT(level.multiboard_dirty_clients & 1u);
    globals.RunFrame();
    T_ASSERT(!(level.multiboard_dirty_clients & 1u));
    T_EQ(mb_layouts_on(WC3_LAYER_MULTIBOARD), 1);
    T_ASSERT(mb_text_seen_on(WC3_LAYER_MULTIBOARD, "Kills"));
    T_ASSERT(!mb_text_seen_on(WC3_LAYER_MULTIBOARD, "12"));
    T_ASSERT(strstr(mb_image(mb_button_art), "multiboard-down-enabled"));
    mb_restore_capture(saved);
    mb_unload_skin(skin);
}

/* With no map board the button folds the Team Resources board instead. */
TEST(wc3_multiboard, minimize_button_folds_team_resources_without_a_map_board) {
    cstring_t click[] = { "multiboard_minimize" };
    edict_t *viewer = &g_edicts[0];
    mbSkinSaved_t skin;
    mbCaptureSaved_t saved;

    setup_test_world();
    skin = mb_load_skin();
    G_SetClientConnected(viewer, true);
    mb_grant_advanced(viewer->client, &game.clients[1], true);
    game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 321;
    level.team_resources_collapsed_clients = 0;
    saved = mb_install_capture();
    globals.ClientCommand(viewer, 1, click);
    T_EQ(level.team_resources_collapsed_clients, 1u);
    UI_WriteMultiboard(viewer);
    T_ASSERT(mb_text_seen_on(WC3_LAYER_MULTIBOARD, "Team Resources"));
    T_ASSERT(!mb_text_seen_on(WC3_LAYER_MULTIBOARD, "321"));
    T_ASSERT(strstr(mb_image(mb_button_art), "multiboard-down-enabled"));
    globals.ClientCommand(viewer, 1, click);
    T_EQ(level.team_resources_collapsed_clients, 0u);
    mb_reset_capture();
    UI_WriteMultiboard(viewer);
    T_ASSERT(mb_text_seen_on(WC3_LAYER_MULTIBOARD, "321"));
    mb_restore_capture(saved);
    mb_unload_skin(skin);
}

/* A blank unsized separator row (as in retail scoreboards) must not expand the board past the authored columns. */
TEST(wc3_multiboard, blank_unsized_row_does_not_bloat_board_width) {
    edict_t *viewer = &g_edicts[0];
    multiboard_t *board;
    mbCaptureSaved_t saved;
    float const cols_w[4] = { 0.08f, 0.055f, 0.045f, 0.03f };
    float expected_list = (0.08f + 0.055f + 0.045f + 0.03f) * UI_BASE_WIDTH;
    float expected_strip;

    setup_test_world();
    G_SetClientConnected(viewer, true);
    board = G_AllocMultiboard();
    T_NOT_NULL(board);
    if (!board) return;
    strlcpy(board->title, "Leaderboard", sizeof(board->title));
    G_MultiboardSetRowCount(board, 3);
    G_MultiboardSetColumnCount(board, 4);
    FOR_LOOP(r, 3u) FOR_LOOP(c, 4u) {
        struct gmultiboardcell_s *cell = G_MultiboardCell(board, (int32_t)r, (int32_t)c);
        cell->show_icon = false;
        if (r == 1) continue; /* blank separator row, width left 0 */
        cell->width = cols_w[c];
        snprintf(cell->value, sizeof(cell->value), "r%uc%u", (unsigned)r, (unsigned)c);
    }
    G_SetMultiboardDisplayed(board, NULL, true);

    saved = mb_install_capture();
    UI_WriteMultiboard(viewer);
    mb_restore_capture(saved);

    /* Fixture: 0.005 left/right backdrop insets, 0.026 square button, 0.0061 strip overlap. */
    expected_strip = expected_list + 0.010f - 0.026f + 0.0061f;
    T_FEQ(mb_min_strip_width, expected_strip, 0.0005f);
}

/* Engine-side layout tests (games/warcraft-3/tests/test_hud_multiboard.c) lay out what this writes with the real
 * client: client 0's board, titled like BattleShips' "Battle Ships - Normal Play", two rows of `cols` cells each
 * MultiboardSetItemWidth 0.05, written by UI_WriteMultiboard through the server's write hook and left unsent in its
 * multicast buffer. numbers[] receives the written frame numbers in multiboardTestFrame_t order, 0 when not written. */
bool G_TestAuthorMultiboard(uint32_t cols, bool minimized, uint32_t numbers[6]) {
    frameDef_t const *frames[6];
    void (*unicast)(edict_t *) = gi.unicast;
    multiboard_t *board;

    setup_test_world();
    G_ClearMultiboardRegistry();
    G_SetClientConnected(&g_edicts[0], true);
    UI_ResetHud();
    mb_bind_chrome();
    if (!(board = G_AllocMultiboard())) return false;
    snprintf(board->title, sizeof(board->title), "%s", "Battle Ships - Normal Play");
    G_MultiboardSetRowCount(board, 2);
    G_MultiboardSetColumnCount(board, (int32_t)cols);
    FOR_LOOP(i, ARRAY_COUNT(board->cells)) {
        board->cells[i].width = 0.05f;
        board->cells[i].show_icon = false;
        snprintf(board->cells[i].value, sizeof(board->cells[i].value), "%u", (unsigned)i);
    }
    G_SetMultiboardDisplayed(board, NULL, true);
    G_SetMultiboardMinimized(board, NULL, minimized);
    gi.unicast = mb_capture_unicast;
    UI_WriteMultiboard(&g_edicts[0]);
    gi.unicast = unicast;
    frames[0] = &hud.corner;
    frames[1] = hud.multiboard.Multiboard;
    frames[2] = hud.multiboard.MultiboardMinimizeButton;
    frames[3] = hud.multiboard.MultiboardTitleBackdrop;
    frames[4] = hud.multiboard.MultiboardTitle;
    frames[5] = hud.multiboard.MultiboardBackdrop;
    FOR_LOOP(i, 6) numbers[i] = frames[i] ? UI_GetWrittenFrameNumber(frames[i]) : 0;
    return frames[1] != NULL;
}
#endif
