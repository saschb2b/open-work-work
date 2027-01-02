#ifdef BZ_TESTS
/* What the HUD does differently for a player whose game draws Reforged's art (cl_reforged_hud). Off, all stays as
 * 1.29.2 has it. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

static uint32_t rfh_numbers;
static void rfh_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type == PF_UIFRAME && frame && frame->stat == UI_STAT_SELECTION_HEALTH_TEXT) rfh_numbers++;
}
static void rfh_unicast(edict_t *ent) { (void)ent; }
static int rfh_font(cstring_t name, uint32_t size) { (void)name; (void)size; return 1; }

static struct {
    void (*write)(pfWriteType_t, void const *);
    void (*unicast)(edict_t *);
    int (*font)(cstring_t, uint32_t);
} rfh_saved;

static void rfh_begin(void) {
    setup_test_world();
    rfh_saved.write = gi.Write;
    rfh_saved.unicast = gi.unicast;
    rfh_saved.font = game_test_media.FontIndex;
    gi.Write = rfh_write;
    gi.unicast = rfh_unicast;
    game_test_media.FontIndex = rfh_font;
}

static void rfh_end(void) {
    gi.Write = rfh_saved.write;
    gi.unicast = rfh_saved.unicast;
    game_test_media.FontIndex = rfh_saved.font;
    hud.reforged = 0;
    reset_entities();
    setup_test_world();
}

static uint32_t rfh_portrait(void) {
    rfh_numbers = 0;
    UI_WriteSelectedPortraitLayer(g_edicts);
    return rfh_numbers;
}

static uint32_t rfh_panel(edict_t *unit) {
    rfh_numbers = 0;
    UI_SendInfoPanel(g_edicts, &unit, 1);
    return rfh_numbers;
}

TEST(wc3_reforged_hud, the_portrait_numbers_are_written_once_and_over_the_console) {
    edict_t *foot;

    reset_entities();
    rfh_begin();
    g_edicts[0].client = game.clients;
    game.clients[0].ps.number = 0;
    T_NOT_NULL(foot = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 0, 0));
    foot->s.player = 0;
    foot->health.value = foot->health.max_value = 420;
    G_SelectEntity(game.clients, foot);

    hud.reforged = 0;
    T_EQ(rfh_portrait(), 1u);
    T_EQ(rfh_panel(foot), 0u);
    hud.reforged = G_ClientViewBit(game.clients);
    T_EQ(rfh_portrait(), 0u);
    T_EQ(rfh_panel(foot), 1u);
    /* A speaker in the portrait has no numbers under it. */
    game.clients[0].ps.cinematic_portrait = 1;
    T_EQ(rfh_panel(foot), 0u);
    game.clients[0].ps.cinematic_portrait = 0;
    G_DeselectEntity(game.clients, foot);
    rfh_end();
}

static char rfh_key[4];
static color32_t rfh_key_color;
static void rfh_write_key(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame || frame->flags.type != FT_TEXT || !frame->text) return;
    snprintf(rfh_key, sizeof(rfh_key), "%s", frame->text);
    rfh_key_color = frame->color;
}

static cstring_t rfh_button_key(char hotkey, bool disabled) {
    gameCommandButton_t const button = { .command = "move", .art = "a.blp", .hotkey = hotkey, .disabled = disabled,
                                         .active = UINT8_MAX };
    rfh_key[0] = '\0';
    UI_ResetFrameWriteList();
    ui_next_frame_number = 1;
    UI_WriteCommandButtonFrame(&button);
    return rfh_key;
}

TEST(wc3_reforged_hud, a_button_shows_its_key) {
    rfh_begin();
    gi.Write = rfh_write_key;
    UI_SetCurrentClient(game.clients);
    T_STREQ(rfh_button_key('m', false), "");
    hud.reforged = G_ClientViewBit(game.clients);
    T_STREQ(rfh_button_key('m', false), "M");
    T_EQ(rfh_key_color.r, 255);
    T_STREQ(rfh_button_key('Q', true), "Q");
    T_EQ(rfh_key_color.r, 128);
    T_STREQ(rfh_button_key(27, false), "");
    T_STREQ(rfh_button_key(0, false), "");
    UI_SetCurrentClient(NULL);
    rfh_end();
}

static float rfh_cover_width;
static void rfh_write_cover(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type == PF_UIFRAME && frame && frame->flags.type == FT_TEXTURE) rfh_cover_width = frame->size.width;
}

/* The cover lies over the info panel, and Reforged's is black where a training building's queue ends. */
TEST(wc3_reforged_hud, the_inventory_cover_leaves_the_training_panel_free) {
    rfh_begin();
    gi.Write = rfh_write_cover;
    g_edicts[0].client = game.clients;
    G_RefreshInventoryLayer(g_edicts);
    T_ASSERT(fabsf(rfh_cover_width - 0.128f) < 0.0001f);
    hud.reforged = G_ClientViewBit(game.clients);
    G_RefreshInventoryLayer(g_edicts);
    T_ASSERT(0.600f - rfh_cover_width > 0.317f + 0.180f); /* the queue's left edge and its width */
    rfh_end();
}

/* The host's setting laid out a guest's HUD while the game read its own. */
TEST(wc3_reforged_hud, each_player_has_a_choice_of_their_own) {
    cstring_t on[] = { "userinfo", "cl_reforged_hud", "1" }, off[] = { "userinfo", "cl_reforged_hud", "0" };
    edict_t *host = g_edicts, *guest = g_edicts + 1;
    gameClient_t *const kept[] = { host->client, guest->client };

    rfh_begin();
    host->client = game.clients, guest->client = game.clients + 1;
    G_UserinfoCommand(host, 3, on);
    T_ASSERT(UI_ClientReforgedHud(host->client));
    T_ASSERT(!UI_ClientReforgedHud(guest->client));
    T_EQ(host->client->resourcebar.gold, -1); /* written again */
    G_UserinfoCommand(guest, 3, on);
    G_UserinfoCommand(host, 3, off);
    T_ASSERT(!UI_ClientReforgedHud(host->client));
    T_ASSERT(UI_ClientReforgedHud(guest->client));
    rfh_end();
    host->client = kept[0], guest->client = kept[1];
}
#endif
