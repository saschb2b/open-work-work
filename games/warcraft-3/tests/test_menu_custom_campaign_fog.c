/* test_menu_custom_campaign_fog.c — a custom campaign's scene takes war3campaign.w3f's terrain fog, as 1.29.2's does
 * (measured with tools/oww.py retail, #857): whatever its style, from its start to its end distance, in the colour its
 * bytes give in blue, green, red, alpha order; style 3 draws linear as 0 does, and styles 1 and 2 draw their exponential
 * curves in the w3f's density (#991). docs/games/warcraft-3/file-docs/w3n.md. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "../common/w3_campaign.h"
#include "common/common.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
refExport_t *test_get_renderer(void);
viewDef_t const *test_glue_view(void);

static int (*mcf_read)(cstring_t, void **);
static uint32_t mcf_style;
static float mcf_end;

static int mcf_list(cstring_t path, cstring_t ext, string_t out, int size) {
    static char const names[] = "Campaigns\\Fog.w3n\0";
    if (strcmp(path, "Campaigns") || strcmp(ext, ".w3n") || size < (int)sizeof(names)) return 0;
    memcpy(out, names, sizeof(names));
    return 1;
}

static bool mcf_header(cstring_t file, string_t out, uint32_t size) { (void)file; snprintf(out, size, "Fog"); return true; }

/* Fog.w3n's w3f: the Human scene and fog from 17 to mcf_end, bytes 79, 53, 3, 255 (blue 79, green 53, red 3). */
static int mcf_read_file(cstring_t name, void **buf) {
    w3nButton_t button = { 1, "Chapter", "Fog", "Fog.w3m" };
    w3nInfo_t info = { .version = 1, .name = "Fog", .difficulty = "", .author = "", .description = "", .background = 1,
                       .bgpath = "", .minimap = "", .sound = "", .fog = mcf_style, .fogz = { 17, mcf_end },
                       .density = 0.5f, .fogcolor = { 79, 53, 3, 255 }, .buttons = &button };
    uint32_t size;
    char err[128];

    if (!strstr(name, ".w3n\\")) return mcf_read(name, buf);
    *buf = NULL;
    if (!strstr(name, "\\war3campaign.w3f")) return -1;
    ARRAY_COUNT(info.buttons) = 1;
    return W3N_EncodeInfo(&info, (uint8_t **)buf, &size, err, sizeof(err)) ? (int)size : -1;
}

static void mcf_cvar_set(cstring_t name, cstring_t value) { (void)name, (void)value; }
static handle_t mcf_alloc(long size) { return calloc(1, (size_t)size); }
static void mcf_free(handle_t ptr) { free(ptr); }

/* Play Campaign on Fog.w3n with the w3f's fog `style` ending at `end`; the scene's view as the screen draws it. */
static viewDef_t const *mcf_play(uint32_t style, float end) {
    mcf_style = style, mcf_end = end;
    test_glue_setup();
    mcf_read = mi.FS_ReadFile;
    mi.FS_ReadFile = mcf_read_file, mi.FS_GetFileList = mcf_list, mi.MapHeaderName = mcf_header;
    mi.Cvar_Set = mcf_cvar_set, mi.GetRenderer = test_get_renderer, mi.MemAlloc = mcf_alloc, mi.MemFree = mcf_free;
    Cmd_ExecuteString("menu_single_player_custom_campaign");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_custom_campaign_select 0");
    Cmd_ExecuteString("menu_custom_campaign_play");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &singlePlayerMenuScreen);
    singlePlayerMenuScreen.draw();
    return test_glue_view();
}

TEST(menu_custom_campaign_fog, the_scene_takes_the_w3f_fog_in_blue_green_red_order) {
    menuImport_t saved = mi;
    FOR_LOOP(i, 2) {
        viewDef_t const *view = mcf_play(i ? 3 : 0, 2017); /* 3 draws as 0 does */
        T_ASSERT(view->fogEnable);
        T_FEQ(view->fogStart, 17, .001f);
        T_FEQ(view->fogEnd, 2017, .001f);
        T_FEQ(view->fogColor.x, 3 / 255.0f, .001f);
        T_FEQ(view->fogColor.y, 53 / 255.0f, .001f);
        T_FEQ(view->fogColor.z, 79 / 255.0f, .001f);
        Cmd_ExecuteString("menu_ingame");
    }
    FOR_LOOP(i, 2) { /* styles 1 and 2 thin in the density alone: an end at the start still fogs (#991) */
        viewDef_t const *view = mcf_play(i + 1, 17);
        T_ASSERT(view->fogEnable);
        T_EQ(view->fogEquation, i ? FOG_EXP2 : FOG_EXP);
        T_FEQ(view->fogDensity, 0.5f, .0001f);
        T_FEQ(view->fogColor.x, 3 / 255.0f, .001f);
        Cmd_ExecuteString("menu_ingame");
    }
    T_ASSERT(!mcf_play(0, 17)->fogEnable); /* an end at its start fogs nothing */
    Cmd_ExecuteString("menu_ingame");
    UI_ResetGlueSceneModels();
    mi = saved;
}
