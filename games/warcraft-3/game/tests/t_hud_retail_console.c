/*
 * t_hud_retail_console.c -- The console HUD as a 1.29.2 capture shows it at the start of a melee game: the
 * inventory cover over an empty selection, the idle-worker button above the console wall, and the upper bar's
 * Quests, Allies and Log buttons.
 */
#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
bool run_test_jass(cstring_t src);

#define HUD_CAP_FRAMES 64 // frames; one console or shortcut layout holds far fewer
#define HUD_CAP_TEXT 64 // bytes; an upper-bar label such as "Quests (|Cfffed312F9|R)"

typedef struct {
    PATHSTR images[8];
    uint32_t image_count, count;
    int32_t layer;
    bool layer_pending;
    uiFrame_t frames[HUD_CAP_FRAMES];
    char text[HUD_CAP_FRAMES][HUD_CAP_TEXT];
    color32_t disabled_color[HUD_CAP_FRAMES]; /* a simple button's disabled label colour, read while written */
    __typeof__(gi.Write) write;
    __typeof__(gi.unicast) unicast;
    int (*image)(cstring_t);
} hudCap_t;
static hudCap_t hcap;

static int hud_cap_image(cstring_t name) {
    if (hcap.image_count < sizeof(hcap.images) / sizeof(hcap.images[0]))
        snprintf(hcap.images[hcap.image_count], sizeof(hcap.images[0]), "%s", name ? name : "");
    return (int)++hcap.image_count;
}

/* Keep every frame of the layer under test, with its label copied: the text pointer dies with the write. */
static void hud_cap_write(pfWriteType_t type, void const *value) {
    if (!value) return;
    if (type == PF_BYTE) {
        int32_t const byte = *(int32_t const *)value;
        if (hcap.layer_pending) hcap.layer = byte, hcap.layer_pending = false;
        else if (byte == svc_layout) hcap.layer_pending = true;
        return;
    }
    if (type != PF_UIFRAME || hcap.count == HUD_CAP_FRAMES) return;
    hcap.frames[hcap.count] = *(uiFrame_t const *)value;
    snprintf(hcap.text[hcap.count], HUD_CAP_TEXT, "%s", hcap.frames[hcap.count].text ? hcap.frames[hcap.count].text : "");
    if (hcap.frames[hcap.count].flags.type == FT_SIMPLEBUTTON && hcap.frames[hcap.count].buffer.data &&
        hcap.frames[hcap.count].buffer.size >= sizeof(uiSimpleButton_t))
        hcap.disabled_color[hcap.count] = ((uiSimpleButton_t const *)hcap.frames[hcap.count].buffer.data)->disabled.fontcolor;
    hcap.count++;
}
static void hud_cap_unicast(edict_t *ent) { (void)ent; }

static void hud_cap_begin(void) {
    memset(hcap.images, 0, sizeof(hcap.images));
    hcap.image_count = hcap.count = 0;
    hcap.layer_pending = false;
    hcap.write = gi.Write; hcap.unicast = gi.unicast; hcap.image = game_test_media.ImageIndex;
    gi.Write = hud_cap_write; gi.unicast = hud_cap_unicast; game_test_media.ImageIndex = hud_cap_image;
}
static void hud_cap_end(void) { gi.Write = hcap.write; gi.unicast = hcap.unicast; game_test_media.ImageIndex = hcap.image; }

/* Labels of the four upper-bar buttons in authored order, read from the console layout just written. */
static uint32_t hud_cap_upper_labels(cstring_t labels[4]) {
    uint32_t found = 0;
    FOR_LOOP(i, hcap.count) {
        if (hcap.frames[i].flags.type != FT_SIMPLEBUTTON || found == 4) continue;
        labels[found++] = hcap.text[i];
    }
    return found;
}

static void hud_write_console(edict_t *ent) {
    UI_WriteStart(LAYER_CONSOLE);
    UI_WriteConsoleBackdrop(ent->client, 0, 12);
    UI_WriteEnd(ent);
}

static void hud_set_humans(uint32_t humans) {
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    FOR_LOOP(i, MAX_PLAYERS) {
        info->players[i].used = i < 4;
        info->players[i].playerType = i < humans ? kPlayerTypeHuman : kPlayerTypeComputer;
    }
}

/* Retail paints the cover, lion emblem included, over the inventory whenever nothing is selected; with no
 * selection the layer used to be sent empty, which left the console's bare item slots showing. */
TEST(wc3_hud_retail, inventory_cover_shows_with_nothing_selected) {
    edict_t *player;

    setup_test_world();
    UI_ResetHud();
    player = &g_edicts[0];
    player->client->ps.race = kPlayerRaceHuman;
    T_NULL(G_GetMainSelectedUnit(player->client));
    hud_cap_begin();
    G_RefreshInventoryLayer(player);
    hud_cap_end();
    T_EQ(hcap.layer, LAYER_INVENTORY);
    T_EQ(hcap.image_count, 1);
    T_STREQ(hcap.images[0], "TestUI\\Textures\\human-inventory-cover.blp");
}

/* The picture lies on 7.5..83.5 by 784..860 pixels of a 1.29.2 capture at 1600x1200 (input-card-grid.j), 2000 to a UI
 * unit: 0.00375, 0.392 and 0.038 square, so it ends 0.005 above the console wall (top 0.435). */
TEST(wc3_hud_retail, idle_worker_button_sits_above_the_console) {
    edict_t *player, *peasant;
    uiFrame_t const *button = NULL;
    UnitProfile_t profile;

    reset_entities();
    setup_test_world();
    UI_ResetHud();
    player = &g_edicts[0];
    peasant = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 96.0f, 96.0f);
    peasant->svflags |= SVF_MONSTER;
    peasant->s.player = 0;
    T_NOT_NULL(peasant->data.UnitProfile);
    profile = *peasant->data.UnitProfile;
    profile.art = "TestUI\\Textures\\solid_white.blp"; // the fixture's peasant has no icon to draw
    peasant->data.UnitProfile = &profile;
    peasant->stand = unit_stand;
    unit_stand(peasant);
    T_ASSERT(G_UnitShowsIdleWorkerShortcut(player->client, peasant));
    hud_cap_begin();
    UI_WriteUnitShortcutLayer(player);
    hud_cap_end();
    FOR_LOOP(i, hcap.count) if (hcap.frames[i].flags.type == FT_COMMANDBUTTON) button = &hcap.frames[i];
    T_NOT_NULL(button);
    T_FEQ(button->size.width, 0.0380f, 0.0002f);
    T_FEQ(button->size.height, 0.0380f, 0.0002f);
    T_FEQ((float)button->points.x[FPP_MIN].offset / UI_FRAMEPOINT_SCALE, 0.00375f, 0.0002f);
    T_FEQ(-(float)button->points.y[FPP_MIN].offset / UI_FRAMEPOINT_SCALE, 0.3920f, 0.0002f);
}

/* Retail frames the idle count in the skin's CommandButtonNumberOverlay box, flush in the button's bottom-right
 * corner, with the digit centred in it. The box and the digit are those of a command button (input-card-grid.j). */
TEST(wc3_hud_retail, idle_worker_count_sits_in_the_number_overlay_box) {
    edict_t *player, *peasant;
    uiFrame_t const *button = NULL, *box = NULL, *count = NULL;
    UnitProfile_t profile;
    uint32_t box_index = 0;
    stbIniCache_t saved_theme;

    reset_entities();
    setup_test_world();
    UI_ResetHud();
    player = &g_edicts[0];
    peasant = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 96.0f, 96.0f);
    peasant->svflags |= SVF_MONSTER;
    peasant->s.player = 0;
    profile = *peasant->data.UnitProfile;
    profile.art = "TestUI\\Textures\\solid_white.blp";
    peasant->data.UnitProfile = &profile;
    peasant->stand = unit_stand;
    unit_stand(peasant);
    saved_theme = game.config.theme;
    memset(&game.config.theme, 0, sizeof(game.config.theme));
    T_ASSERT(Stb_IniCacheLoad(&game.config.theme, "UI\\war3skins.txt"));
    hud_cap_begin();
    UI_WriteUnitShortcutLayer(player);
    hud_cap_end();
    Stb_IniCacheFree(&game.config.theme);
    game.config.theme = saved_theme;
    /* The skin key is resolved for the recipient before it is registered: a proxy frame's image is a file path,
     * and the bare key registered before named no file, so the box never drew. */
    FOR_LOOP(i, hcap.image_count)
        if (!strcmp(hcap.images[i], "TestUI\\Textures\\panel_border_32x32.blp")) box_index = i + 1;
    T_ASSERT(box_index);
    FOR_LOOP(i, hcap.count) {
        if (hcap.frames[i].flags.type == FT_COMMANDBUTTON) button = &hcap.frames[i];
        if (hcap.frames[i].flags.type == FT_TEXTURE && hcap.frames[i].tex.index == box_index) box = &hcap.frames[i];
        if (hcap.frames[i].flags.type == FT_TEXT && !strcmp(hcap.text[i], "1")) count = &hcap.frames[i];
    }
    T_NOT_NULL(button);
    T_NOT_NULL(box);
    T_NOT_NULL(count);
    uiFrame_t const *const parts[] = { box, count };
    FOR_LOOP(i, 2) {
        uiFramePoint_t const *x = &parts[i]->points.x[FPP_MAX], *y = &parts[i]->points.y[FPP_MAX];
        T_EQ(parts[i]->parent, button->number);
        T_FEQ(parts[i]->size.width, 0.0160f, 0.0002f);
        T_FEQ(parts[i]->size.height, 0.0160f, 0.0002f);
        T_ASSERT(x->used && y->used);
        T_EQ(x->relativeTo, UI_PARENT);
        T_EQ(y->relativeTo, UI_PARENT);
        T_EQ(x->offset, 0);
        T_EQ(y->offset, 0);
    }
}

/* A melee game alone has no quests and nobody to ally with: retail greys Quests and Allies (their DisabledText,
 * without a hotkey) and names F12 "Log", the message log a single player gets instead of chat. */
TEST(wc3_hud_retail, upper_bar_alone_without_quests_greys_quests_and_allies_and_shows_log) {
    edict_t *player;
    cstring_t labels[4] = { 0 };

    setup_test_world();
    UI_ResetHud();
    UI_LoadHudConsole();
    T_NOT_NULL(hud.upper.UpperButtonBarFrame);
    player = &g_edicts[0];
    hud_set_humans(1);
    T_ASSERT(G_IsSinglePlayer());
    hud_cap_begin();
    hud_write_console(player);
    hud_cap_end();
    T_EQ(hud_cap_upper_labels(labels), 4);
    T_STREQ(labels[0], UI_GetString("QUESTS"));
    T_STREQ(labels[1], UI_GetString("KEY_MENU"));
    T_STREQ(labels[2], UI_GetString("ALLIES"));
    T_STREQ(labels[3], UI_GetString("KEY_LOG"));
    T_STREQ(hud.upper.UpperButtonBarQuestsButton->OnClick, "");
    T_STREQ(hud.upper.UpperButtonBarAlliesButton->OnClick, "");
    T_STREQ(hud.upper.UpperButtonBarChatButton->OnClick, "log");
    /* UpperButtonBarButtonDisabledTextTemplate's FontColor 0.4 0.4 0.4: the greyed label retail draws. */
    FOR_LOOP(i, hcap.count) {
        if (hcap.frames[i].flags.type != FT_SIMPLEBUTTON) continue;
        T_EQ(hcap.disabled_color[i].r, 102);
        T_EQ(hcap.disabled_color[i].g, 102);
        T_EQ(hcap.disabled_color[i].b, 102);
        break;
    }
}

/* Retail FDF writes most colours with three components ("FontColor 0.4 0.4 0.4,"); the fourth is opaque. */
TEST(wc3_hud_retail, fdf_colour_without_alpha_is_opaque) {
    char text[] = "String \"HudRetailRgbColour\" {\n    FontColor 0.4 0.4 0.4,\n}\n"
                  "String \"HudRetailRgbaColour\" {\n    FontColor 1.0 1.0 1.0 0.5,\n}\n";
    frameDef_t const *rgb, *rgba;

    T_ASSERT(UI_ParseFDF_Buffer("t_hud_retail_console.fdf", text));
    rgb = UI_FindFrame("HudRetailRgbColour"); rgba = UI_FindFrame("HudRetailRgbaColour");
    T_NOT_NULL(rgb);
    T_NOT_NULL(rgba);
    T_EQ(rgb->Font.Color.r, 102);
    T_EQ(rgb->Font.Color.a, 255);
    T_EQ(rgba->Font.Color.a, 127);
}

/* With another human and a quest, every button is live and F12 is chat again. */
TEST(wc3_hud_retail, upper_bar_with_players_and_a_quest_enables_every_button) {
    edict_t *player;
    cstring_t labels[4] = { 0 };

    setup_test_world();
    UI_ResetHud();
    UI_LoadHudConsole();
    player = &g_edicts[0];
    hud_set_humans(2);
    T_ASSERT(!G_IsSinglePlayer());
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n  call CreateQuest()\nendfunction\n"));
    hud_cap_begin();
    hud_write_console(player);
    hud_cap_end();
    T_EQ(hud_cap_upper_labels(labels), 4);
    T_STREQ(labels[0], UI_GetString("KEY_QUESTS"));
    T_STREQ(labels[2], UI_GetString("KEY_ALLIES"));
    T_STREQ(labels[3], UI_GetString("KEY_CHAT"));
    T_STREQ(hud.upper.UpperButtonBarQuestsButton->OnClick, "quests");
    T_STREQ(hud.upper.UpperButtonBarAlliesButton->OnClick, "allies");
}

/* A quest created mid-game re-authors the console through the per-frame pass, so Quests lights up. */
TEST(wc3_hud_retail, quest_created_later_relights_quests_through_the_frame_pass) {
    edict_t *player;
    cstring_t labels[4] = { 0 };

    setup_test_world();
    UI_ResetHud();
    UI_LoadHudConsole();
    player = &g_edicts[0];
    hud_set_humans(1);
    G_SetClientConnected(player, true);
    G_UpdateClientResourceBars();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n  call CreateQuest()\nendfunction\n"));
    hud_cap_begin();
    G_UpdateClientResourceBars();
    hud_cap_end();
    T_EQ(hud_cap_upper_labels(labels), 4);
    T_STREQ(labels[0], UI_GetString("KEY_QUESTS"));
}

#endif
