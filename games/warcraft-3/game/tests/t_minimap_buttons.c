/* The five native buttons right of the minimap (docs/games/warcraft-3/minimap-buttons.md): the console write
 * authors them with the recipient's war3skins.txt art and GlobalStrings tooltips, and the ally-colour button
 * cycles the player's minimap ally-colour filter and re-authors its own art. */
#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "../g_minimap_markers.h"

bool run_test_jass(cstring_t src);

typedef struct {
    float x, y, w, h;
    char onclick[64], tooltip[256];
    uint32_t normal, pushed, disabled;
} mmButtonCap_t;

typedef struct {
    PATHSTR images[MAX_IMAGES];
    mmButtonCap_t all[16], *buttons; /* every console SIMPLEBUTTON; buttons = the last five */
    uint32_t count, console_layouts;
    bool layer_pending, in_console;
    stbIniCache_t saved_theme;
    __typeof__(gi.Write) write;
    __typeof__(gi.unicast) unicast;
    int (*image)(cstring_t);
} mmCap_t;
static mmCap_t mm;

static int mm_image_index(cstring_t name) {
    if (!name || !*name) return 0;
    for (uint32_t i = 1; i < MAX_IMAGES; i++) if (mm.images[i][0] && !strcmp(mm.images[i], name)) return (int)i;
    for (uint32_t i = 1; i < MAX_IMAGES; i++) {
        if (mm.images[i][0]) continue;
        snprintf(mm.images[i], sizeof(mm.images[i]), "%s", name);
        return (int)i;
    }
    return 0;
}

/* Keep each console write's SIMPLEBUTTON frames: rect, click command, tooltip and the three state textures. */
static void mm_write(pfWriteType_t type, void const *value) {
    if (!value) return;
    if (type == PF_BYTE) {
        int32_t byte = *(int32_t const *)value;
        if (mm.layer_pending) {
            mm.layer_pending = false;
            mm.in_console = byte == LAYER_CONSOLE;
            if (mm.in_console) mm.console_layouts++, mm.count = 0;
        } else if (byte == svc_layout) mm.layer_pending = true;
        return;
    }
    uiFrame_t const *frame = value;
    if (type != PF_UIFRAME || !mm.in_console || frame->flags.type != FT_SIMPLEBUTTON || mm.count == 16) return;
    uiSimpleButton_t const *data = frame->buffer.data;
    mmButtonCap_t *out = &mm.all[mm.count++];
    *out = (mmButtonCap_t){
        .x = frame->points.x[FPP_MIN].offset / (float)UI_FRAMEPOINT_SCALE,
        .y = -frame->points.y[FPP_MIN].offset / (float)UI_FRAMEPOINT_SCALE,
        .w = frame->size.width, .h = frame->size.height,
        .normal = data ? data->normal.texture : 0,
        .pushed = data ? data->pushed.texture : 0,
        .disabled = data ? data->disabled.texture : 0,
    };
    snprintf(out->onclick, sizeof(out->onclick), "%s", frame->onclick ? frame->onclick : "");
    snprintf(out->tooltip, sizeof(out->tooltip), "%s", frame->tooltip ? frame->tooltip : "");
}
static void mm_unicast(edict_t *ent) { (void)ent; mm.in_console = false; }

static bool mm_art(uint32_t image, cstring_t needle) {
    return image && image < MAX_IMAGES && strstr(mm.images[image], needle) != NULL;
}

static void mm_setup(void) {
    mm.write = gi.Write; mm.unicast = gi.unicast; mm.image = game_test_media.ImageIndex;
    mm.saved_theme = game.config.theme;
    memset(mm.images, 0, sizeof(mm.images));
    mm.count = mm.console_layouts = 0;
    mm.layer_pending = mm.in_console = false;
    gi.Write = mm_write; gi.unicast = mm_unicast; game_test_media.ImageIndex = mm_image_index;
    memset(&game.config.theme, 0, sizeof(game.config.theme));
    T_ASSERT(Stb_IniCacheLoad(&game.config.theme, "UI\\war3skins.txt"));
    G_SetCreepCampMarkersShown(-1, true); /* the camp switch is per-process state other tests may leave off */
    UI_ResetHud();
    UI_LoadHudConsole();
}

static void mm_teardown(void) {
    G_SetCreepCampMarkersShown(-1, true);
    UI_ResetHud();
    Stb_IniCacheFree(&game.config.theme);
    game.config.theme = mm.saved_theme;
    gi.Write = mm.write; gi.unicast = mm.unicast; game_test_media.ImageIndex = mm.image;
}

static void mm_write_console(edict_t *ent) {
    UI_WriteStart(LAYER_CONSOLE);
    UI_WriteConsoleBackdrop(ent->client, 10, 20);
    UI_WriteMinimapFrame();
    UI_WriteEnd(ent);
}

/* Rects measured from a 2560x1440 retail 1.29.2 capture: 2400 px per UI unit, the 4:3 area 320 px in. The five
 * follow the ConsoleUI tree, whose UpperButtonBar SIMPLEBUTTONs come first. */
static void mm_assert_rects(void) {
    float const tops[] = { 0.4567f, 0.4788f, 0.5008f, 0.5229f, 0.5504f };
    T_ASSERT(mm.count >= 5);
    mm.buttons = mm.all + (mm.count >= 5 ? mm.count - 5 : 0);
    FOR_LOOP(i, 5) {
        T_ASSERT(fabsf(mm.buttons[i].x - 0.1548f) < 0.0005f);
        T_ASSERT(fabsf(mm.buttons[i].y - tops[i]) < 0.0005f);
        T_ASSERT(fabsf(mm.buttons[i].w - 0.0225f) < 0.0001f);
        T_ASSERT(fabsf(mm.buttons[i].h - 0.0204f) < 0.0001f);
    }
}

TEST(wc3_minimap_buttons, console_write_authors_five_buttons_with_race_skin_art) {
    edict_t *ent = &g_edicts[0];
    gameClient_t *client = ent->client;
    mm_setup();
    client->connected = true;
    client->ps.race = kPlayerRaceOrc;
    client->ps.stats[WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR] = WC3_MINIMAP_ALLY_COLOR_MINIMAP; /* a game's start state */
    mm_write_console(ent);
    mm_assert_rects();

    /* Signal: the race section overrides Default; it enters the existing signal overlay. */
    T_ASSERT(mm_art(mm.buttons[0].normal, "orc-minimap-signal.blp"));
    T_ASSERT(mm_art(mm.buttons[0].pushed, "minimap-signal-down.blp"));
    T_ASSERT(mm_art(mm.buttons[0].disabled, "minimap-signal-disabled.blp"));
    T_STREQ(mm.buttons[0].onclick, "signal");
    /* Terrain has no toggle yet: its current state, drawn disabled. */
    T_ASSERT(mm_art(mm.buttons[1].disabled, "minimap-terrain-active-disabled.blp"));
    T_STREQ(mm.buttons[1].onclick, "");
    /* Creep camps are shown by default: the Active art, live. */
    T_ASSERT(mm_art(mm.buttons[3].normal, "minimap-creep-active.blp"));
    T_STREQ(mm.buttons[3].onclick, "creepcamps");
    T_ASSERT(mm_art(mm.buttons[4].normal, "formation-on.blp"));
    T_ASSERT(mm_art(mm.buttons[4].pushed, "formation-on-down.blp"));
    T_ASSERT(mm_art(mm.buttons[4].disabled, "formation-on-disabled.blp"));
    T_STREQ(mm.buttons[4].onclick, "formation"); /* formation movement is on by default (t_formation.c) */
    /* Minimap ally colours (mode 1), the start state, is the Inactive art, as 1.29.2 shows it (#824). */
    T_ASSERT(mm_art(mm.buttons[2].normal, "minimap-ally-inactive.blp"));
    T_ASSERT(mm_art(mm.buttons[2].pushed, "minimap-ally-inactive-down.blp"));
    T_STREQ(mm.buttons[2].onclick, "allycolors");
    T_STREQ(mm.buttons[2].tooltip, "Fixture Ally Color Mode\nFixture cycles three color modes.");
    /* The fixture's GlobalStrings has no signal strings: no invented tooltip. */
    T_STREQ(mm.buttons[0].tooltip, "");
    mm_teardown();
}

TEST(wc3_minimap_buttons, ally_colors_command_cycles_filter_and_rewrites_button_art) {
    edict_t *ent = &g_edicts[0];
    gameClient_t *client = ent->client;
    cstring_t const art[] = { "minimap-ally-inactive.blp", "minimap-ally-active.blp", "minimap-ally-off.blp" };
    uint32_t const mode[] = { WC3_MINIMAP_ALLY_COLOR_MINIMAP, WC3_MINIMAP_ALLY_COLOR_WORLD,
                              WC3_MINIMAP_ALLY_COLOR_PLAYERS };
    mm_setup();
    client->connected = true;
    client->ps.race = kPlayerRaceHuman;
    client->ps.stats[WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR] = WC3_MINIMAP_ALLY_COLOR_PLAYERS;
    FOR_LOOP(i, 3) {
        mm.console_layouts = 0;
        G_ClientCommand(ent, 1, (cstring_t[]){ "allycolors" });
        T_EQ(client->ps.stats[WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR], mode[i]);
        T_EQ(mm.console_layouts, 1);
        mm_assert_rects();
        T_ASSERT(mm_art(mm.buttons[2].normal, art[i]));
    }
    mm_teardown();
}

TEST(wc3_minimap_buttons, script_filter_change_rewrites_button_art_on_next_frame) {
    edict_t *ent = &g_edicts[0];
    gameClient_t *client = ent->client;
    mm_setup();
    client->connected = true;
    client->ps.stats[WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR] = WC3_MINIMAP_ALLY_COLOR_PLAYERS;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    level.started = level.scriptsStarted = true;
    globals.RunFrame();
    mm.console_layouts = 0;
    globals.RunFrame();
    T_EQ(mm.console_layouts, 0);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  call SetAllyColorFilterState(2)\nendfunction\n"));
    level.started = level.scriptsStarted = true;
    mm.console_layouts = 0;
    globals.RunFrame();
    T_EQ(mm.console_layouts, 1);
    mm_assert_rects();
    T_ASSERT(mm_art(mm.buttons[2].normal, "minimap-ally-active.blp")); /* state 2: the handshake under a magnifier */
    mm_teardown();
}

/* Alt-R and the Creep Display button turn this player's creep-camp markers off and on, and the button's art follows:
 * Active while the camps show, Inactive while they are hidden. */
TEST(wc3_minimap_buttons, creep_camps_command_toggles_markers_and_button_art) {
    edict_t *ent = &g_edicts[0];
    gameClient_t *client = ent->client;
    uint32_t const player = client->ps.number;
    cstring_t const art[] = { "minimap-creep-inactive.blp", "minimap-creep-active.blp" };
    mm_setup();
    client->connected = true;
    FOR_LOOP(i, 2) {
        mm.console_layouts = 0;
        G_ClientCommand(ent, 1, (cstring_t[]){ "creepcamps" });
        T_EQ(G_CreepCampMarkersShown(player), i == 1);
        T_EQ(mm.console_layouts, 1);
        mm_assert_rects();
        T_ASSERT(mm_art(mm.buttons[3].normal, art[i]));
        T_STREQ(mm.buttons[3].onclick, "creepcamps");
    }
    mm_teardown();
}

TEST(wc3_minimap_buttons, script_creep_camp_filter_rewrites_button_art_on_next_frame) {
    edict_t *ent = &g_edicts[0];
    gameClient_t *client = ent->client;
    mm_setup();
    client->connected = true;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    level.started = level.scriptsStarted = true;
    globals.RunFrame();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  call SetCreepCampFilterState(false)\nendfunction\n"));
    level.started = level.scriptsStarted = true;
    mm.console_layouts = 0;
    globals.RunFrame();
    T_EQ(mm.console_layouts, 1);
    mm_assert_rects();
    T_ASSERT(mm_art(mm.buttons[3].normal, "minimap-creep-inactive.blp"));
    mm_teardown();
}
#endif
