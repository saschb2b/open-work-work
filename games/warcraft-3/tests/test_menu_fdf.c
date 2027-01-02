#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <stdarg.h>

#include "test.h"

#include "common/ui_canvas.h"
#include "common/common.h"
#include "mpq_test_key.h"
/* The focused menu harness links common.c without the engine frame loop. */
void Com_ServerWorkerShutdown(void) {}
void Com_ServerWorkerJoin(void) {}
bool Com_ServerWorkerBusy(void) { return false; }
#include "../menu/menu_local.h"
#include "../renderer/mdx/r_mdx.h"
#include "../menu/menu_dialog.h"
#include "../menu/menu_screen.h"
#include "../menu/screens/options_local.h"
#include "../menu/map_search.h"
#include "../common/minimap_render.h"
#include "../common/campaign_progress.h"
#include "../common/difficulty.h"
#include "../../../common/mpq.h"
#include "../../../common/video_modes.h"

/* The last image and model names the renderer stubs saw, copied: the FDF parsers pass their own stack buffers. */
static char const *captured_image_path;
static char const *captured_model_path;
static PATHSTR captured_image_buf, captured_model_buf;
#define CAPTURE_PATH(var, buf, name) ((var) = (name) ? (snprintf((buf), sizeof(buf), "%s", (name)), (buf)) : NULL)
char captured_command[8192]; /* shared with test_menu_lobby_countdown.c, as test_glue_setup and test_glue_tick */
static char captured_movie_path[MAX_PATHLEN];
static char captured_cvar_name[64];
static char captured_cvar_value[64];
static char captured_printf[512];
static uint32_t captured_draw_calls;
static uint32_t captured_dim_draws;
static uint32_t captured_dim_draw_index;
static uint32_t captured_text_draws;
static uint32_t captured_stand_sprites;
static uint32_t captured_realm_panel_sprites;
static uint32_t captured_sprite_calls;
static viewDef_t captured_glue_view;
static uint32_t captured_glue_views;
static PATHSTR captured_entity_anim;
static float captured_sprite_x[2];
static PATHSTR captured_sprite_anim[2];
static size2_t test_window_size = { 1000, 750 };
static UICANVASPOLICY test_canvas_policy = UI_CANVAS_STRETCH;
static uint32_t captured_birth_sprites;
static uint32_t captured_death_sprites;
static uint32_t captured_glue_changes;
static uintptr_t fake_texture_id;
static texture_t *hover_texture;
static uint32_t captured_hover_draws;
static rect_t captured_text_rects[8], popup_row_rect;
static drawBackdrop_t captured_backdrop;
static cstring_t popup_row_text;
static vec2_t fake_text_size;
/* Width the fake measure reports for this text laid out without wrapping, when set; it lets a test tell a label that
 * fits its Width from wrapped info text. */
static cstring_t fake_wide_text;
static cstring_t captured_line_height_text; /* the text whose drawText_t.lineHeight test_draw_text records */
static float captured_line_height;
static handle_t test_mpq_archive;
static bool hide_expansion_campaign_file;
static bool test_fs_expansion;
static bool test_war3x_archive_mounted;
static char test_saved_game_deleted[256];
static char test_saved_game_loaded[256];
static uint32_t test_saved_game_load_count;
static uint32_t test_campaign_strings_read_count;
static char registered_map_sources[2][4][128];
static uint32_t registered_map_source_count;
static bool test_skip_menu_transitions;
static bool test_background_birth_available = true;
static int test_vid_native = -1;
static cstring_t test_campaign_visibility;
#define test_campaign_progress_path Test_TempPath("campaign-progress-menu-test.orcp")
#define test_profile_path Test_TempPath("profiles-menu-test.txt")
#define test_map_catalog_path Test_TempPath("maplist-menu-test.txt")
static char test_player_name[64] = "Player"; // the `name` cvar: the chosen single-player profile
static vec2_t test_mouse_pos;
static cstring_t test_map = "";
static uint32_t map_reads, texture_releases;
static char forwarded_command[1024];

void test_glue_setup(void);
static void test_write_profiles(cstring_t text);
static void test_register_archive_map_source(cstring_t archive, cstring_t manifest,
                                             cstring_t virtual_prefix, cstring_t archive_prefix);
static int test_installer_fs_read(cstring_t file_name, void **buf);
static void test_capture_map_archive_source(cstring_t archive, cstring_t manifest,
                                            cstring_t virtual_prefix, cstring_t archive_prefix);
void test_glue_tick(uint32_t msec);

static void test_play_music(cstring_t playlist) { (void)playlist; }
static void test_play_ambient(cstring_t path, float volume) { (void)path, (void)volume; }
static void test_stop_music(void) {}
static bool test_text_input_active;
static uint32_t test_text_input_calls;
static rect_t test_text_input_rect;
static void test_set_text_input(bool active, rect_t const *rect) {
    test_text_input_active = active;
    test_text_input_calls++;
    test_text_input_rect = rect ? *rect : MAKE(rect_t, 0, 0, 0, 0);
}

/* Host boundaries only: tests link the real command buffer, tokenizer, registration, and cvars. */
void Key_Init(void) {}
void Key_WriteBindings(FILE *file) { (void)file; }
void Key_BeginConfigs(void) {}
void Key_KeepDefaults(void) {}
void Key_DropRetired(void) {}
void Cmd_ForwardToServer(cstring_t text) { snprintf(forwarded_command, sizeof(forwarded_command), "%s", text); }
void CL_SetGameplayBindings(void) {}
void CL_ControlGroupsLoad(cstring_t name) { (void)name; }
void CL_Connect(cstring_t host, unsigned short port) { (void)host; (void)port; }
void CL_BeginLoadingMap(cstring_t map) { (void)map; Cbuf_AddText("menu_ingame\n"); }
void CL_Shutdown(void) {}
void SV_Map(cstring_t path) { (void)path; }
bool SV_GetSaveMap(cstring_t name, string_t map, uint32_t size) { (void)name; (void)map; (void)size; return false; }
bool SV_SaveIsForeign(cstring_t name) { (void)name; return false; }
bool SV_LoadGame(cstring_t name, cstring_t map) { (void)name; (void)map; return false; }
bool SV_ReadMultiplayerSave(cstring_t name, saveLobby_t *out) { (void)name; (void)out; return false; }
bool SV_LoadMultiplayerGame(cstring_t name, cstring_t map) { (void)name; (void)map; return false; }
void SV_Shutdown(void) {}
void Sys_Quit(void) {}

/* Test files are not on disk, so nothing keys a per-map cache: the map pane verifies each read anew. */
static bool test_fs_file_time(cstring_t file_name, int64_t *mtime) { (void)file_name, (void)mtime; return false; }

/* The client's FS_WriteFile, on a real file (the map catalog's cache in the test's temporary folder). */
static bool test_fs_write_file(cstring_t path, void const *data, int size) {
    FILE *f = fopen(path, "wb");
    bool const ok = f && fwrite(data, 1, (size_t)size, f) == (size_t)size;
    if (f) fclose(f);
    return ok;
}

/* No maps on disk unless a test lists its own: the map catalog scans on every map screen. */
static int test_fs_no_maps(cstring_t path, cstring_t ext, string_t out, int size) { (void)path, (void)ext; if (size > 0) *out = '\0'; return 0; }

static int test_font_index(cstring_t name, uint32_t size) { (void)name; (void)size; return 1; }

/* Two output devices, as a machine with speakers and a headset has. */
static cstring_t test_audio_device(uint32_t index) { return index < 2 ? (index ? "Headset" : "Speakers") : NULL; }

/* Imports every menu test needs after zeroing mi. FontIndex is mandatory: any FDF that UI_EnsureFDF parses for the
 * first time inside a test (EscMenuTemplates.fdf from MainMenu_Load, say) resolves its FrameFont through it. */
static void test_command_imports(void) {
    static bool ready;
    if (!ready) { Cbuf_Init(); Cvar_Init(); ready = true; }
    mi.Cmd_AddCommand = Cmd_AddCommand;
    mi.Cmd_Argc = Cmd_Argc;
    mi.Cmd_Argv = Cmd_Argv;
    mi.Cmd_ArgsFrom = Cmd_ArgsFrom;
    mi.PlayMusic = test_play_music;
    mi.StopMusic = test_stop_music;
    mi.PlayAmbient = test_play_ambient;
    mi.FS_RegisterArchiveMapSource = test_register_archive_map_source;
    mi.FS_FileTime = test_fs_file_time;
    mi.FS_WriteFile = test_fs_write_file;
    mi.FS_GetFileList = test_fs_no_maps;
    mi.MapHeaderName = FS_MapHeaderName;
    mi.FontIndex = test_font_index;
    mi.AudioDevice = test_audio_device;
    mi.SetTextInput = test_set_text_input;
    mi.version = "test";
    UI_RegisterMenuCommands(); /* not only through an earlier test's M_Init (issue #497) */
}

static int fake_image_index(cstring_t name) {
    CAPTURE_PATH(captured_model_path, captured_model_buf, name);
    return (name && *name) ? 456 : 0;
}

static void parse_fdf(char const *name, char const *src) {
    char *buf = strdup(src);
    T_NOT_NULL(buf);
    if (!buf) {
        return;
    }
    UI_ParseFDF_Buffer(name, buf);
    free(buf);
}

static int require_not_null(void const *ptr) {
    T_NOT_NULL(ptr);
    return ptr != NULL;
}

TEST(menu_fdf, retail_score_screen_layer_styles_are_parsed_without_skipping_children) {
    char text[] =
        "Frame \"FRAME\" \"ScoreScreenLayerStyleFixture\" { "
        "Frame \"MODEL\" \"ScoreScreenFixtureModel\" { "
        "LayerStyle \"NOSHADING\", "
        "Frame \"FRAME\" \"ScoreScreenFixtureChild\" { "
        "LayerStyle \"NOSHADING|IGNORETRACKEVENTS\", "
        "}, }, "
        "Frame \"FRAME\" \"ScoreScreenFixtureViewport\" { "
        "LayerStyle \"SETSVIEWPORT\", "
        "}, }";
    frameDef_t *root, *model, *child, *viewport;
    T_ASSERT(UI_ParseFDF_Buffer("score_layers.fdf", text));
    root = UI_FindFrame("ScoreScreenLayerStyleFixture");
    T_NOT_NULL(root);
    if (!root) return;
    model = UI_FindChildFrame(root, "ScoreScreenFixtureModel");
    child = model ? UI_FindChildFrame(model, "ScoreScreenFixtureChild") : NULL;
    viewport = UI_FindChildFrame(root, "ScoreScreenFixtureViewport");
    T_NOT_NULL(model);
    T_NOT_NULL(child);
    T_NOT_NULL(viewport);
    if (!model || !child || !viewport) return;
    T_ASSERT(model->LayerStyle & FDF_LAYERSTYLE_NOSHADING);
    T_ASSERT(child->LayerStyle & FDF_LAYERSTYLE_IGNORETRACKEVENTS);
    T_ASSERT(child->ui_flags & UIFLAG_PASSTHROUGH);
    T_ASSERT(viewport->LayerStyle & FDF_LAYERSTYLE_SETSVIEWPORT);
}

TEST(menu_fdf, minimap_content_rect_preserves_rectangular_map_aspect) {
    rect_t frame = { 10.0f, 20.0f, 100.0f, 100.0f };
    vec2_t wide = { 200.0f, 100.0f };
    vec2_t tall = { 100.0f, 200.0f };
    vec2_t invalid = { 0.0f, 100.0f };
    rect_t content;

    content = WC3_MinimapContentRect(&frame, &wide);
    T_FEQ(content.x, 10.0f, 0.001f);
    T_FEQ(content.y, 45.0f, 0.001f);
    T_FEQ(content.w, 100.0f, 0.001f);
    T_FEQ(content.h, 50.0f, 0.001f);

    content = WC3_MinimapContentRect(&frame, &tall);
    T_FEQ(content.x, 35.0f, 0.001f);
    T_FEQ(content.y, 20.0f, 0.001f);
    T_FEQ(content.w, 50.0f, 0.001f);
    T_FEQ(content.h, 100.0f, 0.001f);

    content = WC3_MinimapContentRect(&frame, &invalid);
    T_FEQ(content.x, frame.x, 0.001f);
    T_FEQ(content.y, frame.y, 0.001f);
    T_FEQ(content.w, frame.w, 0.001f);
    T_FEQ(content.h, frame.h, 0.001f);
}

static int test_fs_read_file(cstring_t file_name, void **buf) {
    handle_t file;
    uint32_t size;
    uint32_t read;
    void *data;

    if (!buf) {
        return -1;
    }
    *buf = NULL;
    if (strstr(file_name, ".w3m")) map_reads++;

    if (!test_mpq_archive &&
        !SFileOpenArchive("build/tests/tests.mpq", 0, 0, &test_mpq_archive)) {
        return -1;
    }

    if (hide_expansion_campaign_file &&
        file_name &&
        !strcasecmp(file_name, "UI\\CampaignStrings_exp.txt")) {
        return -1;
    }

    if (!SFileOpenFileEx(test_mpq_archive, file_name, SFILE_OPEN_FROM_MPQ, &file)) {
        return -1;
    }

    size = SFileGetFileSize(file, NULL);
    data = malloc((size_t)size + 1);
    if (!data) {
        SFileCloseFile(file);
        return -1;
    }
    if (!SFileReadFile(file, data, size, &read, NULL) || read != size) {
        free(data);
        SFileCloseFile(file);
        return -1;
    }
    SFileCloseFile(file);
    ((char *)data)[size] = '\0';
    *buf = data;
    return (int)size;
}

static int test_installer_fs_read(cstring_t file_name, void **buf) {
    static char const installer[] = "String Build = \"Files201\";\r\n";
    if (file_name && !strcasecmp(file_name, "SetupDat\\inst_files.ins")) {
        *buf = malloc(sizeof(installer));
        if (!*buf) return -1;
        memcpy(*buf, installer, sizeof(installer));
        return (int)(sizeof(installer) - 1);
    }
    return test_fs_read_file(file_name, buf);
}

static void test_capture_map_archive_source(cstring_t archive, cstring_t manifest,
                                            cstring_t virtual_prefix, cstring_t archive_prefix) {
    if (registered_map_source_count >= 2) return;
    char (*source)[128] = registered_map_sources[registered_map_source_count++];
    snprintf(source[0], sizeof(registered_map_sources[0][0]), "%s", archive);
    snprintf(source[1], sizeof(registered_map_sources[0][1]), "%s", manifest);
    snprintf(source[2], sizeof(registered_map_sources[0][2]), "%s", virtual_prefix);
    snprintf(source[3], sizeof(registered_map_sources[0][3]), "%s", archive_prefix);
}

static int test_campaign_strings_fs_read(cstring_t file_name, void **buf) {
    if (file_name && (!strcasecmp(file_name, "UI\\CampaignStrings.txt") ||
                      !strcasecmp(file_name, "UI\\CampaignStrings_exp.txt")))
        test_campaign_strings_read_count++;
    return test_fs_read_file(file_name, buf);
}

static int test_missing_fs_read(cstring_t file_name, void **buf) {
    (void)file_name;
    if (buf) *buf = NULL;
    return -1;
}

static bool test_fs_is_archive_mounted(cstring_t archive_name) {
    return test_war3x_archive_mounted && archive_name && !strcasecmp(archive_name, "War3x.mpq");
}

static void test_fs_free_file(void *buf) {
    free(buf);
}

static int test_image_index(cstring_t name) {
    return (name && *name) ? 123 : 0;
}

/* Commented out — currently unused by any test stub. */
/* static int test_model_index(cstring_t name) {
    return (name && *name) ? 456 : 0;
} */

static texture_t *test_load_texture(cstring_t name) {
    texture_t *texture = (texture_t *)(uintptr_t)(++fake_texture_id);

    CAPTURE_PATH(captured_image_path, captured_image_buf, name);
    if (name && strstr(name, "Hover.blp")) {
        hover_texture = texture;
    }
    return texture;
}

static model_t *test_load_model(cstring_t name) {
    CAPTURE_PATH(captured_model_path, captured_model_buf, name);
    return (model_t *)1;
}

static font_t *test_load_font(cstring_t name, uint32_t size) {
    (void)name;
    (void)size;
    return (font_t *)1;
}
static void test_set_font_fallbacks(cstring_t const *files, uint32_t count) { (void)files, (void)count; }
static void test_set_kern_pairs(kernPair_t const *pairs, uint32_t count) { (void)pairs, (void)count; }
static void test_set_step_reference(uint32_t size) { (void)size; }

static vec2_t test_get_text_size(drawText_t const *draw_text) {
    if (fake_wide_text && draw_text && draw_text->text && !strcmp(draw_text->text, fake_wide_text) &&
        !(draw_text->flags & DRAW_WORD_WRAP))
        return MAKE(vec2_t, 0.5f, fake_text_size.y);
    return fake_text_size;
}

/* Commented out — currently unused by any test stub. */
/* static VECTOR2 test_ui_get_mouse_fdf(void) {
    return test_mouse_pos;
} */

static void test_draw_text(drawText_t const *draw_text) {
    if (draw_text && popup_row_text == draw_text->text) popup_row_rect = draw_text->rect;
    if (draw_text && captured_line_height_text && draw_text->text == captured_line_height_text)
        captured_line_height = draw_text->lineHeight;
    if (captured_text_draws < sizeof(captured_text_rects) / sizeof(captured_text_rects[0]) &&
        draw_text) {
        captured_text_rects[captured_text_draws] = draw_text->rect;
    }
    captured_text_draws++;
}

static void test_draw_image_ex(drawImage_t const *draw_image) {
    captured_draw_calls++;
    if (draw_image && draw_image->texture == hover_texture) {
        captured_hover_draws++;
    }
    if (draw_image &&
        draw_image->color.r == 255 &&
        draw_image->color.g == 255 &&
        draw_image->color.b == 255 &&
        draw_image->color.a == 128) {
        captured_dim_draws++;
        captured_dim_draw_index = captured_draw_calls;
    }
}

static void test_draw_sprite(drawSprite_t const *sprite) {
    cstring_t anim = sprite->anim;
    float x = sprite->x;
    if (captured_sprite_calls < 2) {
        captured_sprite_x[captured_sprite_calls] = x;
        snprintf(captured_sprite_anim[captured_sprite_calls], sizeof(captured_sprite_anim[0]), "%s", anim ? anim : "");
    }
    captured_sprite_calls++;
    if (anim && !strcmp(anim, "Stand"))
        captured_stand_sprites++;
    if (anim && !strcmp(anim, "RealmSelection Stand"))
        captured_realm_panel_sprites++;
    if (anim && !strncmp(anim, "MainMenu Birth", strlen("MainMenu Birth")))
        captured_birth_sprites++;
    if (anim && !strncmp(anim, "MainMenu Death", strlen("MainMenu Death")))
        captured_death_sprites++;
}

static void test_glue_changed(void) { captured_glue_changes++; }

static void test_draw_backdrop(drawBackdrop_t const *draw_backdrop) {
    captured_backdrop = *draw_backdrop;
    captured_draw_calls++;
}

static size2_t test_get_window_size(void) {
    return test_window_size;
}

/* Stands in for the client canvas push: the renderer scene the glue anchors to follows window and policy. */
static rect_t test_get_scene_rect(void) { return UI_ResolveCanvas(test_window_size, test_canvas_policy).scene; }

/* Resize the canvas during a live menu without reinstalling its screen. */
void test_glue_resize(size2_t window) {
    test_window_size = window;
    test_canvas_policy = UI_CANVAS_EXPAND_CENTER;
}

static void test_release_texture(texture_t *texture) { (void)texture; texture_releases++; }
static void test_release_model(model_t *model) { (void)model; }
static bool test_entity_anim(model_t const *model, cstring_t anim, renderEntity_t *entity) {
    (void)model; (void)entity;
    snprintf(captured_entity_anim, sizeof(captured_entity_anim), "%s", anim ? anim : "");
    return true;
}
static bool test_animation_duration(model_t const *model, cstring_t anim, uint32_t *duration) {
    (void)model;
    if (anim && !strcmp(anim, "Birth") && !test_background_birth_available) return false;
    if (!anim || (strcmp(anim, "Birth") && strcmp(anim, "Stand")) || !duration) return false;
    *duration = 1000;
    return true;
}
static uint32_t captured_fill_count;
static void test_draw_fill(rect_t const *rect, color32_t color) {
    (void)rect;
    (void)color;
    captured_fill_count++;
}
static char captured_minimap[256];
static rect_t captured_minimap_rect;
static void test_draw_minimap(rect_t const *screen, cstring_t map, texture_t const *terrain) {
    (void)terrain;
    captured_minimap_rect = *screen;
    snprintf(captured_minimap, sizeof(captured_minimap), "%s", map ? map : "(live)");
}
static void test_render_frame(viewDef_t const *view) {
    captured_glue_view = *view;
    captured_glue_views++;
}
/* The last scene the menu drew through the suite's renderer (test_menu_custom_campaign_fog.c reads its fog). */
viewDef_t const *test_glue_view(void) { return &captured_glue_view; }
/* The suite's renderer: records what the menu loads and draws (test_menu_custom_campaign_screen.c uses it too). */
refExport_t *test_get_renderer(void) {
    static refExport_t renderer = {
        .LoadTexture = test_load_texture,
        .ReleaseTexture = test_release_texture,
        .LoadModel = test_load_model,
        .ReleaseModel = test_release_model,
        .LoadFont = test_load_font,
        .SetFontFallbacks = test_set_font_fallbacks,
        .SetKernPairs = test_set_kern_pairs,
        .SetTextStepReference = test_set_step_reference,
        .GetWindowSize = test_get_window_size,
        .GetUISceneRect = test_get_scene_rect,
        .DrawImageEx = test_draw_image_ex,
        .DrawBackdrop = test_draw_backdrop,
        .DrawText = test_draw_text,
        .DrawSprite = test_draw_sprite,
        .SetEntityAnimFrame = test_entity_anim,
        .GetModelAnimationDuration = test_animation_duration,
        .RenderFrame = test_render_frame,
        .GetTextSize = test_get_text_size,
        .DrawFill = test_draw_fill,
        .DrawMinimap = test_draw_minimap,
    };
    return &renderer;
}


static handle_t test_ui_mem_alloc(long size) {
    void *ptr = calloc(1u, (size_t)size);
    return ptr;
}

static void test_ui_mem_free(handle_t ptr) {
    free(ptr);
}

static void test_ui_printf(cstring_t fmt, ...) {
    va_list argptr;

    va_start(argptr, fmt);
    vsnprintf(captured_printf, sizeof(captured_printf), fmt ? fmt : "", argptr);
    va_end(argptr);
}

static void test_cmd_execute_text(cstring_t text) {
    if (text && !strcmp(text, "\n")) return;
    snprintf(captured_command, sizeof(captured_command), "%s", text ? text : "");
}

static bool test_play_movie(cstring_t path) {
    snprintf(captured_movie_path, sizeof(captured_movie_path), "%s", path ? path : "");
    return true;
}

static char test_connect_target[64];
static bool test_online_mode; /* "online_mode" 1: the Internet room */

static cstring_t test_cvar_string(cstring_t name, cstring_t fallback) {
    if (!strcmp(name, "map")) return test_map;
    if (!strcmp(name, "name")) return test_player_name;
    if (!strcmp(name, "connect") && test_connect_target[0]) return test_connect_target;
    if (!strcmp(name, "online_mode") && test_online_mode) return "1";
    if (name && !strcmp(name, "ui_skip_transitions")) return test_skip_menu_transitions ? "1" : "0";
    if (name && !strcmp(name, "fs_expansion")) {
        return test_fs_expansion ? "1" : "0";
    }
    if (name && !strcmp(name, "game_port")) {
        return "27910";
    }
    if (name && (!strcmp(name, "vid_native") || !strcmp(name, "vid_fullscreen")) && test_vid_native >= 0) {
        return test_vid_native ? "1" : "0"; /* native and fullscreen together: borderless, as the default config */
    }
    if (name && !strcmp(name, "wc3_campaign_visibility") && test_campaign_visibility) {
        return test_campaign_visibility;
    }
    return fallback;
}

static char captured_registered_cvar_name[64];
static char captured_registered_cvar_default[16];
static uint32_t captured_registered_cvar_flags;

static void test_cvar_register(cstring_t name, cstring_t value, uint32_t flags) {
    snprintf(captured_registered_cvar_name, sizeof(captured_registered_cvar_name), "%s", name);
    snprintf(captured_registered_cvar_default, sizeof(captured_registered_cvar_default), "%s", value);
    captured_registered_cvar_flags = flags;
    Cvar_Get(name, value, flags);
}

static void test_cvar_set(cstring_t name, cstring_t value) {
    snprintf(captured_cvar_name, sizeof(captured_cvar_name), "%s", name ? name : "");
    snprintf(captured_cvar_value, sizeof(captured_cvar_value), "%s", value ? value : "");
    if (name && !strcmp(name, "fs_expansion")) test_fs_expansion = value && atoi(value) != 0;
    if (name && !strcmp(name, "connect")) snprintf(test_connect_target, sizeof(test_connect_target), "%s", value ? value : "");
    if (name && !strcmp(name, "online_mode")) test_online_mode = value && atoi(value) != 0;
    if (name && !strcmp(name, "name")) snprintf(test_player_name, sizeof(test_player_name), "%s", value ? value : "");
}

/* An empty saves folder. */
static uint32_t test_no_saved_games(string_t out, uint32_t out_size) {
    if (out && out_size) out[0] = '\0';
    return 0;
}

static uint32_t test_list_saved_games(string_t out, uint32_t out_size) {
    static cstring_t const names[] = { "quick", "chapter-01", "unsafe/name", "stale" };
    uint32_t used = 0, count = 0;
    if (!out || !out_size) return 0;
    out[0] = '\0';
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        size_t const len = strlen(names[i]) + 1;
        if (!strcmp(names[i], test_saved_game_deleted)) continue;
        if (len + used + 1 > out_size) break;
        memcpy(out + used, names[i], len);
        used += (uint32_t)len;
        count++;
    }
    if (used < out_size) out[used] = '\0';
    return count;
}

static bool test_get_saved_game_map(cstring_t name, string_t map, uint32_t map_size) {
    cstring_t path = NULL;
    if (!strcmp(name, "quick")) path = "Maps\\FrozenThrone\\Campaign\\Human01.w3m";
    else if (!strcmp(name, "chapter-01")) path = "Maps\\Campaign\\Human02.w3m";
    if (!path || !map || !map_size || strlen(path) >= map_size) return false;
    memcpy(map, path, strlen(path) + 1);
    return true;
}

static bool test_delete_saved_game(cstring_t name) {
    snprintf(test_saved_game_deleted, sizeof(test_saved_game_deleted), "%s", name);
    return true;
}

static void test_load_saved_game(cstring_t name) {
    snprintf(test_saved_game_loaded, sizeof(test_saved_game_loaded), "%s", name);
    test_saved_game_load_count++;
}

static void test_register_archive_map_source(cstring_t archive, cstring_t manifest,
                                             cstring_t virtual_prefix, cstring_t archive_prefix) {
    (void)archive; (void)manifest; (void)virtual_prefix; (void)archive_prefix;
}

TEST(menu_fdf, saved_game_map_selects_tft_archives_from_campaign_path) {
    menuImport_t saved = mi;
    bool saved_expansion = test_fs_expansion;

    mi.Cvar_Set = test_cvar_set;
    test_fs_expansion = false;
    captured_cvar_name[0] = captured_cvar_value[0] = '\0';
    T_ASSERT(SinglePlayerMenu_PrepareSavedGameMap("Maps\\FrozenThrone\\Campaign\\Human01.w3m"));
    T_ASSERT(test_fs_expansion);
    T_STREQ(captured_cvar_name, "fs_expansion");
    T_STREQ(captured_cvar_value, "1");

    test_fs_expansion = false;
    captured_cvar_name[0] = captured_cvar_value[0] = '\0';
    T_ASSERT(SinglePlayerMenu_PrepareSavedGameMap("maps/frozenthrone/campaign/human01.w3m"));
    T_ASSERT(test_fs_expansion);

    test_fs_expansion = false;
    T_ASSERT(SinglePlayerMenu_PrepareSavedGameMap("Campaign\\Reforged\\TFT\\HumanX01.w3x"));
    T_ASSERT(test_fs_expansion);

    test_fs_expansion = false;
    captured_cvar_name[0] = captured_cvar_value[0] = '\0';
    T_ASSERT(!SinglePlayerMenu_PrepareSavedGameMap("Maps\\Campaign\\Human02.w3m"));
    T_ASSERT(!SinglePlayerMenu_PrepareSavedGameMap("Campaign\\Reforged\\ROC\\Human02.w3x"));
    T_ASSERT(!test_fs_expansion);
    T_STREQ(captured_cvar_name, "");

    test_fs_expansion = saved_expansion;
    mi = saved;
}

TEST(menu_fdf, saved_game_browser_filters_loads_and_deletes_through_menu_callbacks) {
    menuImport_t saved = mi;
    bool saved_expansion = test_fs_expansion;
    bool saved_skip_transitions = test_skip_menu_transitions;
    frameDef_t *page, *list, *load_button;
    uiMapListState_t *state;

    test_glue_setup();
    test_saved_game_deleted[0] = test_saved_game_loaded[0] = '\0';
    test_saved_game_load_count = 0;
    test_fs_expansion = false;
    mi.ListSaves = test_list_saved_games;
    mi.GetSaveMap = test_get_saved_game_map;
    mi.SaveIsForeign = SV_SaveIsForeign;
    mi.DeleteSave = test_delete_saved_game;
    mi.LoadSavedGame = test_load_saved_game;
    mi.Cvar_Set = test_cvar_set;
    mi.Cvar_Register = test_cvar_register;
    M_Init();

    test_skip_menu_transitions = true;
    M_ShowSinglePlayerMenu();
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &singlePlayerMenuScreen);
    Cmd_ExecuteString("menu_single_player_saved_games");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &savedGamesScreen);

    page = UI_FindFrame("LoadSavedGameScreen");
    list = page ? UI_FindChildFrame(page, "MapListBox") : NULL;
    load_button = page ? UI_FindChildFrame(page, "OKButton") : NULL;
    T_NOT_NULL(list);
    T_NOT_NULL(load_button);
    if (!list || !load_button) {
        mi = saved;
        return;
    }
    T_STREQ(load_button->OnClick, "menu_single_player_save_load");
    state = list->MapListControl.State;
    T_NOT_NULL(state);
    if (!state) {
        mi = saved;
        return;
    }
    T_EQ(state->count, 2);
    T_STREQ(state->items[0].name, "Quick Save");
    T_STREQ(state->items[0].path, "quick");
    T_STREQ(state->items[1].path, "chapter-01");

    Cmd_ExecuteString("menu_single_player_save_select 1");
    Cmd_ExecuteString("menu_single_player_save_load");
    T_STREQ(test_saved_game_loaded, "chapter-01");
    T_ASSERT(!test_fs_expansion);
    Cmd_ExecuteString("menu_single_player_save_select 0");
    Cmd_ExecuteString("menu_single_player_save_load");
    T_STREQ(test_saved_game_loaded, "quick");
    T_ASSERT(test_fs_expansion);
    T_EQ(test_saved_game_load_count, 2);

    Cmd_ExecuteString("menu_single_player_save_select 1");
    Cmd_ExecuteString("menu_single_player_save_delete_confirm");
    T_ASSERT(UI_FindFrame("SavedGameDeleteModal") != NULL);
    Cmd_ExecuteString("menu_single_player_save_delete");
    T_STREQ(test_saved_game_deleted, "chapter-01");
    T_EQ(state->count, 1);
    T_STREQ(state->items[0].path, "quick");

    M_Shutdown();
    test_fs_expansion = saved_expansion;
    test_skip_menu_transitions = saved_skip_transitions;
    mi = saved;
}

static void test_read_profiles(string_t out, size_t size) {
    FILE *file = fopen(test_profile_path, "r");
    size_t used = file ? fread(out, 1, size - 1, file) : 0;
    out[used] = '\0';
    if (file) fclose(file);
}

static bool test_frame_shown(cstring_t name) {
    frameDef_t const *frame = UI_FindFrame(name);
    return frame && !frame->hidden;
}

static bool test_frame_enabled(cstring_t name) {
    frameDef_t const *frame = UI_FindFrame(name);
    return frame && !frame->disabled;
}

/* Retail 1.29.2 Single Player asks for a profile first: with none, ProfilePanel hangs on RealmSelection's left frame
 * beside the cancel panel alone (MainCancelPanel). Creating one chooses it and brings the main panel back through
 * SinglePlayer Birth Alternate, the profile panel still open; Select closes it and Delete of the chosen one returns
 * to the cancel panel through SinglePlayer Death Alternate. */
TEST(menu_fdf, single_player_profile_panel_creates_chooses_and_deletes_profiles) {
    menuImport_t saved = mi;
    char text[256];
    frameDef_t *edit, *list;

    test_glue_setup();
    remove(test_profile_path);
    mi.Cvar_Set = test_cvar_set;
    mi.Cvar_Register = test_cvar_register;
    M_Init();
    Cmd_ExecuteString("menu_main");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    T_STREQ(captured_sprite_anim[0], "RealmSelection Birth@0.0000");
    T_STREQ(captured_sprite_anim[1], "MainCancelPanel Birth@0.0000");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &singlePlayerMenuScreen);
    T_STREQ(captured_sprite_anim[0], "RealmSelection Stand");
    T_STREQ(captured_sprite_anim[1], "MainCancelPanel Stand");
    T_ASSERT(test_frame_shown("ProfilePanel"));
    T_ASSERT(!test_frame_shown("MainPanel"));
    T_ASSERT(test_frame_shown("CancelPanel"));
    T_ASSERT(test_frame_enabled("AddProfileButton"));
    T_ASSERT(!test_frame_enabled("DeleteProfileButton"));
    T_ASSERT(!test_frame_enabled("SelectProfileButton"));
    edit = UI_FindFrame("NewProfileEditBox");
    list = UI_FindFrame("ProfileList");
    if (!require_not_null(edit) || !require_not_null(list) || !require_not_null(list->MapListControl.State)) {
        mi = saved;
        return;
    }
    T_ASSERT(list->Parent == UI_FindFrame("ProfileListContainer"));

    UI_SetEditValue(edit, "ref");
    Cmd_ExecuteString("menu_single_player_profile_create");
    T_STREQ(test_player_name, "ref");
    test_read_profiles(text, sizeof(text));
    T_STREQ(text, "# Open Work Work single-player profiles, one name per line\nref\n");
    test_glue_tick(0);
    T_STREQ(captured_sprite_anim[0], "RealmSelection Stand");
    T_STREQ(captured_sprite_anim[1], "SinglePlayer Birth Alternate@0.0000");
    test_glue_tick(667);
    test_glue_tick(0);
    T_STREQ(captured_sprite_anim[1], "SinglePlayer Stand");
    T_ASSERT(!M_IsTransitioning());
    T_ASSERT(test_frame_shown("ProfilePanel"));
    T_ASSERT(test_frame_shown("MainPanel"));
    T_ASSERT(!test_frame_enabled("AddProfileButton"));
    T_ASSERT(test_frame_enabled("DeleteProfileButton"));
    T_EQ(list->MapListControl.State->count, 1);
    T_STREQ(list->MapListControl.State->items[0].name, "ref");
    T_EQ(list->MapListControl.State->items[0].kind, UI_MAP_ITEM_TEXT);
    T_STREQ(UI_FindFrame("ProfileNameText")->Text, "ref");

    Cmd_ExecuteString("menu_single_player_profile_choose");
    test_glue_tick(0);
    T_STREQ(captured_sprite_anim[0], "RealmSelection Death@0.0000");
    test_glue_tick(667);
    test_glue_tick(0);
    T_STREQ(captured_sprite_anim[0], "SinglePlayer Stand");
    T_ASSERT(!test_frame_shown("ProfilePanel"));
    T_ASSERT(test_frame_shown("MainPanel"));

    Cmd_ExecuteString("menu_single_player_profile");
    test_glue_tick(0);
    T_STREQ(captured_sprite_anim[0], "RealmSelection Birth@0.0000");
    test_glue_tick(1000);
    T_ASSERT(test_frame_shown("ProfilePanel"));

    Cmd_ExecuteString("menu_single_player_profile_delete_confirm");
    T_ASSERT(test_frame_shown("SinglePlayerModal"));
    Cmd_ExecuteString("menu_single_player_profile_delete");
    test_read_profiles(text, sizeof(text));
    T_STREQ(text, "# Open Work Work single-player profiles, one name per line\n");
    test_glue_tick(0);
    T_STREQ(captured_sprite_anim[0], "RealmSelection Stand");
    T_STREQ(captured_sprite_anim[1], "SinglePlayer Death Alternate@0.0000");
    test_glue_tick(1000);
    test_glue_tick(0);
    T_STREQ(captured_sprite_anim[1], "MainCancelPanel Stand");
    T_ASSERT(!test_frame_shown("MainPanel"));
    T_ASSERT(!test_frame_shown("SavedGameDeleteModal"));
    T_EQ(list->MapListControl.State->count, 0);

    M_Shutdown();
    Cmd_ExecuteString("menu_ingame");
    UI_ResetGlueSceneModels();
    mi = saved;
}

/* A hand-edited list is read back in order; names a profile could not be created with are reported and skipped. */
TEST(menu_fdf, single_player_profile_list_reads_the_user_file) {
    menuImport_t saved = mi;
    frameDef_t *list;

    test_glue_setup();
    test_write_profiles("# comment\n  Thrall  \nbad/name\n\nJaina\n");
    snprintf(test_player_name, sizeof(test_player_name), "Jaina");
    mi.Cvar_Set = test_cvar_set;
    mi.Cvar_Register = test_cvar_register;
    M_Init();
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_STREQ(captured_sprite_anim[0], "SinglePlayer Stand");
    T_ASSERT(!test_frame_shown("ProfilePanel"));
    list = UI_FindFrame("ProfileList");
    if (!require_not_null(list) || !require_not_null(list->MapListControl.State)) {
        mi = saved;
        return;
    }
    T_EQ(list->MapListControl.State->count, 2);
    T_STREQ(list->MapListControl.State->items[0].name, "Thrall");
    T_STREQ(list->MapListControl.State->items[1].name, "Jaina");
    T_EQ(list->MapListControl.State->selected, 1);

    M_Shutdown();
    Cmd_ExecuteString("menu_ingame");
    UI_ResetGlueSceneModels();
    mi = saved;
}

static void test_user_path(cstring_t rel, string_t out, uint32_t out_size) {
    if (!out || !out_size) return;
    snprintf(out, out_size, "%s", rel && !strcmp(rel, "profiles.txt") ? test_profile_path
                                : rel && !strcmp(rel, MAP_CATALOG_CACHE) ? test_map_catalog_path : test_campaign_progress_path);
}

/* Glue tests start with the default `name` already a profile, so Single Player opens on its main panel. */
static void test_write_profiles(cstring_t text) {
    FILE *file = fopen(test_profile_path, "w");
    if (file) fputs(text, file), fclose(file);
}

static void load_ui_files(cstring_t const *file_names, size_t count) {
    menuImport_t saved = mi;

    UI_ClearTemplates();
    memset(&mi, 0, sizeof(mi));
    mi.FS_ReadFile = test_fs_read_file;
    mi.FS_FreeFile = test_fs_free_file;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;

    mi.ImageIndex = test_image_index;
    mi.FontIndex = test_font_index;
    mi.GetRenderer = test_get_renderer;
    mi.Printf = test_ui_printf;
    test_command_imports();
    for (size_t i = 0; i < count; i++) {
        UI_ParseFDF(file_names[i]);
    }
    mi = saved;
}

static void reset_ui_state(void) {
    UI_ClearTemplates();
    UI_ClearTextures();
    MapCatalog_Reset(), remove(test_map_catalog_path); /* each test lists its own maps, none from an earlier one */
    captured_image_path = NULL;
    captured_model_path = NULL;
    captured_command[0] = '\0';
    captured_printf[0] = '\0';
    captured_draw_calls = 0;
    captured_dim_draws = 0;
    captured_dim_draw_index = 0;
    captured_text_draws = 0;
    captured_stand_sprites = 0;
    captured_realm_panel_sprites = 0;
    captured_sprite_calls = 0;
    captured_glue_views = 0;
    captured_entity_anim[0] = '\0';
    memset(captured_sprite_x, 0, sizeof(captured_sprite_x));
    memset(captured_sprite_anim, 0, sizeof(captured_sprite_anim));
    captured_birth_sprites = 0;
    captured_death_sprites = 0;
    captured_glue_changes = 0;
    fake_texture_id = 0;
    texture_releases = map_reads = 0;
    test_map = "";
    test_skip_menu_transitions = false;
    test_background_birth_available = true;
    test_vid_native = -1;
    hover_texture = NULL;
    captured_hover_draws = 0;
    memset(captured_text_rects, 0, sizeof(captured_text_rects));
    fake_text_size = MAKE(vec2_t, 0.050f, 0.016f);
    test_mouse_pos = MAKE(vec2_t, 0, 0);
    mi.SetTextInput = test_set_text_input;
    UI_ClearEditFocus();
    test_text_input_active = false;
    test_text_input_calls = 0;
    test_text_input_rect = MAKE(rect_t, 0, 0, 0, 0);
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;
    mi.ImageIndex = fake_image_index;
    mi.FontIndex = test_font_index;
    mi.GetRenderer = test_get_renderer;
    mi.Printf = test_ui_printf;
    test_command_imports();

    M_SetActive(true);
}

/* Every test of the menu suite starts as in a fresh process, not from what the test before it left
 * (docs/unit-testing-cookbook.md#order-independent-tests): reset_ui_state's imports, which M_Shutdown releases
 * through, then a menu with no screen, no glue transition and no frames, active, the LAN screen in its browser mode
 * (not a skirmish's), in the fixture's window and Reign of Chaos edition. */
static void test_menu_before_each(void) {
    reset_ui_state();
    M_Shutdown();
    M_SetActive(true);
    LAN_ShowBrowser();
    test_window_size = MAKE(size2_t, 1000, 750);
    test_canvas_policy = UI_CANVAS_STRETCH;
    test_fs_expansion = false;
}
__attribute__((constructor)) static void register_menu_reset(void) { Test_SetBeforeEach(test_menu_before_each); }

TEST(menu_fdf, parse_single_frame_definition) {
    frameDef_t *root;

    reset_ui_state();
    parse_fdf("single.fdf",
              "Frame \"FRAME\" \"Root\" { Width 0.5, Height 0.25, }");

    root = UI_FindFrame("Root");
    if (!require_not_null(root)) return;
    T_EQ(root->Type, FT_FRAME);
    T_FEQ(root->Width, 0.5f, 0.01f);
    T_FEQ(root->Height, 0.25f, 0.01f);
    T_NULL(root->Parent);
}

TEST(menu_fdf, compact_pool_preserves_capacity_and_reports_exhaustion) {
    frameDef_t *last = NULL;
    reset_ui_state();
    FOR_LOOP(i, MAX_UI_CLASSES - 1) last = UI_Spawn(FT_FRAME, NULL);
    T_NOT_NULL(last); T_ASSERT(last == &frames[MAX_UI_CLASSES - 1]);
    T_NULL(UI_Spawn(FT_FRAME, NULL));
    T_ASSERT(sizeof(framePoint_t) <= sizeof(void *) + 8);
}

TEST(menu_fdf, failed_tree_clone_reclaims_partial_pool_allocations) {
    frameDef_t *root, *child, *last = NULL, *frame;
    uint32_t before = 0, after = 0;

    reset_ui_state();
    root = UI_Spawn(FT_FRAME, NULL);
    child = UI_Spawn(FT_TEXT, root);
    T_NOT_NULL(root); T_NOT_NULL(child);
    while ((frame = UI_Spawn(FT_FRAME, NULL))) last = frame;
    T_NOT_NULL(last);
    UI_FreeFrameTree(last);
    FOR_LOOP(i, MAX_UI_CLASSES) if (frames[i].inuse) ++before;

    T_NULL(UI_CloneFrameTree(root, NULL));
    FOR_LOOP(i, MAX_UI_CLASSES) if (frames[i].inuse) ++after;
    T_EQ(after, before);
    T_NOT_NULL(UI_Spawn(FT_FRAME, NULL));
    T_NULL(UI_Spawn(FT_FRAME, NULL));
    reset_ui_state();
}

TEST(menu_fdf, parse_nested_parent_child_relationship) {
    frameDef_t *root;
    frameDef_t *child;

    reset_ui_state();
    parse_fdf("nested.fdf",
              "Frame \"FRAME\" \"Root\" { "
              "Frame \"TEXT\" \"Child\" { Text \"Hello\", }"
              " }");

    root = UI_FindFrame("Root");
    child = UI_FindFrame("Child");
    if (!require_not_null(root)) return;
    if (!require_not_null(child)) return;
    T_EQ(child->Type, FT_TEXT);
    T_ASSERT(child->Parent == root);
    T_STREQ(child->Text, "Hello");
}

TEST(menu_fdf, inherits_copies_compatible_type_fields) {
    frameDef_t *base;
    frameDef_t *derived;

    reset_ui_state();
    parse_fdf("inherits_ok.fdf",
              "Frame \"FRAME\" \"Base\" { Width 0.33, Height 0.44, }"
              "Frame \"FRAME\" \"Derived\" INHERITS \"Base\" { }"
    );

    base = UI_FindFrame("Base");
    derived = UI_FindFrame("Derived");

    if (!require_not_null(base)) return;
    if (!require_not_null(derived)) return;
    T_FEQ(derived->Width, base->Width, 0.01f);
    T_FEQ(derived->Height, base->Height, 0.01f);
    T_EQ(derived->Type, FT_FRAME);
}

TEST(menu_fdf, inherits_rejects_incompatible_type) {
    frameDef_t *base_text;
    frameDef_t *derived_frame;

    reset_ui_state();
    parse_fdf("inherits_bad.fdf",
              "Frame \"TEXT\" \"BaseText\" { Width 0.77, }"
              "Frame \"FRAME\" \"DerivedFrame\" INHERITS \"BaseText\" { Height 0.25, }"
    );

    base_text = UI_FindFrame("BaseText");
    derived_frame = UI_FindFrame("DerivedFrame");

    if (!require_not_null(base_text)) return;
    if (!require_not_null(derived_frame)) return;
    T_FEQ(base_text->Width, 0.77f, 0.01f);
    T_FEQ(derived_frame->Height, 0.25f, 0.01f);
    T_FEQ(derived_frame->Width, 0.0f, 0.01f);
}

TEST(menu_fdf, setpoint_top_left_sets_top_y_anchor) {
    frameDef_t *root;
    frameDef_t *child;

    reset_ui_state();
    parse_fdf("setpoint_tl.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Frame \"FRAME\" \"Child\" {"
              "  SetPoint TOPLEFT, \"Root\", TOPLEFT, 0.01, -0.02,"
              " }"
              "}");

    root = UI_FindFrame("Root");
    child = UI_FindFrame("Child");
    if (!require_not_null(root)) return;
    if (!require_not_null(child)) return;

    T_EQ(child->Points.x[FPP_MIN].used, 1);
    T_EQ(child->Points.x[FPP_MIN].targetPos, FPP_MIN);
    T_FEQ(child->Points.x[FPP_MIN].offset, 0.01f, 0.01f);
    T_ASSERT(child->Points.x[FPP_MIN].relativeTo == root);

    T_EQ(child->Points.y[FPP_MIN].used, 1);
    T_EQ(child->Points.y[FPP_MIN].targetPos, FPP_MIN);
    T_FEQ(child->Points.y[FPP_MIN].offset, -0.02f, 0.01f);
    T_ASSERT(child->Points.y[FPP_MIN].relativeTo == root);
}

TEST(menu_fdf, setallpoints_sets_min_and_max) {
    frameDef_t *child;

    reset_ui_state();
    parse_fdf("setall.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Frame \"FRAME\" \"Child\" { SetAllPoints, }"
              "}");

    child = UI_FindFrame("Child");
    if (!require_not_null(child)) return;

    T_EQ(child->Points.x[FPP_MIN].used, 1);
    T_EQ(child->Points.x[FPP_MAX].used, 1);
    T_EQ(child->Points.y[FPP_MIN].used, 1);
    T_EQ(child->Points.y[FPP_MAX].used, 1);
}

TEST(menu_fdf, anchor_translates_to_setpoint_state) {
    frameDef_t *frame;

    reset_ui_state();
    parse_fdf("anchor.fdf",
              "Frame \"FRAME\" \"Root\" { Anchor BOTTOMRIGHT, -0.03, 0.04, }");

    frame = UI_FindFrame("Root");
    if (!require_not_null(frame)) return;
    T_EQ(frame->Points.x[FPP_MAX].used, 1);
    T_EQ(frame->Points.y[FPP_MAX].used, 1);
    T_FEQ(frame->Points.x[FPP_MAX].offset, -0.03f, 0.01f);
    T_FEQ(frame->Points.y[FPP_MAX].offset, 0.04f, 0.01f);
}

TEST(menu_fdf, backdrop_flags_and_insets_are_parsed) {
    frameDef_t *frame;

    reset_ui_state();
    parse_fdf("backdrop_flags.fdf",
              "Frame \"BACKDROP\" \"BD\" {"
              " BackdropTileBackground,"
              " BackdropBlendAll,"
              " BackdropBackgroundInsets 0.1 0.2 0.3 0.4,"
              "}"
    );

    frame = UI_FindFrame("BD");
    if (!require_not_null(frame)) return;
    T_EQ(frame->Type, FT_BACKDROP);
    T_EQ(frame->Backdrop.TileBackground, 1);
    T_EQ(frame->Backdrop.BlendAll, 1);
    T_FEQ(frame->Backdrop.BackgroundInsets[0], 0.1f, 0.01f);
    T_FEQ(frame->Backdrop.BackgroundInsets[1], 0.2f, 0.01f);
    T_FEQ(frame->Backdrop.BackgroundInsets[2], 0.3f, 0.01f);
    T_FEQ(frame->Backdrop.BackgroundInsets[3], 0.4f, 0.01f);
}

/* WC3 FDF semantics: a backdrop without BackdropBlendAll ignores texture alpha; with it the renderer blends. */
TEST(menu_fdf, backdrop_blend_all_selects_renderer_opacity) {
    cstring_t const names[] = { "OpaqueBD", "BlendBD" };
    reset_ui_state();
    parse_fdf("backdrop_opacity.fdf",
              "Frame \"BACKDROP\" \"OpaqueBD\" { Width 0.1, Height 0.1, BackdropBackground \"EscMenuBackground\", }"
              "Frame \"BACKDROP\" \"BlendBD\" { Width 0.1, Height 0.1, BackdropBackground \"EscMenuBackground\", BackdropBlendAll, }");
    FOR_LOOP(i, 2) {
        frameDef_t *frame = UI_FindFrame(names[i]);
        if (!require_not_null(frame)) return;
        captured_backdrop = (drawBackdrop_t){0};
        captured_draw_calls = 0;
        UI_DrawFrame(frame);
        T_EQ(captured_draw_calls, 1);
        T_EQ(captured_backdrop.flags & DRAW_BG_OPAQUE, i ? 0 : DRAW_BG_OPAQUE);
    }
}

TEST(menu_fdf, vector_parser_accepts_f_suffixes) {
    frameDef_t *frame;

    reset_ui_state();
    parse_fdf("vector_f_suffix.fdf",
              "Frame \"TEXTBUTTON\" \"Button\" {"
              " ButtonPushedTextOffset -0.002f -0.003f,"
              "}");

    frame = UI_FindFrame("Button");
    if (!require_not_null(frame)) return;
    T_FEQ(frame->Button.PushedTextOffset.x, -0.002f, 0.01f);
    T_FEQ(frame->Button.PushedTextOffset.y, -0.003f, 0.01f);
}

TEST(menu_fdf, chat_display_tokens_map_to_text_area) {
    reset_ui_state();
    parse_fdf("chat_display.fdf", "Frame \"CHATDISPLAY\" \"Chat\" { ChatDisplayLineHeight 0.012, ChatDisplayBorderSize 0.034, }");
    frameDef_t *frame = UI_FindFrame("Chat");
    if (!require_not_null(frame)) return;
    T_FEQ(frame->TextArea.LineHeight, 0.012f, 0.01f);
    T_FEQ(frame->TextArea.Inset, 0.034f, 0.01f);
}

TEST(menu_fdf, comments_are_ignored_inside_frame_bodies) {
    frameDef_t *frame;

    reset_ui_state();
    parse_fdf("comments_in_body.fdf",
              "// leading file comment\n"
              "/* leading block comment */\n"
              "Frame \"BACKDROP\" \"CommentedFrame\" {\n"
              "    // Disabled source asset line from shipped FDF files\n"
              "    // Anchor TOPLEFT, 0.259375, -0.003125,\n"
              "    Anchor /* corner */ TOPLEFT, /* x */ 0.25, /* y */ -0.125,\n"
              "    Width 0.5, // inline value comment\n"
              "    Height /* block before value */ 0.25,\n"
              "}\n");

    frame = UI_FindFrame("CommentedFrame");
    if (!require_not_null(frame)) return;
    T_FEQ(frame->Points.x[FPP_MIN].offset, 0.25f, 0.01f);
    T_FEQ(frame->Points.y[FPP_MIN].offset, -0.125f, 0.01f);
    T_FEQ(frame->Width, 0.5f, 0.01f);
    T_FEQ(frame->Height, 0.25f, 0.01f);
}

TEST(menu_fdf, comments_are_ignored_between_setpoint_arguments) {
    frameDef_t *root;
    frameDef_t *child;

    reset_ui_state();
    parse_fdf("comments_in_args.fdf",
              "Frame \"FRAME\" \"Root\" {\n"
              "    Width 0.8,\n"
              "    Frame \"FRAME\" \"Child\" {\n"
              "        SetPoint TOPLEFT /* after first arg */,\n"
              "                 // relative frame on the next line\n"
              "                 \"Root\",\n"
              "                 /* target point */ TOPLEFT,\n"
              "                 0.125 /* x before comma */,\n"
              "                 // y offset can be separated by a source comment\n"
              "                 -0.25,\n"
              "    }\n"
              "}\n");

    root = UI_FindFrame("Root");
    child = UI_FindFrame("Child");
    if (!require_not_null(root)) return;
    if (!require_not_null(child)) return;

    T_EQ(child->Points.x[FPP_MIN].used, 1);
    T_EQ(child->Points.x[FPP_MIN].targetPos, FPP_MIN);
    T_FEQ(child->Points.x[FPP_MIN].offset, 0.125f, 0.01f);
    T_ASSERT(child->Points.x[FPP_MIN].relativeTo == root);

    T_EQ(child->Points.y[FPP_MIN].used, 1);
    T_EQ(child->Points.y[FPP_MIN].targetPos, FPP_MIN);
    T_FEQ(child->Points.y[FPP_MIN].offset, -0.25f, 0.01f);
    T_ASSERT(child->Points.y[FPP_MIN].relativeTo == root);
}

TEST(menu_fdf, comment_markers_inside_quoted_strings_are_preserved) {
    frameDef_t *text;
    frameDef_t *more_text;

    reset_ui_state();
    parse_fdf("quoted_comment_markers.fdf",
              "StringList {\n"
              "    QUOTED_TEXT \"literal // text and /* block marker */ text\",\n"
              "    MORE_TEXT \"more /* marker */ and // marker text\",\n"
              "}\n"
              "Frame \"TEXT\" \"QuotedText\" {\n"
              "    Text \"QUOTED_TEXT\", // real parser comment\n"
              "}\n"
              "Frame \"TEXT\" \"MoreText\" {\n"
              "    Text \"MORE_TEXT\", /* real block comment */\n"
              "}\n");

    text = UI_FindFrame("QuotedText");
    more_text = UI_FindFrame("MoreText");
    if (!require_not_null(text)) return;
    if (!require_not_null(more_text)) return;
    T_STREQ(text->Text, "literal // text and /* block marker */ text");
    T_STREQ(more_text->Text, "more /* marker */ and // marker text");
}

/* A MenuItem row is named by its string key, not by the value after it, and a clone or an INHERITS copy of the menu
 * keeps its rows (PlayerSlot's race and handicap popups read "-2", then showed no rows at all). */
TEST(menu_fdf, menu_item_rows_keep_their_labels_through_clone_and_inherit) {
    frameDef_t *menu, *copy, *heir;

    reset_ui_state();
    parse_fdf("menu_items.fdf",
              "StringList {\n"
              "    ROW_A \"Fixture row A\",\n"
              "    ROW_B \"Fixture row B\",\n"
              "}\n"
              "Frame \"MENU\" \"RowsMenu\" {\n"
              "    MenuItem \"ROW_A\", -2,\n"
              "    MenuItem \"ROW_B\", 7,\n"
              "}\n"
              "Frame \"MENU\" \"RowsHeir\" INHERITS \"RowsMenu\" {\n"
              "}\n");
    menu = UI_FindFrame("RowsMenu");
    heir = UI_FindFrame("RowsHeir");
    if (!require_not_null(menu) || !require_not_null(heir)) return;
    T_EQ(menu->Menu.ItemCount, 2);
    T_STREQ(menu->Menu.Items[0].text, "Fixture row A");
    T_EQ(menu->Menu.Items[0].value, -2);
    T_STREQ(menu->Menu.Items[1].text, "Fixture row B");
    T_EQ(menu->Menu.Items[1].value, 7);
    T_EQ(heir->Menu.ItemCount, 2);
    T_STREQ(heir->Menu.Items[1].text, "Fixture row B");
    copy = UI_CloneFrameTree(menu, NULL);
    if (!require_not_null(copy)) return;
    T_EQ(copy->Menu.ItemCount, 2);
    T_ASSERT(copy->Menu.Items != menu->Menu.Items);
    T_STREQ(copy->Menu.Items[0].text, "Fixture row A");
}

TEST(menu_fdf, global_stringlist_keys_resolve_and_clear_with_templates) {
    reset_ui_state();
    parse_fdf("global_strings.fdf",
              "StringList {\n"
              "    COLON_DAMAGE \"Damage:\"\n"
              "    COLON_FOOD_PROVIDED \"Food Provided:\"\n"
              "    COLON_STRENGTH \"Strength:\"\n"
              "    COLON_GOLD \"Gold:\"\n"
              "    INFOPANEL_LEVEL_CLASS \"Level %u %s\"\n"
              "    INVENTORY \"Inventory\"\n"
              "}\n");

    T_STREQ(UI_GetString("COLON_DAMAGE"), "Damage:");
    T_STREQ(UI_GetString("COLON_FOOD_PROVIDED"), "Food Provided:");
    T_STREQ(UI_GetString("COLON_STRENGTH"), "Strength:");
    T_STREQ(UI_GetString("COLON_GOLD"), "Gold:");
    T_STREQ(UI_GetString("INFOPANEL_LEVEL_CLASS"), "Level %u %s");
    T_STREQ(UI_GetString("INVENTORY"), "Inventory");

    UI_ClearTemplates();
    T_STREQ(UI_GetString("COLON_DAMAGE"), "COLON_DAMAGE");
}

/* Blizzard.j joins CRIPPLE_REVEALING_PREFIX + name + CRIPPLE_REVEALING_POSTFIX: the
 * spaces inside the quotes separate the words and must survive the parse. */
TEST(menu_fdf, stringlist_keeps_spaces_inside_quotes) {
    reset_ui_state();
    parse_fdf("GlobalStrings.fdf",
              "StringList {\n"
              "    CRIPPLE_REVEALING_PREFIX \"Revealing \",\n"
              "    CRIPPLE_REVEALING_POSTFIX \" to the enemy.\",\n"
              "    PADDED \"  both sides  \",\n"
              "    EMPTY \"\",\n"
              "}\n");
    T_STREQ(UI_GetString("CRIPPLE_REVEALING_PREFIX"), "Revealing ");
    T_STREQ(UI_GetString("CRIPPLE_REVEALING_POSTFIX"), " to the enemy.");
    T_STREQ(UI_GetString("PADDED"), "  both sides  ");
    T_STREQ(UI_GetString("EMPTY"), "");
}

TEST(menu_fdf, split_infopanel_stringlists_resolve_before_frame_parse) {
    frameDef_t *damage;
    frameDef_t *strength;

    reset_ui_state();
    parse_fdf("GlobalStrings.fdf",
              "StringList {\n"
              "    COLON_ARMOR \"Armor:\"\n"
              "}\n");
    parse_fdf("InfoPanelStrings.fdf",
              "StringList {\n"
              "    COLON_DAMAGE \"Damage:\"\n"
              "    COLON_STRENGTH \"Strength:\"\n"
              "}\n");
    parse_fdf("SimpleInfoPanel.fdf",
              "String \"DamageLabel\" { Text \"COLON_DAMAGE\", }\n"
              "String \"StrengthLabel\" { Text \"COLON_STRENGTH\", }\n");

    damage = UI_FindFrame("DamageLabel");
    strength = UI_FindFrame("StrengthLabel");
    if (!require_not_null(damage)) return;
    if (!require_not_null(strength)) return;

    T_STREQ(UI_GetString("COLON_ARMOR"), "Armor:");
    T_STREQ(UI_GetString("COLON_DAMAGE"), "Damage:");
    T_STREQ(damage->Text, "Damage:");
    T_STREQ(strength->Text, "Strength:");
}

TEST(menu_fdf, shipped_style_disabled_properties_do_not_escape_comments) {
    frameDef_t *root;
    frameDef_t *icon;
    frameDef_t *text;

    reset_ui_state();
    parse_fdf("resourcebar_comments.fdf",
              "/* ResourceBar-style source comments around disabled art. */\n"
              "Frame \"FRAME\" \"ResourceRoot\" {\n"
              "    Texture \"ResourceBarGoldIcon\" {\n"
              "        // Anchor TOPLEFT, 0.259375, -0.003125,\n"
              "        // File \"UpkeepIcon\",\n"
              "        Anchor TOPLEFT, 0.010, -0.020,\n"
              "        File \"UI\\\\Feedback\\\\Resources\\\\ResourceGold.blp\",\n"
              "    }\n"
              "    String \"ResourceBarUpkeepText\" {\n"
              "        // SetPoint TOPLEFT, \"ResourceBarGoldIcon\", TOPRIGHT, 0.004, 0.000,\n"
              "        SetPoint LEFT, \"ResourceBarGoldIcon\", RIGHT, 0.030, 0.000,\n"
              "        Text \"No Upkeep\",\n"
              "    }\n"
              "    // The parser must resume with real children after comment-only lines.\n"
              "    Frame \"TEXT\" \"AfterCommentText\" {\n"
              "        Text \"AFTER_COMMENT\",\n"
              "    }\n"
              "}\n");

    root = UI_FindFrame("ResourceRoot");
    icon = UI_FindFrame("ResourceBarGoldIcon");
    text = UI_FindFrame("ResourceBarUpkeepText");
    if (!require_not_null(root)) return;
    if (!require_not_null(icon)) return;
    if (!require_not_null(text)) return;

    T_ASSERT(icon->Parent == root);
    T_ASSERT(text->Parent == root);
    T_EQ(icon->Type, FT_TEXTURE);
    T_EQ(text->Type, FT_STRING);
    T_EQ(icon->Points.x[FPP_MIN].used, 1);
    T_FEQ(icon->Points.x[FPP_MIN].offset, 0.010f, 0.01f);
    T_EQ(text->Points.x[FPP_MIN].used, 1);
    T_FEQ(text->Points.x[FPP_MIN].offset, 0.030f, 0.01f);
    T_ASSERT(text->Points.x[FPP_MIN].relativeTo == icon);
    T_STREQ(text->Text, "No Upkeep");
    T_NOT_NULL(UI_FindFrame("AfterCommentText"));
}

TEST(menu_fdf, backdrop_background_adds_blp_extension) {
    frameDef_t *frame;

    reset_ui_state();
    parse_fdf("backdrop_bg_path.fdf",
              "Frame \"BACKDROP\" \"BD\" {"
              " BackdropBackground \"TestUI/Textures/checker_8x8\","
              "}");

    frame = UI_FindFrame("BD");
    if (!require_not_null(frame)) return;
    T_EQ(frame->Backdrop.Background, 1);
    T_NULL(captured_image_path);
    T_NOT_NULL(UI_GetTexture(frame->Backdrop.Background));
    T_ASSERT(UI_GetTexture(frame->Backdrop.Background) == UI_GetTexture(frame->Backdrop.Background));
    T_EQ(fake_texture_id, 1);
    T_NOT_NULL(captured_image_path);
    T_STREQ(captured_image_path, "TestUI/Textures/checker_8x8.blp");
}

TEST(menu_fdf, background_art_uses_model_index) {
    frameDef_t *sprite;

    reset_ui_state();
    parse_fdf("sprite_path.fdf",
              "Frame \"SPRITE\" \"SpriteA\" {"
              " BackgroundArt \"TestUI/Models/quad_sprite.mdx\","
              "}");

    sprite = UI_FindFrame("SpriteA");
    if (!require_not_null(sprite)) return;
    T_EQ(sprite->Type, FT_SPRITE);
    T_EQ(sprite->Portrait.model, 1);
    T_NOT_NULL(captured_model_path);
    T_STREQ(captured_model_path, "TestUI/Models/quad_sprite.mdx");
}

TEST(menu_fdf, collect_frame_tree_preorder_matches_writer_traversal) {
    frameDef_t const *out[8];
    uint32_t count;
    frameDef_t *root;
    frameDef_t *child_a;
    frameDef_t *child_b;
    frameDef_t *grand;

    reset_ui_state();
    parse_fdf("collect_tree.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Frame \"FRAME\" \"A\" {"
              "  Frame \"TEXT\" \"A1\" { Text \"x\", }"
              " }"
              " Frame \"FRAME\" \"B\" { }"
              "}");

    root = UI_FindFrame("Root");
    child_a = UI_FindFrame("A");
    child_b = UI_FindFrame("B");
    grand = UI_FindFrame("A1");
    if (!require_not_null(root)) return;
    if (!require_not_null(child_a)) return;
    if (!require_not_null(child_b)) return;
    if (!require_not_null(grand)) return;

    memset(out, 0, sizeof(out));
    count = UI_CollectFrameTree(root, out, 8);

    T_EQ((int)count, 4);
    T_ASSERT(out[0] == root);
    T_ASSERT(out[1] == child_a);
    T_ASSERT(out[2] == grand);
    T_ASSERT(out[3] == child_b);
}

TEST(menu_fdf, collect_frame_tree_skips_hidden_children) {
    frameDef_t const *out[4];
    uint32_t count;
    frameDef_t *root;
    frameDef_t *visible;
    frameDef_t *hidden;

    reset_ui_state();
    parse_fdf("collect_hidden.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Frame \"FRAME\" \"Visible\" { }"
              " Frame \"FRAME\" \"Hidden\" { }"
              "}");

    root = UI_FindFrame("Root");
    visible = UI_FindFrame("Visible");
    hidden = UI_FindFrame("Hidden");
    if (!require_not_null(root)) return;
    if (!require_not_null(visible)) return;
    if (!require_not_null(hidden)) return;

    UI_SetHidden(hidden, true);

    memset(out, 0, sizeof(out));
    count = UI_CollectFrameTree(root, out, 4);

    T_EQ((int)count, 2);
    T_ASSERT(out[0] == root);
    T_ASSERT(out[1] == visible);
}

TEST(menu_fdf, collect_frame_tree_skips_button_control_art) {
    frameDef_t const *out[4];
    uint32_t count;
    frameDef_t *button;
    frameDef_t *text;

    reset_ui_state();
    parse_fdf("collect_button_art.fdf",
              "Frame \"GLUETEXTBUTTON\" \"Button\" {"
              " ControlBackdrop \"ButtonBackdrop\","
              " ControlPushedBackdrop \"ButtonPushedBackdrop\","
              " ControlDisabledBackdrop \"ButtonDisabledBackdrop\","
              " ControlMouseOverHighlight \"ButtonHighlight\","
              " Frame \"BACKDROP\" \"ButtonBackdrop\" { }"
              " Frame \"BACKDROP\" \"ButtonPushedBackdrop\" { }"
              " Frame \"BACKDROP\" \"ButtonDisabledBackdrop\" { }"
              " Frame \"HIGHLIGHT\" \"ButtonHighlight\" { }"
              " Frame \"TEXT\" \"ButtonText\" { Text \"x\", }"
              "}");

    button = UI_FindFrame("Button");
    text = UI_FindFrame("ButtonText");
    if (!require_not_null(button)) return;
    if (!require_not_null(text)) return;

    memset(out, 0, sizeof(out));
    count = UI_CollectFrameTree(button, out, 4);

    T_EQ((int)count, 2);
    T_ASSERT(out[0] == button);
    T_ASSERT(out[1] == text);
}

TEST(menu_fdf, collect_frame_tree_skips_editbox_text_frame) {
    frameDef_t const *out[4];
    uint32_t count;
    frameDef_t *editbox;

    reset_ui_state();
    parse_fdf("collect_editbox_text.fdf",
              "Frame \"EDITBOX\" \"Edit\" {"
              " EditTextFrame \"EditText\","
              " Frame \"TEXT\" \"EditText\" { Text \"x\", }"
              "}");

    editbox = UI_FindFrame("Edit");
    if (!require_not_null(editbox)) return;

    memset(out, 0, sizeof(out));
    count = UI_CollectFrameTree(editbox, out, 4);

    T_EQ((int)count, 1);
    T_ASSERT(out[0] == editbox);
}

TEST(menu_fdf, collect_frame_tree_returns_total_when_truncated) {
    frameDef_t const *out[2];
    uint32_t count;
    frameDef_t *root;

    reset_ui_state();
    parse_fdf("collect_truncated.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Frame \"FRAME\" \"A\" { }"
              " Frame \"FRAME\" \"B\" { }"
              " Frame \"FRAME\" \"C\" { }"
              "}");

    root = UI_FindFrame("Root");
    if (!require_not_null(root)) return;

    memset(out, 0, sizeof(out));
    count = UI_CollectFrameTree(root, out, 2);

    T_EQ((int)count, 4);
    T_ASSERT(out[0] == root);
    T_NOT_NULL(out[1]);
}

TEST(menu_fdf, find_child_frame_descends_recursively) {
    frameDef_t *root;
    frameDef_t *found;

    reset_ui_state();
    parse_fdf("find_child.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Frame \"FRAME\" \"L1\" {"
              "  Frame \"FRAME\" \"L2\" { }"
              " }"
              "}");

    root = UI_FindFrame("Root");
    if (!require_not_null(root)) return;

    found = UI_FindChildFrame(root, "L2");
    if (!require_not_null(found)) return;
    T_STREQ(found->Name, "L2");
}

TEST(menu_fdf, find_child_frame_type_descends_through_control_wrapper) {
    frameDef_t *root;
    frameDef_t *found;

    reset_ui_state();
    parse_fdf("find_child_type.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Frame \"CONTROL\" \"Decorated\" {"
              "  Frame \"FRAME\" \"Inner\" {"
              "   Frame \"LISTBOX\" \"Rows\" { }"
              "  }"
              " }"
              "}");

    root = UI_FindFrame("Root");
    if (!require_not_null(root)) return;

    found = UI_FindChildFrameType(root, FT_LISTBOX);
    if (!require_not_null(found)) return;
    T_STREQ(found->Name, "Rows");
}

TEST(menu_fdf, programmatic_setpoint_maps_to_points) {
    FRAMEDEF root;
    FRAMEDEF child;

    reset_ui_state();

    UI_InitFrame(&root, FT_FRAME);
    strcpy(root.Name, "Root");

    UI_InitFrame(&child, FT_FRAME);
    strcpy(child.Name, "Child");

    UI_SetPoint(&child, FRAMEPOINT_CENTER, &root, FRAMEPOINT_TOPLEFT, 0.11f, -0.22f);

    T_EQ(child.Points.x[FPP_MID].used, 1);
    T_EQ(child.Points.y[FPP_MID].used, 1);
    T_EQ(child.Points.x[FPP_MID].targetPos, FPP_MIN);
    T_EQ(child.Points.y[FPP_MID].targetPos, FPP_MIN);
    T_FEQ(child.Points.x[FPP_MID].offset, 0.11f, 0.01f);
    T_FEQ(child.Points.y[FPP_MID].offset, -0.22f, 0.01f);
    T_ASSERT(child.Points.x[FPP_MID].relativeTo == &root);
    T_ASSERT(child.Points.y[FPP_MID].relativeTo == &root);
}

TEST(menu_fdf, programmatic_setallpoints_sets_both_axes) {
    FRAMEDEF frame;

    reset_ui_state();
    UI_InitFrame(&frame, FT_FRAME);
    UI_SetAllPoints(&frame);

    T_EQ(frame.Points.x[FPP_MIN].used, 1);
    T_EQ(frame.Points.x[FPP_MAX].used, 1);
    T_EQ(frame.Points.y[FPP_MIN].used, 1);
    T_EQ(frame.Points.y[FPP_MAX].used, 1);
}

/* --- SetPoint: coverage for each FRAMEPOINT position --- */

TEST(menu_fdf, setpoint_top_maps_mid_x_max_y) {
    frameDef_t *child;

    reset_ui_state();
    parse_fdf("setpoint_top.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Frame \"FRAME\" \"Child\" {"
              "  SetPoint TOP, \"Root\", TOP, 0.03, -0.07,"
              " }"
              "}");

    child = UI_FindFrame("Child");
    if (!require_not_null(child)) return;

    T_EQ(child->Points.x[FPP_MID].used, 1);
    T_EQ(child->Points.x[FPP_MID].targetPos, FPP_MID);
    T_FEQ(child->Points.x[FPP_MID].offset, 0.03f, 0.01f);

    T_EQ(child->Points.y[FPP_MIN].used, 1);
    T_EQ(child->Points.y[FPP_MIN].targetPos, FPP_MIN);
    T_FEQ(child->Points.y[FPP_MIN].offset, -0.07f, 0.01f);
}

TEST(menu_fdf, setpoint_topright_maps_max_x_max_y) {
    frameDef_t *child;

    reset_ui_state();
    parse_fdf("setpoint_topright.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Frame \"FRAME\" \"Child\" {"
              "  SetPoint TOPRIGHT, \"Root\", TOPRIGHT, 0.05, -0.10,"
              " }"
              "}");

    child = UI_FindFrame("Child");
    if (!require_not_null(child)) return;

    T_EQ(child->Points.x[FPP_MAX].used, 1);
    T_EQ(child->Points.x[FPP_MAX].targetPos, FPP_MAX);
    T_FEQ(child->Points.x[FPP_MAX].offset, 0.05f, 0.01f);

    T_EQ(child->Points.y[FPP_MIN].used, 1);
    T_EQ(child->Points.y[FPP_MIN].targetPos, FPP_MIN);
    T_FEQ(child->Points.y[FPP_MIN].offset, -0.10f, 0.01f);
}

TEST(menu_fdf, setpoint_left_maps_min_x_mid_y) {
    frameDef_t *child;

    reset_ui_state();
    parse_fdf("setpoint_left.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Frame \"FRAME\" \"Child\" {"
              "  SetPoint LEFT, \"Root\", LEFT, 0.02, 0.04,"
              " }"
              "}");

    child = UI_FindFrame("Child");
    if (!require_not_null(child)) return;

    T_EQ(child->Points.x[FPP_MIN].used, 1);
    T_EQ(child->Points.x[FPP_MIN].targetPos, FPP_MIN);
    T_FEQ(child->Points.x[FPP_MIN].offset, 0.02f, 0.01f);

    T_EQ(child->Points.y[FPP_MID].used, 1);
    T_EQ(child->Points.y[FPP_MID].targetPos, FPP_MID);
    T_FEQ(child->Points.y[FPP_MID].offset, 0.04f, 0.01f);
}

TEST(menu_fdf, setpoint_center_maps_mid_x_mid_y) {
    frameDef_t *child;

    reset_ui_state();
    parse_fdf("setpoint_center.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Frame \"FRAME\" \"Child\" {"
              "  SetPoint CENTER, \"Root\", CENTER, 0.0, 0.0,"
              " }"
              "}");

    child = UI_FindFrame("Child");
    if (!require_not_null(child)) return;

    T_EQ(child->Points.x[FPP_MID].used, 1);
    T_EQ(child->Points.x[FPP_MID].targetPos, FPP_MID);
    T_FEQ(child->Points.x[FPP_MID].offset, 0.0f, 0.01f);

    T_EQ(child->Points.y[FPP_MID].used, 1);
    T_EQ(child->Points.y[FPP_MID].targetPos, FPP_MID);
    T_FEQ(child->Points.y[FPP_MID].offset, 0.0f, 0.01f);
}

TEST(menu_fdf, setpoint_right_maps_max_x_mid_y) {
    frameDef_t *child;

    reset_ui_state();
    parse_fdf("setpoint_right.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Frame \"FRAME\" \"Child\" {"
              "  SetPoint RIGHT, \"Root\", RIGHT, -0.06, 0.0,"
              " }"
              "}");

    child = UI_FindFrame("Child");
    if (!require_not_null(child)) return;

    T_EQ(child->Points.x[FPP_MAX].used, 1);
    T_EQ(child->Points.x[FPP_MAX].targetPos, FPP_MAX);
    T_FEQ(child->Points.x[FPP_MAX].offset, -0.06f, 0.01f);

    T_EQ(child->Points.y[FPP_MID].used, 1);
    T_EQ(child->Points.y[FPP_MID].targetPos, FPP_MID);
    T_FEQ(child->Points.y[FPP_MID].offset, 0.0f, 0.01f);
}

TEST(menu_fdf, setpoint_bottomleft_maps_min_x_min_y) {
    frameDef_t *child;

    reset_ui_state();
    parse_fdf("setpoint_bottomleft.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Frame \"FRAME\" \"Child\" {"
              "  SetPoint BOTTOMLEFT, \"Root\", BOTTOMLEFT, 0.01, 0.02,"
              " }"
              "}");

    child = UI_FindFrame("Child");
    if (!require_not_null(child)) return;

    T_EQ(child->Points.x[FPP_MIN].used, 1);
    T_EQ(child->Points.x[FPP_MIN].targetPos, FPP_MIN);
    T_FEQ(child->Points.x[FPP_MIN].offset, 0.01f, 0.01f);

    T_EQ(child->Points.y[FPP_MAX].used, 1);
    T_EQ(child->Points.y[FPP_MAX].targetPos, FPP_MAX);
    T_FEQ(child->Points.y[FPP_MAX].offset, 0.02f, 0.01f);
}

TEST(menu_fdf, setpoint_bottom_maps_mid_x_min_y) {
    frameDef_t *child;

    reset_ui_state();
    parse_fdf("setpoint_bottom.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Frame \"FRAME\" \"Child\" {"
              "  SetPoint BOTTOM, \"Root\", BOTTOM, 0.0, 0.08,"
              " }"
              "}");

    child = UI_FindFrame("Child");
    if (!require_not_null(child)) return;

    T_EQ(child->Points.x[FPP_MID].used, 1);
    T_EQ(child->Points.x[FPP_MID].targetPos, FPP_MID);
    T_FEQ(child->Points.x[FPP_MID].offset, 0.0f, 0.01f);

    T_EQ(child->Points.y[FPP_MAX].used, 1);
    T_EQ(child->Points.y[FPP_MAX].targetPos, FPP_MAX);
    T_FEQ(child->Points.y[FPP_MAX].offset, 0.08f, 0.01f);
}

TEST(menu_fdf, setpoint_bottomright_maps_max_x_min_y) {
    frameDef_t *child;

    reset_ui_state();
    parse_fdf("setpoint_bottomright.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Frame \"FRAME\" \"Child\" {"
              "  SetPoint BOTTOMRIGHT, \"Root\", BOTTOMRIGHT, -0.04, 0.05,"
              " }"
              "}");

    child = UI_FindFrame("Child");
    if (!require_not_null(child)) return;

    T_EQ(child->Points.x[FPP_MAX].used, 1);
    T_EQ(child->Points.x[FPP_MAX].targetPos, FPP_MAX);
    T_FEQ(child->Points.x[FPP_MAX].offset, -0.04f, 0.01f);

    T_EQ(child->Points.y[FPP_MAX].used, 1);
    T_EQ(child->Points.y[FPP_MAX].targetPos, FPP_MAX);
    T_FEQ(child->Points.y[FPP_MAX].offset, 0.05f, 0.01f);
}

/* --- SetPoint: center-mutex behavior --- */

TEST(menu_fdf, setpoint_edge_overrides_and_clears_center) {
    FRAMEDEF frame;

    reset_ui_state();
    UI_InitFrame(&frame, FT_FRAME);

    /* Set CENTER first — both mid slots occupied */
    UI_SetPoint(&frame, FRAMEPOINT_CENTER, NULL, FRAMEPOINT_CENTER, 0.5f, 0.5f);
    T_EQ(frame.Points.x[FPP_MID].used, 1);
    T_EQ(frame.Points.y[FPP_MID].used, 1);

    /* Set TOPLEFT — should clear x-mid and y-mid, then fill x-min and y-min */
    UI_SetPoint(&frame, FRAMEPOINT_TOPLEFT, NULL, FRAMEPOINT_TOPLEFT, 0.0f, 0.0f);
    T_EQ(frame.Points.x[FPP_MID].used, 0);
    T_EQ(frame.Points.x[FPP_MIN].used, 1);
    T_EQ(frame.Points.y[FPP_MID].used, 0);
    T_EQ(frame.Points.y[FPP_MIN].used, 1);
}

TEST(menu_fdf, setpoint_center_ignored_when_edges_set) {
    FRAMEDEF frame;

    reset_ui_state();
    UI_InitFrame(&frame, FT_FRAME);

    /* Anchor x and y edges via TOPLEFT + BOTTOMRIGHT */
    UI_SetPoint(&frame, FRAMEPOINT_TOPLEFT, NULL, FRAMEPOINT_TOPLEFT, 0.0f, 0.0f);
    UI_SetPoint(&frame, FRAMEPOINT_BOTTOMRIGHT, NULL, FRAMEPOINT_BOTTOMRIGHT, 0.0f, 0.0f);

    /* Attempt to set CENTER — should be ignored on both axes */
    UI_SetPoint(&frame, FRAMEPOINT_CENTER, NULL, FRAMEPOINT_CENTER, 0.5f, 0.5f);

    T_EQ(frame.Points.x[FPP_MID].used, 0);
    T_EQ(frame.Points.y[FPP_MID].used, 0);
    /* Edges must still be intact */
    T_EQ(frame.Points.x[FPP_MIN].used, 1);
    T_EQ(frame.Points.x[FPP_MAX].used, 1);
    T_EQ(frame.Points.y[FPP_MIN].used, 1);
    T_EQ(frame.Points.y[FPP_MAX].used, 1);
}

/* --- SetAllPoints: detailed field verification --- */

TEST(menu_fdf, setallpoints_zero_offsets_and_target_positions) {
    FRAMEDEF frame;

    reset_ui_state();
    UI_InitFrame(&frame, FT_FRAME);
    UI_SetAllPoints(&frame);

    /* TOPLEFT anchor: x[MIN] left->left, y[MIN] top->top */
    T_FEQ(frame.Points.x[FPP_MIN].offset, 0.0f, 0.01f);
    T_EQ(frame.Points.x[FPP_MIN].targetPos, FPP_MIN);
    T_NULL(frame.Points.x[FPP_MIN].relativeTo);

    T_FEQ(frame.Points.y[FPP_MIN].offset, 0.0f, 0.01f);
    T_EQ(frame.Points.y[FPP_MIN].targetPos, FPP_MIN);
    T_NULL(frame.Points.y[FPP_MIN].relativeTo);

    /* BOTTOMRIGHT anchor: x[MAX] right->right, y[MAX] bottom->bottom */
    T_FEQ(frame.Points.x[FPP_MAX].offset, 0.0f, 0.01f);
    T_EQ(frame.Points.x[FPP_MAX].targetPos, FPP_MAX);
    T_NULL(frame.Points.x[FPP_MAX].relativeTo);

    T_FEQ(frame.Points.y[FPP_MAX].offset, 0.0f, 0.01f);
    T_EQ(frame.Points.y[FPP_MAX].targetPos, FPP_MAX);
    T_NULL(frame.Points.y[FPP_MAX].relativeTo);

    /* Center slot must remain unused */
    T_EQ(frame.Points.x[FPP_MID].used, 0);
    T_EQ(frame.Points.y[FPP_MID].used, 0);
}

TEST(menu_fdf, setallpoints_with_relative_frame_propagates_to_both_anchors) {
    frameDef_t *child;

    reset_ui_state();
    parse_fdf("setallpoints_rel.fdf",
              "Frame \"FRAME\" \"Anchor\" { Width 0.8, Height 0.6, }"
              "Frame \"FRAME\" \"Child\" { SetAllPoints, }");

    child = UI_FindFrame("Child");
    if (!require_not_null(child)) return;

    /* SetAllPoints via FDF uses NULL relativeTo (resolved at layout time) */
    T_EQ(child->Points.x[FPP_MIN].used, 1);
    T_EQ(child->Points.x[FPP_MAX].used, 1);
    T_EQ(child->Points.y[FPP_MIN].used, 1);
    T_EQ(child->Points.y[FPP_MAX].used, 1);
    T_FEQ(child->Points.x[FPP_MIN].offset, 0.0f, 0.01f);
    T_FEQ(child->Points.x[FPP_MAX].offset, 0.0f, 0.01f);
    T_FEQ(child->Points.y[FPP_MIN].offset, 0.0f, 0.01f);
    T_FEQ(child->Points.y[FPP_MAX].offset, 0.0f, 0.01f);
}

/* MultiBoard.fdf (ROC and TFT) anchors MultiboardTitleBackdrop's right edge to the minimize button and then says
 * SetAllPoints, the only retail frame that does both.  SetAllPoints fills the anchors the frame left open; it used to
 * overwrite the right edge with the parent's, so the title strip covered the button instead of hugging it. */
TEST(menu_fdf, setallpoints_keeps_the_frames_own_setpoints) {
    frameDef_t *button, *title;

    reset_ui_state();
    parse_fdf("setallpoints_after_setpoint.fdf",
              "Frame \"FRAME\" \"Board\" { Height 0.024, Width 0.024,"
              " Frame \"FRAME\" \"Button\" { SetAllPoints, }"
              " Frame \"BACKDROP\" \"Strip\" { Width 0.2f,"
              "  SetPoint TOPRIGHT, \"Button\", TOPLEFT, 0.0057, 0.0,"
              "  SetPoint BOTTOMRIGHT, \"Button\", BOTTOMLEFT, 0.0057, 0.0,"
              "  UseActiveContext, SetAllPoints, }"
              "}");

    button = UI_FindFrame("Button");
    title = UI_FindFrame("Strip");
    if (!require_not_null(button) || !require_not_null(title)) return;
    T_EQ(title->Points.x[FPP_MAX].used, 1);
    T_ASSERT(title->Points.x[FPP_MAX].relativeTo == button);
    T_EQ(title->Points.x[FPP_MAX].targetPos, FPP_MIN);
    T_FEQ(title->Points.x[FPP_MAX].offset, 0.0057f, 0.0001f);
    T_ASSERT(title->Points.y[FPP_MIN].relativeTo == button);
    T_ASSERT(title->Points.y[FPP_MAX].relativeTo == button);
    /* The left edge the SetPoints left open comes from SetAllPoints: the parent's left. */
    T_EQ(title->Points.x[FPP_MIN].used, 1);
    T_NULL(title->Points.x[FPP_MIN].relativeTo);
    T_EQ(title->Points.x[FPP_MIN].targetPos, FPP_MIN);
    /* A frame with no SetPoint of its own still fills its parent. */
    T_EQ(button->Points.x[FPP_MIN].used, 1);
    T_EQ(button->Points.x[FPP_MAX].used, 1);
    T_NULL(button->Points.x[FPP_MAX].relativeTo);
}

TEST(menu_fdf, text_uses_key_when_no_stringlist_entry_exists) {
    frameDef_t *text;

    reset_ui_state();
    parse_fdf("text_key_passthrough.fdf",
              "Frame \"TEXT\" \"TextA\" {"
              " Text \"TRIGSTR_999\","
              "}");

    text = UI_FindFrame("TextA");
    if (!require_not_null(text)) return;
    T_STREQ(text->Text, "TRIGSTR_999");
}

TEST(menu_fdf, long_stringlist_text_uses_dynamic_storage) {
    frameDef_t *text;

    reset_ui_state();
    parse_fdf("long_text.fdf",
              "StringList { LONG_TEXT "
              "\"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
              "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789\","
              "}"
              "Frame \"TEXT\" \"TextA\" {"
              " Text \"LONG_TEXT\","
              "}");

    text = UI_FindFrame("TextA");
    if (!require_not_null(text)) return;
    T_EQ(strlen(text->Text), 124);
    T_ASSERT(text->Text != text->TextStorage);
    T_NULL(text->Tip);
    T_NULL(text->Ubertip);
}

TEST(menu_fdf, duplicate_name_prefers_first_template) {
    frameDef_t *found;

    reset_ui_state();
    parse_fdf("dup_name.fdf",
              "Frame \"FRAME\" \"Dup\" { Width 0.10, }"
              "Frame \"FRAME\" \"Dup\" { Width 0.20, }");

    found = UI_FindFrame("Dup");
    if (!require_not_null(found)) return;
    T_FEQ(found->Width, 0.10f, 0.01f);
}

TEST(menu_fdf, unknown_token_does_not_crash_existing_definitions) {
    frameDef_t *good;

    reset_ui_state();
    parse_fdf("unknown_token.fdf",
              "Frame \"FRAME\" \"Good\" { Width 0.5, }"
              "Frame \"FRAME\" \"Bad\" { UnknownThing 1, }");

    good = UI_FindFrame("Good");
    if (!require_not_null(good)) return;
    T_FEQ(good->Width, 0.5f, 0.01f);
}

TEST(menu_fdf, single_line_text_auto_height_uses_fdf_font_size) {
    frameDef_t *root;

    reset_ui_state();
    fake_text_size = MAKE(vec2_t, 0.050f, 0.016f);
    fake_wide_text = "GAMEPORT_INFO";
    parse_fdf("text-height.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Width 0.8, Height 0.6,"
              " Frame \"TEXT\" \"AutoLabel\" {"
              "  SetPoint TOPLEFT, \"Root\", TOPLEFT, 0.1, -0.1,"
              "  FrameFont \"MasterFont\", 0.013, \"\","
              "  Text \"COLON_RESOLUTION\","
              " }"
              " Frame \"TEXT\" \"WrappedInfo\" {"
              "  Width 0.2,"
              "  SetPoint TOPLEFT, \"AutoLabel\", BOTTOMLEFT, 0.0, -0.03,"
              "  FrameFont \"MasterFont\", 0.013, \"\","
              "  Text \"GAMEPORT_INFO\","
              " }"
              " Frame \"TEXT\" \"WidthLabel\" {"
              "  Width 0.275,"
              "  SetPoint TOPLEFT, \"WrappedInfo\", BOTTOMLEFT, 0.0, -0.03,"
              "  FrameFont \"MasterFont\", 0.013, \"\","
              "  Text \"PROFILE_LIST\","
              " }"
              "}");

    root = UI_FindFrame("Root");
    if (!require_not_null(root)) return;

    UI_DrawFrame(root);
    fake_wide_text = NULL;

    T_EQ(captured_text_draws, 3);
    T_FEQ(captured_text_rects[0].h, 0.013f, 0.0001f);
    T_FEQ(captured_text_rects[1].h, 0.016f, 0.0001f);
    /* SinglePlayerMenu's "Profil-Liste:" has a Width and no Height; one line of it is one font size tall, as in retail,
     * not the taller TrueType line box that dropped the profile list 0.007 below the 1.29.2 capture. */
    T_FEQ(captured_text_rects[2].h, 0.013f, 0.0001f);
}

TEST(menu_fdf, campaign_difficulty_rejects_invalid_preference_and_isolates_melee_maps) {
    uint32_t difficulty = 99;
    char const *invalid[] = {
        "", "-1", "+1", "3", "4", "1junk", " 1", "1 ",
        "9999999999999999999999999999", "0x1", "1.0",
    };

    T_ASSERT(WC3_ParseCampaignDifficulty("0", &difficulty));
    T_EQ(difficulty, WC3_CAMPAIGN_DIFFICULTY_EASY);
    T_ASSERT(WC3_ParseCampaignDifficulty("01", &difficulty));
    T_EQ(difficulty, WC3_CAMPAIGN_DIFFICULTY_NORMAL);
    T_ASSERT(WC3_ParseCampaignDifficulty("2", &difficulty));
    T_EQ(difficulty, WC3_CAMPAIGN_DIFFICULTY_HARD);
    T_ASSERT(!WC3_ParseCampaignDifficulty(NULL, &difficulty));
    T_ASSERT(!WC3_ParseCampaignDifficulty("1", NULL));
    FOR_LOOP(i, sizeof(invalid) / sizeof(invalid[0])) {
        difficulty = 99;
        T_ASSERT(!WC3_ParseCampaignDifficulty(invalid[i], &difficulty));
        T_EQ(difficulty, 99);
        T_EQ(WC3_CampaignDifficultyOrNormal(invalid[i]), WC3_CAMPAIGN_DIFFICULTY_NORMAL);
    }
    T_EQ(WC3_CampaignDifficultyOrNormal(NULL), WC3_CAMPAIGN_DIFFICULTY_NORMAL);

    T_ASSERT(WC3_IsCampaignMap("Maps\\Campaign\\Human02.w3m"));
    T_ASSERT(WC3_IsCampaignMap("maps/campaign/human02.w3m"));
    T_ASSERT(WC3_IsCampaignMap("Maps\\FrozenThrone\\Campaign\\HumanX01.w3x"));
    T_ASSERT(WC3_IsCampaignMap("maps/frozenthrone/campaign/humanx01.w3x"));
    T_ASSERT(!WC3_IsCampaignMap("Maps\\Melee\\Test.w3m"));
    T_ASSERT(!WC3_IsCampaignMap(NULL));
    T_EQ(WC3_InitialGameDifficulty("Maps\\Campaign\\Human02.w3m", "2"), 2);
    T_EQ(WC3_InitialGameDifficulty("Maps/FrozenThrone/Campaign/HumanX01.w3x", "0"), 0);
    T_EQ(WC3_InitialGameDifficulty("Maps/Campaign/Human02.w3m", "2junk"), 1);
    T_EQ(WC3_InitialGameDifficulty("Maps\\Melee\\Test.w3m", "2"), 1);
    T_EQ(WC3_InitialGameDifficulty(NULL, "2"), 1);
}

TEST(menu_fdf, campaign_difficulty_registration_marks_loaded_setting_archived) {
    menuImport_t saved = mi;
    char previous_value[64];
    cvar_t *preference;
    char const *config_path = Test_TempPath("difficulty-menu-config.cfg");
    char config_line[1024];
    bool found_archived_preference = false;
    FILE *file;

    test_command_imports();
    reset_ui_state();
    snprintf(previous_value, sizeof(previous_value), "%s",
             Cvar_String(WC3_CAMPAIGN_DIFFICULTY_CVAR, WC3_CAMPAIGN_DIFFICULTY_DEFAULT));
    Cvar_Set(WC3_CAMPAIGN_DIFFICULTY_CVAR, "2");
    captured_registered_cvar_name[0] = 0;
    captured_registered_cvar_default[0] = 0;
    captured_registered_cvar_flags = 0;
    mi.Printf = test_ui_printf;
    mi.FS_ReadFile = test_missing_fs_read;
    mi.FS_FreeFile = test_fs_free_file;
    mi.Cvar_String = test_cvar_string;
    mi.Cvar_Register = test_cvar_register;
    M_Init();

    T_STREQ(captured_registered_cvar_name, WC3_CAMPAIGN_DIFFICULTY_CVAR);
    T_STREQ(captured_registered_cvar_default, WC3_CAMPAIGN_DIFFICULTY_DEFAULT);
    T_ASSERT(captured_registered_cvar_flags & CVAR_ARCHIVE);
    preference = Cvar_Get(WC3_CAMPAIGN_DIFFICULTY_CVAR, "1", 0);
    T_NOT_NULL(preference);
    if (preference) {
        T_STREQ(preference->string, "2");
        T_ASSERT(preference->flags & CVAR_ARCHIVE);
    }
    Cvar_WriteConfig(config_path);
    file = fopen(config_path, "rb");
    T_NOT_NULL(file);
    if (file) {
        while (fgets(config_line, sizeof(config_line), file)) {
            if (strstr(config_line, "seta wc3_campaign_difficulty \"2\""))
                found_archived_preference = true;
        }
        T_ASSERT(found_archived_preference);
        fclose(file);
    }
    M_Shutdown();
    Cvar_Set(WC3_CAMPAIGN_DIFFICULTY_CVAR, previous_value);
    mi = saved;
}

TEST(menu_fdf, gameplay_ignores_stale_glue_hit_test_cache) {
    menuImport_t saved = mi;
    frameDef_t *root;
    frameDef_t *button;

    reset_ui_state();
    mi.FS_ReadFile = test_missing_fs_read;
    mi.FS_FreeFile = test_fs_free_file;
    mi.Cvar_String = test_cvar_string;
    mi.Cmd_ExecuteText = test_cmd_execute_text;

    /* A startup map enters the initialized runtime with no standalone screen. */
    test_map = "Maps\\Campaign\\Human02.w3m";
    M_Init();

    parse_fdf("gameplay_input_ownership.fdf",
              "Frame \"FRAME\" \"InputOwnershipRoot\" {"
              " Width 0.8, Height 0.6,"
              " Frame \"GLUETEXTBUTTON\" \"StaleMenuButton\" {"
              "  Width 0.2, Height 0.1,"
              "  SetPoint TOPLEFT, \"InputOwnershipRoot\", TOPLEFT, 0.1, -0.1,"
              " }"
              "}");

    root = UI_FindFrame("InputOwnershipRoot");
    button = UI_FindFrame("StaleMenuButton");
    if (!require_not_null(root) || !require_not_null(button)) {
        M_Shutdown();
        test_map = "";
        mi = saved;
        return;
    }
    UI_SetOnClick(button, "test_stale_menu_click");

    /* Simulate the retained rectangle from the last glue draw. The cache is
     * still hit-testable internally, but gameplay must not dispatch through it. */
    UI_DrawFrame(root);
    T_ASSERT(UI_HitTest(0.15f, 0.15f) != NULL);
    captured_command[0] = '\0';
    T_ASSERT(!M_MouseEvent(MENU_MOUSE_UP, 188, 144, 1, 0));
    T_STREQ(captured_command, "");

    M_Shutdown();
    test_map = "";
    mi = saved;
}

TEST(menu_fdf, glue_checkbox_toggles_and_draws_check_highlight) {
    frameDef_t *root;
    frameDef_t *checkbox;

    reset_ui_state();
    parse_fdf("checkbox.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Width 0.8, Height 0.6,"
              " Frame \"GLUECHECKBOX\" \"OptionCheck\" {"
              "  Width 0.024, Height 0.024,"
              "  SetPoint TOPLEFT, \"Root\", TOPLEFT, 0.1, -0.1,"
              "  ControlBackdrop \"OptionBackdrop\","
              "  Frame \"BACKDROP\" \"OptionBackdrop\" {"
              "   BackdropBackground \"Textures\\\\Black32.blp\","
              "  }"
              "  CheckBoxCheckHighlight \"OptionCheckMark\","
              "  Frame \"HIGHLIGHT\" \"OptionCheckMark\" {"
              "   HighlightType \"FILETEXTURE\","
              "   HighlightAlphaFile \"Textures\\\\White32.blp\","
              "   HighlightAlphaMode \"BLEND\","
              "  }"
              " }"
              "}");

    root = UI_FindFrame("Root");
    checkbox = UI_FindFrame("OptionCheck");
    if (!require_not_null(root)) return;
    if (!require_not_null(checkbox)) return;

    captured_draw_calls = 0;
    UI_DrawFrame(root);
    T_ASSERT(!checkbox->CheckBox.Checked);
    T_EQ(captured_draw_calls, 1);

    test_mouse_pos.x = 130;
    test_mouse_pos.y = 130;
    M_MouseEvent(MENU_MOUSE_DOWN, 130, 130, 1, 0);
    M_MouseEvent(MENU_MOUSE_UP, 130, 130, 1, 0);
    captured_draw_calls = 0;
    UI_DrawFrame(root);
    T_ASSERT(checkbox->CheckBox.Checked);
    T_EQ(captured_draw_calls, 2);

    M_MouseEvent(MENU_MOUSE_DOWN, 130, 130, 1, 0);
    M_MouseEvent(MENU_MOUSE_UP, 130, 130, 1, 0);
    captured_draw_calls = 0;
    UI_DrawFrame(root);
    T_ASSERT(!checkbox->CheckBox.Checked);
    T_EQ(captured_draw_calls, 1);
}

TEST(menu_fdf, control_map_list_receives_mouse_clicks) {
    frameDef_t *root;
    frameDef_t *list;
    uiMapListState_t state = {0};

    reset_ui_state();
    mi.Cmd_ExecuteText = test_cmd_execute_text;
    parse_fdf("control_map_list.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Width 0.8, Height 0.6,"
              " Frame \"CONTROL\" \"MapListBox\" {"
              "  Width 0.3, Height 0.1,"
              "  SetPoint TOPLEFT, \"Root\", TOPLEFT, 0.1, -0.1,"
              " }"
              "}");

    root = UI_FindFrame("Root");
    list = UI_FindFrame("MapListBox");
    if (!require_not_null(root)) return;
    if (!require_not_null(list)) return;

    state.count = 2;
    snprintf(state.items[0].name, sizeof(state.items[0].name), "Campaign One");
    snprintf(state.items[1].name, sizeof(state.items[1].name), "Campaign Two");
    UI_BindMapList(list, &state, NULL, 4, "test_map_list_select %u");

    T_EQ(list->Type, FT_CONTROL);
    T_NOT_NULL(list->event_handler);

    /* Populate the layout cache, then click in the first 0.019-high row. */
    UI_DrawFrame(root);
    captured_command[0] = '\0';
    M_MouseEvent(MENU_MOUSE_DOWN, 188, 144, 1, 0);
    M_MouseEvent(MENU_MOUSE_UP, 188, 144, 1, 0);
    T_STREQ(captured_command, "test_map_list_select 0");
}

TEST(menu_fdf, popup_menu_hover_sets_flag_on_middle_row) {
    frameDef_t *root;
    frameDef_t *popup;

    reset_ui_state();
    parse_fdf("popup_hover.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Width 0.8, Height 0.6,"
              " Frame \"POPUPMENU\" \"GameMenu\" {"
              "  Width 0.18, Height 0.025,"
              /* FDF top-anchor Y offsets are positive upward, so -0.1 places the popup on-screen at y=0.1. */
              "  SetPoint TOPLEFT, \"Root\", TOPLEFT, 0.1, -0.1,"
              " }"
              "}");

    root = UI_FindFrame("Root");
    popup = UI_FindFrame("GameMenu");
    if (!require_not_null(root)) return;
    if (!require_not_null(popup)) return;

    /* Draw once to populate layout rects */
    UI_DrawFrame(root);

    /* The popup is at (0.1, 0.1) with size (0.18, 0.025) in FDF coords.
     * Window is 1000x750, scene is (0,0,0.8,0.6).
     * pixel = fdf * (1000/0.8, 750/0.6). */
    float mid_x = 0.1f + 0.18f * 0.5f;  /* 0.19 */
    float mid_y = 0.1f + 0.025f * 0.5f; /* 0.1125 */
    int px = (int)(mid_x / 0.8f * 1000.0f);
    int py = (int)(mid_y / 0.6f * 750.0f);

    M_MouseEvent(MENU_MOUSE_MOVE, px, py, 0, 0);

    T_ASSERT(popup->ui_flags & UIFLAG_HOVERED);
}

TEST(menu_fdf, button1_dropdown_backdrop_gets_hover_highlight) {
    frameDef_t *root;

    reset_ui_state();
    parse_fdf("dropdown_hover.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Width 0.8, Height 0.6,"
              " Frame \"HIGHLIGHT\" \"StandardBorderedButtonMouseOverHighlightTemplate\" {"
              "  HighlightType \"FILETEXTURE\","
              "  HighlightAlphaFile \"Textures\\\\Hover.blp\","
              "  HighlightAlphaMode \"ADD\","
              " }"
              " Frame \"POPUPMENU\" \"NameMenu\" {"
              "  Width 0.178125, Height 0.025,"
              "  SetPoint TOPLEFT, \"Root\", TOPLEFT, 0.1, -0.1,"
              "  ControlBackdrop \"PlayerSlotPopupMenuBackdrop\","
              "  Frame \"BACKDROP\" \"PlayerSlotPopupMenuBackdrop\" {"
              "   BackdropBackground \"UI\\\\Widgets\\\\Glues\\\\GlueScreen-Button1-BackdropBackground.blp\","
              "   BackdropEdgeFile \"UI\\\\Widgets\\\\Glues\\\\GlueScreen-Button1-BorderedBackdropBorder.blp\","
              "  }"
              " }"
              "}");

    root = UI_FindFrame("Root");
    if (!require_not_null(root)) return;
    T_NULL(hover_texture);

    test_mouse_pos.x = 130;
    test_mouse_pos.y = 130;
    UI_DrawFrame(root);
    M_MouseEvent(MENU_MOUSE_MOVE, 130, 130, 0, 0);
    captured_hover_draws = 0;
    UI_DrawFrame(root);

    T_NOT_NULL(hover_texture);
    T_EQ(captured_hover_draws, 1);
}

TEST(menu_fdf, backdrop_edge_without_corner_size_logs_error) {
    frameDef_t *root;

    reset_ui_state();
    parse_fdf("bad_backdrop.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Width 0.8, Height 0.6,"
              " Frame \"BACKDROP\" \"BrokenPanel\" {"
              "  Width 0.3, Height 0.2,"
              "  SetPoint CENTER, \"Root\", CENTER, 0, 0,"
              "  BackdropBackground \"Textures\\\\Black32.blp\","
              "  BackdropEdgeFile \"Textures\\\\White32.blp\","
              "  BackdropCornerFlags \"UL|UR|BL|BR|T|L|B|R\","
              " }"
              "}");

    root = UI_FindFrame("Root");
    if (!require_not_null(root)) return;
    UI_DrawFrame(root);
    T_ASSERT(strstr(captured_printf, "BackdropCornerSize is zero") != NULL);
}

TEST(menu_fdf, editbox_without_text_frame_click_focus_accepts_text_input) {
    frameDef_t *root;
    frameDef_t *editbox;

    reset_ui_state();
    parse_fdf("editbox_input.fdf",
              "Frame \"FRAME\" \"Root\" {"
              " Width 0.8, Height 0.6,"
              " Frame \"EDITBOX\" \"ChatEditBox\" {"
              "  Width 0.3, Height 0.04,"
              "  SetPoint TOPLEFT, \"Root\", TOPLEFT, 0.1, -0.1,"
              " }"
              "}");

    root = UI_FindFrame("Root");
    editbox = UI_FindFrame("ChatEditBox");
    if (!require_not_null(root)) return;
    if (!require_not_null(editbox)) return;

    test_mouse_pos.x = 130;
    test_mouse_pos.y = 130;
    UI_DrawFrame(root);
    M_MouseEvent(MENU_MOUSE_DOWN, 130, 130, 1, 0);
    captured_draw_calls = 0;
    UI_DrawFrame(root);

    T_ASSERT(UI_EditHasFocus(editbox));
    M_TextInput("hello");
    T_STREQ(UI_EditValue(editbox), "hello");
    T_ASSERT(!M_EditKey(13, 0));
}

TEST(menu_fdf, options_video_mode_command_selects_fixed_or_native_mode) {
    menuImport_t saved = mi;
    char command[64];

    memset(&mi, 0, sizeof(mi));
    mi.Printf = test_ui_printf;
    test_command_imports();
    mi.Cmd_ExecuteText = test_cmd_execute_text;

    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_video_mode 5"); /* a window of fixed size 5: out of fullscreen too */
    T_STREQ(captured_command, "seta vid_native 0\nseta vid_fullscreen 0\nseta vid_mode 5\n");

    captured_command[0] = '\0';
    snprintf(command, sizeof(command), "menu_video_mode %u", (unsigned)video_mode_count());
    Cmd_ExecuteString(command);
    T_STREQ(captured_command, "seta vid_native 1\nseta vid_fullscreen 1\n");

    snprintf(captured_command, sizeof(captured_command), "unchanged");
    snprintf(command, sizeof(command), "menu_video_mode %u", (unsigned)video_mode_count() + 1);
    Cmd_ExecuteString(command);
    T_STREQ(captured_command, "unchanged");

    mi = saved;
}

/* Options, Video, Display: a window of each fixed size, then Borderless (borderless fullscreen at the desktop's size),
 * which the title names when it is set. */
TEST(menu_fdf, options_resolution_popup_appends_and_selects_native_mode) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\OptionsMenu.fdf",
    };
    menuImport_t saved = mi;
    frameDef_t *popup;
    frameDef_t *title;
    frameDef_t *menu;

    load_ui_files(files, sizeof(files) / sizeof(files[0]));
    memset(&mi, 0, sizeof(mi));
    mi.Printf = test_ui_printf;
    test_command_imports();
    mi.GetRenderer = test_get_renderer;
    mi.Cmd_ExecuteText = test_cmd_execute_text;
    mi.Cvar_String = test_cvar_string;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;
    test_vid_native = 1;

    T_ASSERT(optionsMenuScreen.load());
    optionsMenuScreen.init();

    /* Follow the native OptionsMenu ownership hierarchy so the fixture verifies the generated binding contract. */
    popup = UI_FindChildFrame(UI_FindFrame("OptionsMenu"), "ResolutionMenu");
    menu = popup ? UI_FindChildFrame(popup, "ResolutionPopupMenuMenu") : NULL;
    if (!require_not_null(popup) || !require_not_null(menu)) {
        test_vid_native = -1;
        mi = saved;
        return;
    }
    title = UI_FindChildFrame(popup, popup->Popup.TitleFrame);
    if (title) {
        frameDef_t *text = UI_FindChildFrame(title, "StandardPopupMenuTitleTextTemplate");
        if (text) title = text;
    }

    T_EQ(menu->Menu.ItemCount, video_mode_count() + 1);
    T_STREQ(menu->Menu.Items[video_mode_count()].text, "Borderless");
    T_ASSERT(strstr(menu->Menu.Items[0].text, " window") != NULL);
    if (require_not_null(title)) {
        T_STREQ(title->Text, "Borderless");
    }

    test_vid_native = -1;
    mi = saved;
}

TEST(menu_fdf, options_sound_controls_update_archived_audio_cvars) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\OptionsMenu.fdf",
    };
    static struct { cstring_t cvar, label; float full; } const volumes[] = {
        { "s_mastervolume", "Master:", 1.0f },
        { "s_musicvolume", "Music:", 0.18f }, /* client/cl_music.c's default, under the effects */
        { "s_volume", "Sound Effects:", 1.0f },
        { "s_voicevolume", "Voice:", 1.0f },
        { "s_ambientvolume", "Ambience:", 1.0f },
        { "s_uivolume", "Interface:", 1.0f },
    };
    menuImport_t saved = mi;
    frameDef_t *slider, *label, *menu;

    load_ui_files(files, sizeof(files) / sizeof(files[0]));
    memset(&mi, 0, sizeof(mi));
    mi.Printf = test_ui_printf;
    test_command_imports();
    mi.GetRenderer = test_get_renderer;
    mi.Cmd_ExecuteText = test_cmd_execute_text;
    mi.Cvar_String = test_cvar_string;
    mi.Cvar_Set = test_cvar_set;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;

    T_ASSERT(optionsMenuScreen.load());
    optionsMenuScreen.init();
    /* Six sliders, top down, each where a new player has it while its cvar is unset; a slider at 40% of its FDF range
     * (0..10 in steps of 0.5) sets 0.40. */
    FOR_LOOP(i, sizeof(volumes) / sizeof(*volumes)) {
        char name[32];
        snprintf(name, sizeof(name), "%sSlider", volumes[i].cvar), slider = UI_FindFrame(name);
        snprintf(name, sizeof(name), "%sLabel", volumes[i].cvar), label = UI_FindFrame(name);
        if (!require_not_null(slider) || !require_not_null(label)) break;
        T_ASSERT(!slider->hidden && !label->hidden);
        T_STREQ(label->Text, volumes[i].label);
        T_FEQ(slider->Slider.MaxValue, 10.0f, 0.001f);
        T_FEQ(slider->Slider.InitialValue, volumes[i].full * slider->Slider.MaxValue, 0.001f);
        captured_cvar_name[0] = captured_cvar_value[0] = '\0';
        slider->Slider.InitialValue = slider->Slider.MinValue + 0.4f * (slider->Slider.MaxValue - slider->Slider.MinValue);
        optionsMenuScreen.refresh(0);
        T_STREQ(captured_cvar_name, volumes[i].cvar);
        T_STREQ(captured_cvar_value, "0.40");
    }
    /* Output Device lists the system's default and each device; a pick names the device in s_device. */
    menu = UI_FindFrame("s_devicePopupMenuMenu");
    if (require_not_null(menu)) {
        T_EQ(menu->Menu.ItemCount, 3);
        T_STREQ(menu->Menu.Items[2].text, "Headset");
        T_STREQ(menu->OnClick, "menu_sound_device %u");
    }
    OptionsMenu_SoundDevice(2);
    T_STREQ(captured_cvar_name, "s_device");
    T_STREQ(captured_cvar_value, "Headset");
    OptionsMenu_SoundDevice(0);
    T_STREQ(captured_cvar_value, "");
    /* Audio Mode's three ranges set s_dynamics. */
    menu = UI_FindFrame("s_dynamicsPopupMenuMenu");
    if (require_not_null(menu)) {
        T_EQ(menu->Menu.ItemCount, 3);
        T_STREQ(menu->OnClick, "seta s_dynamics %u");
    }

    mi = saved;
}

/* True when a vertical anchor of `frame` is on `above`. */
static bool test_hangs_below(frameDef_t const *frame, frameDef_t const *above) {
    FOR_LOOP(i, FPP_COUNT) if (frame->Points.y[i].used && frame->Points.y[i].relativeTo == above) return true;
    return false;
}

/* Options, Video has the display settings below its Display row and the Image Quality page the ones that cost frames, two
 * states as a checkbox and more as a pop-up; retail's rows about 2002's detail levels are gone, and the gamma slider's
 * notch is r_gamma 1. */
TEST(menu_fdf, options_video_and_image_quality_pages_set_live_cvars) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\OptionsMenu.fdf",
    };
    static cstring_t const dead[] = {
        "ModelDetailLabel", "ModelDetailBackdrop", "AnimQualityLabel", "AnimQualityBackdrop", "TextureQualityLabel",
        "TextureQualityBackdrop", "ParticlesLabel", "ParticlesBackdrop", "LightsLabel", "LightsBackdrop", "ShadowsLabel",
        "ShadowsBackdrop", "OcclusionLabel", "OcclusionBackdrop",
    };
    static struct { cstring_t panel, frame, cvar; } const boxes[] = {
        { "VideoPanel", "r_vsyncCheckBox", "r_vsync" },
        { "VideoPanel", "r_hdrCheckBox", "r_hdr" },
        { "QualityPanel", "r_upscaleCheckBox", "r_upscale" },
        { "QualityPanel", "r_lightingCheckBox", "r_lighting" },
        { "QualityPanel", "r_waterCheckBox", "r_water" },
        { "QualityPanel", "r_fxaaCheckBox", "r_fxaa" },
    };
    menuImport_t saved = mi;
    frameDef_t *frame_menu, *particles, *panel, *gamma;

    load_ui_files(files, sizeof(files) / sizeof(files[0]));
    memset(&mi, 0, sizeof(mi));
    mi.Printf = test_ui_printf;
    test_command_imports();
    mi.GetRenderer = test_get_renderer;
    mi.Cmd_ExecuteText = test_cmd_execute_text;
    mi.Cvar_String = test_cvar_string;
    mi.Cvar_Set = test_cvar_set;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;

    T_ASSERT(optionsMenuScreen.load());
    optionsMenuScreen.init();
    frame_menu = UI_FindChildFrame(UI_FindFrame("VideoPanel"), "com_maxfpsPopupMenuMenu");
    particles = UI_FindChildFrame(UI_FindFrame("QualityPanel"), "r_particlesPopupMenuMenu");
    panel = UI_FindFrame("QualityPanel");
    gamma = UI_FindFrame("GammaSlider");
    if (!require_not_null(frame_menu) || !require_not_null(particles) || !require_not_null(panel) || !require_not_null(gamma)) {
        mi = saved;
        return;
    }
    FOR_LOOP(i, sizeof(dead) / sizeof(*dead)) {
        frameDef_t const *frame = UI_FindFrame(dead[i]);
        T_ASSERT(frame && frame->hidden);
    }
    T_ASSERT(!UI_FindFrame("ResolutionLabel")->hidden && !UI_FindFrame("ResolutionBackdrop")->hidden && !gamma->hidden);
    T_STREQ(UI_FindFrame("com_maxfpsLabel")->Text, "FPS Limit:");
    T_STREQ(frame_menu->OnClick, "seta com_maxfps %u");
    T_EQ(frame_menu->Menu.Items[frame_menu->Menu.ItemCount - 1].value, 0);
    T_STREQ(UI_FindFrame("scr_showfpsLabel")->Text, "FPS Display:");
    frameDef_t *fps = UI_FindFrame("scr_showfpsPopupMenuMenu");
    T_STREQ(fps->OnClick, "seta scr_showfps %u");
    T_EQ(fps->Menu.ItemCount, 4);
    FOR_LOOP(i, fps->Menu.ItemCount) T_EQ(fps->Menu.Items[i].value, i);
    T_STREQ(particles->OnClick, "seta r_particles %u");
    T_EQ(particles->Menu.ItemCount, 3);
    T_STREQ(UI_FindFrame("r_sharpenPopupMenuMenu")->OnClick, "seta r_sharpen %u");
    T_STREQ(UI_FindFrame("r_render_scalePopupMenuMenu")->OnClick, "seta r_render_scale %u");
    FOR_LOOP(i, sizeof(boxes) / sizeof(*boxes)) {
        frameDef_t *box = UI_FindChildFrame(UI_FindFrame(boxes[i].panel), boxes[i].frame);
        if (!require_not_null(box)) continue;
        T_ASSERT(!box->hidden && !(box->ui_flags & UIFLAG_CHECKED));
        captured_cvar_name[0] = captured_cvar_value[0] = '\0';
        box->ui_flags |= UIFLAG_CHECKED;
        optionsMenuScreen.refresh(0);
        T_STREQ(captured_cvar_name, boxes[i].cvar);
        T_STREQ(captured_cvar_value, "1");
    }
    T_STREQ(UI_FindFrame("QualityButton")->OnClick, "menu_options_quality");
    OptionsMenu_ShowPage(OPTP_QUALITY);
    T_ASSERT(!panel->hidden && UI_FindFrame("VideoPanel")->hidden);
    /* Gamma: r_gamma 1 puts the thumb on the notch, a fifth of the way; the Bright end is 2.2. */
    T_FEQ(gamma->Slider.InitialValue, 100.0f * 0.06f / 0.287f, 0.01f);
    captured_cvar_name[0] = captured_cvar_value[0] = '\0';
    gamma->Slider.InitialValue = gamma->Slider.MaxValue;
    optionsMenuScreen.refresh(0);
    T_STREQ(captured_cvar_name, "r_gamma");
    T_STREQ(captured_cvar_value, "2.20");

    mi = saved;
}

/* Options, Gameplay and Sound: each row left sets its cvar, the dead retail rows are hidden, and the rows below them
 * take their FDF slots (docs/gameplay-and-sound-options.md). */
TEST(menu_fdf, options_gameplay_and_sound_rows_set_cvars_and_close_gaps) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\OptionsMenu.fdf",
    };
    static cstring_t const dead[] = {
        "ChatSupportInfoText", "ChatSupportLabel", "ChatSupportBackdrop", "AmbientCheckBox", "MovementCheckBox",
        "ProviderLabel", "ProviderBackdrop", "SoundCheckBox", "SoundVolumeSlider", "MusicCheckBox", "MusicVolumeSlider",
        "SubtitlesCheckBox", "UnitCheckBox", "EnviroCheckBox", "PositionalCheckBox",
    };
    static struct { cstring_t frame, cvar, value; } const live[] = {
        { "MouseScrollSlider", "cl_camera_mouse_scroll_speed", "2600" },
        { "MouseScrollDisableCheckBox", "cl_camera_edge_scroll", "0" },
        { "KeyScrollSlider", "cl_camera_scroll_speed", "2600" },
        { "TooltipsCheckBox", "cl_enhanced_tooltips", "0" },
        { "SubgroupCheckBox", "cl_subgroup_order", "1" },
        { "FormationToggleCheckBox", "cl_formation_toggle", "0" },
        { "CustomKeysCheckBox", "cl_custom_keys", "1" },
        { "HealthBarsCheckBox", "cl_entity_overlay_default", "1" },
        { "AutosaveReplayCheckBox", "sv_replay_autosave", "1" },
        { "cl_subtitlesCheckBox", "cl_subtitles", "0" },
        { "s_responsesCheckBox", "s_responses", "0" },
        { "s_monoCheckBox", "s_mono", "1" },
        { "s_backgroundCheckBox", "s_background", "0" },
        { "ui_hud_modeCheckBox", "ui_hud_mode", "1" },
        { "r_player_colorsCheckBox", "r_player_colors", "1" },
    };
    menuImport_t saved = mi;
    frameDef_t *health, *subs;

    load_ui_files(files, sizeof(files) / sizeof(files[0]));
    memset(&mi, 0, sizeof(mi));
    mi.Printf = test_ui_printf;
    test_command_imports();
    mi.GetRenderer = test_get_renderer;
    mi.Cmd_ExecuteText = test_cmd_execute_text;
    mi.Cvar_String = test_cvar_string;
    mi.Cvar_Set = test_cvar_set;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;

    T_ASSERT(optionsMenuScreen.load());
    optionsMenuScreen.init();
    health = UI_FindFrame("HealthBarsCheckBox");
    subs = UI_FindFrame("cl_subtitlesCheckBox");
    if (!require_not_null(health) || !require_not_null(subs)) {
        mi = saved;
        return;
    }
    FOR_LOOP(i, sizeof(dead) / sizeof(*dead)) {
        frameDef_t const *frame = UI_FindFrame(dead[i]);
        T_ASSERT(frame && frame->hidden);
    }
    /* Every Gameplay row keeps its FDF slot: Enhanced Tooltips below Keyboard Scroll, then Subgroup order modifier key,
     * the Formation toggle, Custom Keyboard Shortcuts, Health Bars, Automatically Save Replays and Game Port. On the
     * Sound page Mono Audio follows Audio Mode and Subtitles follows it, each with a second checkbox beside it, as far
     * from it as retail had 3D Positional Audio from Environmental Effects. */
    T_ASSERT(test_hangs_below(UI_FindFrame("TooltipsCheckBox"), UI_FindFrame("KeyScrollLabel")));
    T_ASSERT(!UI_FindFrame("TooltipsCheckBox")->hidden && !UI_FindFrame("TooltipsLabel")->hidden);
    T_ASSERT(test_hangs_below(UI_FindFrame("SubgroupCheckBox"), UI_FindFrame("TooltipsCheckBox")));
    T_ASSERT(!UI_FindFrame("SubgroupCheckBox")->hidden && !UI_FindFrame("SubgroupLabel")->hidden);
    T_ASSERT(test_hangs_below(UI_FindFrame("FormationToggleCheckBox"), UI_FindFrame("SubgroupCheckBox")));
    T_ASSERT(!UI_FindFrame("FormationToggleCheckBox")->hidden && !UI_FindFrame("FormationToggleLabel")->hidden);
    T_ASSERT(UI_FindFrame("FormationToggleCheckBox")->ui_flags & UIFLAG_CHECKED); /* on unless the player turned it off */
    T_ASSERT(test_hangs_below(UI_FindFrame("CustomKeysCheckBox"), UI_FindFrame("FormationToggleCheckBox")));
    T_ASSERT(!UI_FindFrame("CustomKeysCheckBox")->hidden);
    T_ASSERT(test_hangs_below(health, UI_FindFrame("CustomKeysCheckBox")));
    T_ASSERT(test_hangs_below(UI_FindFrame("AutosaveReplayCheckBox"), health));
    T_ASSERT(test_hangs_below(UI_FindFrame("GamePortLabel"), UI_FindFrame("AutosaveReplayCheckBox")));
    T_ASSERT(test_hangs_below(UI_FindFrame("s_monoCheckBox"), UI_FindFrame("s_dynamicsLabel")));
    T_ASSERT(test_hangs_below(subs, UI_FindFrame("s_monoCheckBox")));
    T_ASSERT(test_hangs_below(UI_FindFrame("s_backgroundCheckBox"), UI_FindFrame("s_monoCheckBox")));
    T_ASSERT(test_hangs_below(UI_FindFrame("s_responsesCheckBox"), subs));
    T_FEQ(UI_FindFrame("s_responsesCheckBox")->Points.x[FPP_MIN].offset, 0.18f, 0.0001f);
    T_ASSERT(!health->hidden && !subs->hidden && !UI_FindFrame("HealthBarsLabel")->hidden);
    /* Unset cvars show their defaults: 1400 halfway along a scroll slider, edge scrolling on, responses on. */
    T_FEQ(UI_FindFrame("MouseScrollSlider")->Slider.InitialValue, 50.0f, 0.01f);
    T_ASSERT(!(UI_FindFrame("MouseScrollDisableCheckBox")->ui_flags & UIFLAG_CHECKED));
    T_ASSERT(UI_FindFrame("s_responsesCheckBox")->ui_flags & UIFLAG_CHECKED);
    FOR_LOOP(i, sizeof(live) / sizeof(*live)) {
        frameDef_t *frame = UI_FindFrame(live[i].frame);
        if (!require_not_null(frame)) continue;
        captured_cvar_name[0] = captured_cvar_value[0] = '\0';
        if (frame->Type == FT_SLIDER) frame->Slider.InitialValue = frame->Slider.MaxValue;
        else frame->ui_flags ^= UIFLAG_CHECKED;
        optionsMenuScreen.refresh(0);
        T_STREQ(captured_cvar_name, live[i].cvar);
        T_STREQ(captured_cvar_value, live[i].value);
    }
    captured_cvar_name[0] = '\0';
    optionsMenuScreen.refresh(0);
    T_STREQ(captured_cvar_name, "");

    mi = saved;
}

TEST(menu_fdf, options_game_port_enter_applies_and_blurs) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\OptionsMenu.fdf",
    };
    frameDef_t *root;
    frameDef_t *editbox;
    menuImport_t saved = mi;

    load_ui_files(files, sizeof(files) / sizeof(files[0]));

    memset(&mi, 0, sizeof(mi));
    mi.Printf = test_ui_printf;
    test_command_imports();
    mi.GetRenderer = test_get_renderer;
    mi.Cmd_ExecuteText = test_cmd_execute_text;
    mi.Cvar_String = test_cvar_string;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;

    captured_command[0] = '\0';

    T_ASSERT(optionsMenuScreen.load());
    optionsMenuScreen.init();

    root = UI_FindFrame("OptionsMenu");
    editbox = UI_FindFrame("GamePortEditBox");
    if (!require_not_null(root)) {
        mi = saved;
        return;
    }
    if (!require_not_null(editbox)) {
        mi = saved;
        return;
    }

    UI_SetEditValue(editbox, "27911");
    test_mouse_pos.x = 130;
    test_mouse_pos.y = 130;
    /* Event hit testing consumes the layout cache built by the preceding draw. */
    UI_DrawFrame(root);
    M_MouseEvent(MENU_MOUSE_DOWN, 130, 130, 1, 0);
    T_ASSERT(UI_EditHasFocus(editbox));

    optionsMenuScreen.key_event(13, true);

    T_STREQ(captured_command, "seta game_port 27911\n");
    T_ASSERT(!UI_EditHasFocus(editbox));

    OptionsMenu_Apply();
    T_STREQ(captured_command, "vid_apply\nwriteconfig\n");

    mi = saved;
}

TEST(menu_fdf, esc_menu_confirm_quit_panel_is_available) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\UI\\EscMenuMainPanel.fdf",
    };
    frameDef_t *panel;
    frameDef_t *quit_button;
    frameDef_t *cancel_button;
    frameDef_t *message;

    load_ui_files(files, sizeof(files) / sizeof(files[0]));

    panel = UI_FindFrame("ConfirmQuitPanel");
    quit_button = UI_FindFrame("ConfirmQuitQuitButton");
    cancel_button = UI_FindFrame("ConfirmQuitCancelButton");
    message = UI_FindFrame("ConfirmQuitMessageText");

    if (!require_not_null(panel)) return;
    if (!require_not_null(quit_button)) return;
    if (!require_not_null(cancel_button)) return;
    if (!require_not_null(message)) return;

    T_STREQ(quit_button->Text, "ConfirmQuitQuitButtonText");
    T_STREQ(cancel_button->Text, "ConfirmQuitCancelButtonText");
    T_STREQ(message->Text, "Are you sure you want to exit?");
}

TEST(menu_fdf, dialog_war3_supports_configurable_button_modes) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\DialogWar3.fdf",
    };
    frameDef_t *root;
    uiDialogWar3_t dialog;
    uiDialogWar3Init_t init = {
        .modal_name = "TestDialogModal",
        .template_name = "DialogWar3",
    };
    uiDialogWar3Config_t config = {
        .message = "CONFIRM_EXIT_MESSAGE",
        .icon = UI_DIALOG_WAR3_ICON_ERROR,
        .buttons = UI_DIALOG_WAR3_BUTTONS_OK,
        .ok_command = "menu_main",
    };

    load_ui_files(files, sizeof(files) / sizeof(files[0]));
    mi.GetRenderer = test_get_renderer;
    mi.Printf = test_ui_printf;
    test_command_imports();

    root = UI_Spawn(FT_FRAME, NULL);
    if (!require_not_null(root)) return;
    snprintf(root->Name, sizeof(root->Name), "%s", "TestDialogRoot");
    UI_SetSize(root, UI_BASE_WIDTH, UI_BASE_HEIGHT);

    T_ASSERT(UI_DialogWar3Init(&dialog, root, &init));
    T_ASSERT(!UI_DialogWar3Visible(&dialog));

    UI_DialogWar3Show(&dialog, &config);
    T_ASSERT(UI_DialogWar3Visible(&dialog));
    T_ASSERT(dialog.modal->Parent == NULL);
    T_STREQ(dialog.frames.DialogWar3->DialogBackdropName, "DialogBackdrop");
    T_NOT_NULL(UI_FindChildFrame(dialog.frames.DialogWar3, dialog.frames.DialogWar3->DialogBackdropName));
    T_STREQ(dialog.frames.DialogText->Text, "Are you sure you want to exit?");
    T_ASSERT(dialog.frames.DialogIcon->Backdrop.Background != 0);
    T_ASSERT(!dialog.frames.DialogButtonOKBackdrop->hidden);
    T_ASSERT(dialog.frames.DialogButtonNoBackdrop->hidden);
    T_ASSERT(dialog.frames.DialogButtonYesBackdrop->hidden);
    T_STREQ(dialog.frames.DialogButtonOK->OnClick, "menu_main");

    UI_DialogWar3Hide(&dialog);
    T_ASSERT(!UI_DialogWar3Visible(&dialog));
}

static cstring_t const authored_dialog_files[] = {
    "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
    /* DialogWar3.fdf must be pre-loaded: UI_DialogWar3EnsureTemplate("BattleNetDialogTemplate")
     * calls UI_EnsureFDF for it; without a prior load the deferred UI_EnsureFDF call hits a null
     * FS_ReadFile (load_ui_files restores mi before UI_DialogWar3Init runs). */
    "UI\\FrameDef\\Glue\\DialogWar3.fdf",
    "UI\\FrameDef\\Glue\\BattleNetTemplates.fdf",
    "UI\\FrameDef\\UI\\ScriptDialog.fdf",
};

TEST(menu_fdf, dialog_supports_battlenet_template) {
    frameDef_t *root;
    uiDialogWar3_t dialog;
    uiDialogWar3Init_t init = {
        .modal_name = "TestBattleNetDialogModal",
        .template_name = "BattleNetDialogTemplate",
    };
    uiDialogWar3Config_t config = {
        .message = "OpenWarcraft3\nA larger dialog template.",
        .buttons = UI_DIALOG_WAR3_BUTTONS_OK,
        .ok_command = "menu_main",
    };

    load_ui_files(authored_dialog_files, sizeof(authored_dialog_files) / sizeof(authored_dialog_files[0]));
    mi.GetRenderer = test_get_renderer;
    mi.Printf = test_ui_printf;
    test_command_imports();

    root = UI_Spawn(FT_FRAME, NULL);
    if (!require_not_null(root)) return;
    UI_SetSize(root, UI_BASE_WIDTH, UI_BASE_HEIGHT);

    T_ASSERT(UI_DialogWar3Init(&dialog, root, &init));
    T_ASSERT(dialog.frame->Width > 0.5f);
    T_ASSERT(dialog.frame->Height > 0.3f);
    T_ASSERT(dialog.icon == NULL);
    T_NOT_NULL(dialog.text);
    T_NOT_NULL(dialog.ok_button);
    T_NOT_NULL(dialog.frame->DialogBackdrop);
    T_ASSERT(dialog.ok_backdrop == dialog.ok_button);
    T_ASSERT(dialog.ok_button->Parent == dialog.frame);
    T_FEQ(dialog.text->Width, 0.48f, 0.001f);
    T_FEQ(dialog.text->Height, 0.25f, 0.001f);
    T_FEQ(dialog.ok_button->Width, 0.18f, 0.001f);
    T_FEQ(dialog.ok_button->Height, 0.031f, 0.001f);
    T_ASSERT(dialog.text->Points.x[FPP_MIN].relativeTo == dialog.frame);
    T_ASSERT(dialog.ok_button->Points.y[FPP_MAX].relativeTo == dialog.frame);

    UI_DialogWar3Show(&dialog, &config);
    T_ASSERT(UI_DialogWar3Visible(&dialog));
    T_STREQ(dialog.text->Text, "OpenWarcraft3\nA larger dialog template.");
    T_STREQ(dialog.ok_button->OnClick, "menu_main");
}

TEST(menu_fdf, dialog_supports_standard_authored_template) {
    frameDef_t *root;
    uiDialogWar3_t dialog;
    uiDialogWar3Init_t init = {
        .modal_name = "TestStandardDialogModal",
        .template_name = "StandardDialogTemplate",
    };

    load_ui_files(authored_dialog_files, sizeof(authored_dialog_files) / sizeof(authored_dialog_files[0]));
    mi.GetRenderer = test_get_renderer;
    mi.Printf = test_ui_printf;
    test_command_imports();
    root = UI_Spawn(FT_FRAME, NULL);
    if (!require_not_null(root)) return;
    UI_SetSize(root, UI_BASE_WIDTH, UI_BASE_HEIGHT);

    T_ASSERT(UI_DialogWar3Init(&dialog, root, &init));
    T_FEQ(dialog.frame->Width, 0.60f, 0.001f);
    T_FEQ(dialog.text->Width, 0.48f, 0.001f);
    T_FEQ(dialog.text->Height, 0.25f, 0.001f);
    T_FEQ(dialog.ok_button->Width, 0.159f, 0.001f);
    T_ASSERT(dialog.text->Points.x[FPP_MIN].relativeTo == dialog.frame);
    T_ASSERT(dialog.ok_button->Points.y[FPP_MAX].relativeTo == dialog.frame);
}

TEST(menu_fdf, dialog_preserves_script_text_and_authors_button) {
    frameDef_t *root;
    uiDialogWar3_t dialog;
    uiDialogWar3Init_t init = {
        .modal_name = "TestScriptDialogModal",
        .template_name = "ScriptDialog",
    };

    load_ui_files(authored_dialog_files, sizeof(authored_dialog_files) / sizeof(authored_dialog_files[0]));
    mi.GetRenderer = test_get_renderer;
    mi.Printf = test_ui_printf;
    test_command_imports();
    root = UI_Spawn(FT_FRAME, NULL);
    if (!require_not_null(root)) return;
    UI_SetSize(root, UI_BASE_WIDTH, UI_BASE_HEIGHT);

    T_ASSERT(UI_DialogWar3Init(&dialog, root, &init));
    T_FEQ(dialog.frame->Width, 0.288f, 0.001f);
    T_FEQ(dialog.frame->Height, 0.112f, 0.001f);
    T_STREQ(dialog.text->Name, "ScriptDialogText");
    T_FEQ(dialog.ok_button->Width, 0.159f, 0.001f);
    T_FEQ(dialog.ok_button->Height, 0.031f, 0.001f);
    T_ASSERT(dialog.ok_button->Points.y[FPP_MAX].relativeTo == dialog.frame);
}

TEST(menu_fdf, main_menu_quit_dialog_commands_quit) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\UI\\EscMenuTemplates.fdf",
        "UI\\FrameDef\\UI\\EscMenuMainPanel.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\MainMenu.fdf",
        "UI\\FrameDef\\Glue\\DialogWar3.fdf",
    };
    frameDef_t *global_exit_button;
    frameDef_t *exit_button;
    frameDef_t *logo;
    frameDef_t *modal;
    frameDef_t *dialog;
    frameDef_t *message;
    frameDef_t *icon;
    frameDef_t *ok_backdrop;
    frameDef_t *no_backdrop;
    frameDef_t *yes_backdrop;
    frameDef_t *no_button;
    frameDef_t *yes_button;
    menuImport_t saved = mi;

    load_ui_files(files, sizeof(files) / sizeof(files[0]));

    memset(&mi, 0, sizeof(mi));
    mi.Printf = test_ui_printf;
    test_command_imports();
    mi.GetRenderer = test_get_renderer;
    mi.Cmd_ExecuteText = test_cmd_execute_text;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;

    captured_command[0] = '\0';

    M_ShowMainMenu();

    global_exit_button = UI_FindFrame("ExitButton");
    exit_button = UI_FindChildFrame(UI_FindFrame("MainMenuFrame"), "ExitButton");
    if (!require_not_null(exit_button)) {
        mi = saved;
        return;
    }
    T_ASSERT(global_exit_button != exit_button);
    T_ASSERT(!exit_button->hidden);
    T_STREQ(exit_button->OnClick, "menu_quit");
    frameDef_t *internet = UI_FindChildFrame(UI_FindFrame("MainMenuFrame"), "BattleNetButton");
    frameDef_t *local = UI_FindChildFrame(UI_FindFrame("MainMenuFrame"), "LocalAreaNetworkButton");
    T_NOT_NULL(internet); T_NOT_NULL(local);
    if (internet && local) {
        T_STREQ(internet->OnClick, "menu_online");
        T_STREQ(local->OnClick, "menu_multiplayer");
    }
    logo = UI_FindChildFrame(UI_FindFrame("MainMenuFrame"), "WarCraftIIILogo");
    if (!require_not_null(logo)) { mi = saved; return; }
    T_FEQ(logo->Points.x[FPP_MIN].offset, 0.13f, 0.001f);
    T_FEQ(logo->Points.y[FPP_MIN].offset, -0.08f, 0.001f);

    modal = UI_FindFrame("MainMenuQuitModal");
    if (!require_not_null(modal)) {
        mi = saved;
        return;
    }
    T_EQ(modal->Type, FT_DIALOG);
    T_ASSERT(modal->Parent == NULL);
    T_ASSERT(modal->hidden);
    T_ASSERT(UI_FindChildFrame(modal, "MainMenuQuitModalCover") == NULL);

    dialog = UI_FindChildFrame(modal, "DialogWar3");
    if (!require_not_null(dialog)) {
        mi = saved;
        return;
    }
    T_EQ(dialog->Type, FT_DIALOG);
    T_ASSERT(dialog->hidden);

    MainMenu_ShowQuitConfirm();
    T_ASSERT(!modal->hidden);
    T_ASSERT(!dialog->hidden);

    message = UI_FindChildFrame(dialog, "DialogText");
    icon = UI_FindChildFrame(dialog, "DialogIcon");
    ok_backdrop = UI_FindChildFrame(dialog, "DialogButtonOKBackdrop");
    no_backdrop = UI_FindChildFrame(dialog, "DialogButtonNoBackdrop");
    yes_backdrop = UI_FindChildFrame(dialog, "DialogButtonYesBackdrop");
    no_button = UI_FindChildFrame(dialog, "DialogButtonNo");
    yes_button = UI_FindChildFrame(dialog, "DialogButtonYes");

    if (!require_not_null(message)) {
        mi = saved;
        return;
    }
    if (!require_not_null(icon)) {
        mi = saved;
        return;
    }
    if (!require_not_null(ok_backdrop)) {
        mi = saved;
        return;
    }
    if (!require_not_null(no_backdrop)) {
        mi = saved;
        return;
    }
    if (!require_not_null(yes_backdrop)) {
        mi = saved;
        return;
    }
    if (!require_not_null(no_button)) {
        mi = saved;
        return;
    }
    if (!require_not_null(yes_button)) {
        mi = saved;
        return;
    }

    T_STREQ(message->Text, "Do you want to Quit?");
    T_ASSERT(icon->Backdrop.Background != 0);
    T_ASSERT(ok_backdrop->hidden);
    T_ASSERT(!no_backdrop->hidden);
    T_ASSERT(!yes_backdrop->hidden);
    T_STREQ(no_button->OnClick, "menu_main");
    T_STREQ(yes_button->OnClick, "quit");

    Cmd_ExecuteString(no_button->OnClick);
    T_ASSERT(modal->hidden);
    T_ASSERT(dialog->hidden);

    Cmd_ExecuteString(yes_button->OnClick);
    T_STREQ(forwarded_command, "quit");

    mi = saved;
}

/* Retail prints its build in the menu's bottom-right corner from no FDF frame; ours prints the executable's version
 * there in StandardTitleTextTemplate's font (the fixture's is a non-stock 0.02, so a hardcoded size cannot pass). */
TEST(menu_fdf, main_menu_prints_version_in_bottom_right_corner) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\MainMenu.fdf",
        "UI\\FrameDef\\Glue\\DialogWar3.fdf",
    };
    frameDef_t *root, *version;
    menuImport_t saved = mi;

    load_ui_files(files, sizeof(files) / sizeof(files[0]));
    memset(&mi, 0, sizeof(mi));
    mi.Printf = test_ui_printf;
    test_command_imports();
    mi.GetRenderer = test_get_renderer;
    mi.Cmd_ExecuteText = test_cmd_execute_text;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;
    mi.FS_ReadFile = test_fs_read_file;
    mi.FS_FreeFile = test_fs_free_file;
    mi.Cvar_String = test_cvar_string;
    mi.version = "9.8.7-test";

    T_ASSERT(mainMenuScreen.load());
    mainMenuScreen.init();
    root = UI_FindFrame("MainMenuFrame");
    version = root ? UI_FindChildFrame(root, "OpenWorkWorkVersionText") : NULL;
    if (!require_not_null(version)) { mainMenuScreen.shutdown(); UI_ResetGlueSceneModels(); mi = saved; return; }
    T_EQ(version->Type, FT_TEXT);
    T_ASSERT(!version->hidden);
    T_STREQ(version->Text, "9.8.7-test");
    T_STREQ(version->Font.Name, "MasterFont");
    T_FEQ(version->Font.Size, 0.02f, 0.0001f);
    T_EQ(version->Font.Justification.Horizontal, FONT_JUSTIFYRIGHT);
    T_EQ(version->Font.Justification.Vertical, FONT_JUSTIFYBOTTOM);
    T_ASSERT(version->Points.x[FPP_MAX].relativeTo == root);
    T_ASSERT(version->Points.y[FPP_MAX].relativeTo == root);
    T_FEQ(version->Points.x[FPP_MAX].offset, -0.01f, 0.0001f);
    T_FEQ(version->Points.y[FPP_MAX].offset, -0.0007f, 0.0001f);
    mainMenuScreen.shutdown();
    T_ASSERT(UI_FindChildFrame(root, "OpenWorkWorkVersionText") == NULL);
    UI_ResetGlueSceneModels();
    mi = saved;
}

TEST(menu_fdf, main_menu_realm_select_uses_realm_panel_anim) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\UI\\EscMenuTemplates.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\DialogWar3.fdf",
        "UI\\FrameDef\\Glue\\MainMenu.fdf",
    };
    menuImport_t saved = mi;

    load_ui_files(files, sizeof(files) / sizeof(files[0]));
    memset(&mi, 0, sizeof(mi));
    mi.Printf = test_ui_printf;
    test_command_imports();
    mi.GetRenderer = test_get_renderer;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;
    UI_ResetGlueSceneModels();

    T_ASSERT(mainMenuScreen.load());
    mainMenuScreen.init();
    UI_GotoGluePanel(mainMenuScreen.glue, NULL, NULL);
    M_SetActive(true);
    M_Refresh(M_Time() + 1000);
    Cmd_ExecuteString("menu_realm_select");
    captured_stand_sprites = 0;
    captured_realm_panel_sprites = 0;
    captured_sprite_calls = 0;
    captured_death_sprites = 0;
    UI_DrawGlueScene();
    T_EQ(captured_death_sprites, 2);
    M_SetActive(true);
    M_Refresh(M_Time() + 667);
    M_Refresh(M_Time() + 1000);
    captured_stand_sprites = 0;
    captured_realm_panel_sprites = 0;
    UI_DrawGlueScene();
    T_EQ(captured_stand_sprites, 0);
    T_EQ(captured_realm_panel_sprites, 2);
    mi = saved;
}

TEST(menu_fdf, glue_fills_the_canvas_and_docks_each_panel_to_its_edge) {
    menuImport_t saved = mi;
    rect_t frame_rect;

    reset_ui_state();
    load_ui_files((cstring_t[]){
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\MainMenu.fdf",
    }, 3);
    memset(&mi, 0, sizeof(mi));
    mi.Printf = test_ui_printf;
    test_command_imports();
    mi.GetRenderer = test_get_renderer;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;
    test_window_size = MAKE(size2_t, 1280, 720);
    UI_ResetGlueSceneModels();
    captured_stand_sprites = 0;
    captured_realm_panel_sprites = 0;
    memset(captured_sprite_x, 0, sizeof(captured_sprite_x));

    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_MAIN_MENU }, NULL, NULL);
    /* A fixed canvas has no extra width for either sprite. */
    captured_fill_count = 0;
    test_glue_tick(1000);
    T_EQ(captured_sprite_calls, 2);
    T_FEQ(captured_sprite_x[0], 0.0f, 0.0001f);
    T_FEQ(captured_sprite_x[1], 0.0f, 0.0001f);
    T_FEQ(captured_glue_view.viewport.x, 0.0f, 0.0001f);
    T_FEQ(captured_glue_view.viewport.w, 1.0f, 0.0001f);
    UI_DrawFrames((frameDef_t const *[]){ UI_FindFrame("MainMenuFrame") }, 1);
    T_FEQ(UI_GetSceneRect().x, 0.0f, 0.0001f);
    T_FEQ(UI_GetSceneRect().w, 0.8f, 0.0001f);
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("MainMenuFrame"), &frame_rect));
    T_FEQ(frame_rect.x, 0.0f, 0.0001f);
    T_FEQ(frame_rect.w, 0.8f, 0.0001f);
    T_EQ(captured_fill_count, 0);
    /* On a wider canvas only the right sprite moves. No black bars after the screen draws. */
    test_canvas_policy = UI_CANVAS_EXPAND_CENTER;
    test_glue_tick(16);
    T_EQ(captured_sprite_calls, 2);
    T_FEQ(captured_sprite_x[0], 0.0f, 0.0001f);
    T_FEQ(captured_sprite_x[1], 0.266667f, 0.0001f);
    T_FEQ(captured_glue_view.viewport.x, 0.0f, 0.0001f);
    T_FEQ(captured_glue_view.viewport.w, 1.0f, 0.0001f);
    T_FEQ(captured_glue_view.scissor.x, 0.0f, 0.0001f);
    T_FEQ(captured_glue_view.scissor.w, 1.0f, 0.0001f);
    UI_DrawFrames((frameDef_t const *[]){ UI_FindFrame("MainMenuFrame") }, 1);
    T_FEQ(UI_GetSceneRect().x, 0.0f, 0.0001f);
    T_FEQ(UI_GetSceneRect().w, 1.066666f, 0.0001f);
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("MainMenuFrame"), &frame_rect));
    T_FEQ(frame_rect.x, 0.0f, 0.0001f);
    T_FEQ(frame_rect.w, 1.066666f, 0.0001f);
    T_EQ(captured_fill_count, 0);
    test_canvas_policy = UI_CANVAS_STRETCH;
    test_window_size = MAKE(size2_t, 1000, 750);

    mi = saved;
}

TEST(menu_fdf, initial_glue_panel_finishes_birth_before_opening_screen) {
    menuImport_t saved = mi;

    reset_ui_state();
    memset(&mi, 0, sizeof(mi));
    mi.GetRenderer = test_get_renderer;
    UI_ResetGlueSceneModels();

    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_MAIN_MENU }, NULL, test_glue_changed);
    UI_DrawGlueScene();
    T_EQ(captured_birth_sprites, 2);
    T_EQ(captured_death_sprites, 0);
    T_EQ(captured_glue_changes, 0);
    M_SetActive(true);
    M_Refresh(M_Time() + 1000);
    T_EQ(captured_glue_changes, 1);

    mi = saved;
}

TEST(menu_fdf, options_glue_panel_tab_state_during_birth_and_idle) {
    menuImport_t saved = mi;

    reset_ui_state();
    memset(&mi, 0, sizeof(mi));
    mi.GetRenderer = test_get_renderer;
    UI_ResetGlueSceneModels();

    /* Navigate to Options panel, activating tab 1 (the "alternate" state). */
    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_MAIN_MENU }, NULL, NULL);
    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_OPTIONS, .tab = 1 }, NULL, NULL);

    /* The left enters its alternate pose while the right enters the base panel. */
    UI_DrawGlueScene();
    T_STREQ(captured_sprite_anim[0], "Options Morph@0.0000");
    T_STREQ(captured_sprite_anim[1], "Options Birth@0.0000");
    T_ASSERT(!UI_GlueSideReady(UI_GLUE_LEFT));
    T_ASSERT(!UI_GlueSideReady(UI_GLUE_RIGHT));
    M_SetActive(true);
    M_Refresh(M_Time() + 500);
    T_ASSERT(UI_GlueIsTransitioning());
    M_Refresh(M_Time() + 500);

    /* Now IDLE with active_tab=1: left shows Stand Alternate, right shows Stand. */
    captured_sprite_calls = 0;
    UI_DrawGlueScene();
    T_STREQ(captured_sprite_anim[0], "Options Stand Alternate");
    T_STREQ(captured_sprite_anim[1], "Options Stand");
    T_ASSERT(!UI_GlueIsTransitioning());

    /* Leave the alternate left pose through its authored Morph Alternate. */
    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_MAIN_MENU }, NULL, NULL);
    captured_sprite_calls = 0;
    UI_DrawGlueScene();
    T_STREQ(captured_sprite_anim[0], "Options Morph Alternate@0.0000");
    T_STREQ(captured_sprite_anim[1], "Options Death@0.0000");

    UI_ResetGlueSceneModels();
    mi = saved;
}

TEST(menu_fdf, tab_morph_plays_when_switching_tabs_at_idle) {
    menuImport_t saved = mi;

    reset_ui_state();
    memset(&mi, 0, sizeof(mi));
    mi.GetRenderer = test_get_renderer;
    UI_ResetGlueSceneModels();

    /* Arrive at SinglePlayer panel with default tab, then wait for IDLE. */
    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_SINGLE_PLAYER }, NULL, NULL);
    M_SetActive(true);
    M_Refresh(M_Time() + 1000);  /* let Birth finish */

    /* Switch to tab 1 (SinglePlayerSkirmish) while IDLE. Retail 1.29.2 morphs both panels: the right one draws the
     * Custom Game map-info frame behind MapInfoPane (issue #42). */
    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_SINGLE_PLAYER, .tab = 1 }, NULL, NULL);
    captured_sprite_calls = 0;
    UI_DrawGlueScene();
    T_STREQ(captured_sprite_anim[0], "SinglePlayerSkirmish Morph@0.0000");
    T_STREQ(captured_sprite_anim[1], "SinglePlayerSkirmish Morph@0.0000");

    /* Advance past Morph duration (1000 ms). */
    M_Refresh(M_Time() + 1000);
    captured_sprite_calls = 0;
    UI_DrawGlueScene();
    T_STREQ(captured_sprite_anim[0], "SinglePlayerSkirmish Stand");
    T_STREQ(captured_sprite_anim[1], "SinglePlayerSkirmish Stand");

    /* Switch back to tab 0: both play SinglePlayerSkirmish Morph Alternate (667 ms), then the base Stand. */
    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_SINGLE_PLAYER }, NULL, NULL);
    captured_sprite_calls = 0;
    UI_DrawGlueScene();
    T_STREQ(captured_sprite_anim[0], "SinglePlayerSkirmish Morph Alternate@0.0000");
    T_STREQ(captured_sprite_anim[1], "SinglePlayerSkirmish Morph Alternate@0.0000");
    M_Refresh(M_Time() + 1000);
    captured_sprite_calls = 0;
    UI_DrawGlueScene();
    T_STREQ(captured_sprite_anim[0], "SinglePlayer Stand");
    T_STREQ(captured_sprite_anim[1], "SinglePlayer Stand");

    UI_ResetGlueSceneModels();
    mi = saved;
}

/* Screen commands and the scene share the production owner, but use fixture I/O. */
void test_glue_setup(void) {
    LAN_ResetMapMemory();
    test_connect_target[0] = '\0';
    test_online_mode = false;
    mi.Printf = test_ui_printf;
    test_command_imports();
    Cmd_ExecuteString("menu_ingame");
    reset_ui_state();
    mi.FS_ReadFile = test_fs_read_file;
    mi.FS_FreeFile = test_fs_free_file;
    mi.Cvar_String = test_cvar_string;
    mi.Cmd_ExecuteText = test_cmd_execute_text;
    mi.UserPath = test_user_path;
    mi.ListSaves = test_no_saved_games;
    snprintf(test_player_name, sizeof(test_player_name), "Player");
    test_write_profiles("Player\n");
    UI_ResetGlueSceneModels();
}

#if BZ_COMPAT_WORKAROUNDS
TEST(menu_fdf, classic_setup_map_sources_use_installer_build_folder) {
    menuImport_t saved = mi;
    test_glue_setup();
    memset(registered_map_sources, 0, sizeof(registered_map_sources));
    registered_map_source_count = 0;
    mi.FS_ReadFile = test_installer_fs_read;
    mi.FS_FreeFile = test_fs_free_file;
    mi.FS_RegisterArchiveMapSource = test_capture_map_archive_source;
    mi.Cvar_Register = test_cvar_register;

    M_Init();

    T_EQ(registered_map_source_count, 2);
    T_STREQ(registered_map_sources[0][0], "Setup.mpq");
    T_STREQ(registered_map_sources[0][1], "SetupDat\\maps.lst");
    T_STREQ(registered_map_sources[0][2], "Maps\\");
    T_STREQ(registered_map_sources[0][3], "Files201\\Maps\\");
    T_STREQ(registered_map_sources[1][1], "SetupDat\\Scenario.lst");
    T_STREQ(registered_map_sources[1][2], "Maps\\Scenario\\");
    T_STREQ(registered_map_sources[1][3], "Files201\\Maps\\Scenario\\");
    M_Shutdown();
    mi = saved;
}
#endif

void test_glue_tick(uint32_t msec) {
    captured_sprite_calls = 0;
    M_Refresh(M_Time() + msec);
}

TEST(menu_fdf, glue_background_uses_edition_menu_zfog) {
    menuImport_t saved = mi;
    bool saved_expansion = test_fs_expansion;

    FOR_LOOP(edition, 2) {
        test_glue_setup();
        test_fs_expansion = edition != 0;
        M_SetActive(true);
        UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_MAIN_MENU }, NULL, NULL);
        UI_DrawGlueScene();
        T_ASSERT(captured_glue_view.fogEnable);
        T_FEQ(captured_glue_view.fogStart, edition ? 201 : 101, 0.001f);
        T_FEQ(captured_glue_view.fogEnd, edition ? 7001 : 5501, 0.001f);
        T_FEQ(captured_glue_view.fogColor.x, (edition ? 179 : 12) / 255.0f, 0.001f);
        T_FEQ(captured_glue_view.fogColor.y, (edition ? 180 : 21) / 255.0f, 0.001f);
        T_FEQ(captured_glue_view.fogColor.z, (edition ? 205 : 13) / 255.0f, 0.001f);
        T_ASSERT(!(captured_glue_view.rdflags & RDF_NOFOG));
    }
    UI_ResetGlueSceneModels();
    test_fs_expansion = saved_expansion;
    mi = saved;
}

static cstring_t test_menu_fog_text;
static int test_menu_fog_read(cstring_t path, void **buffer) {
    if (strcmp(path, "UI\\MiscData.txt")) return test_fs_read_file(path, buffer);
    *buffer = strdup(test_menu_fog_text);
    return (int)strlen(test_menu_fog_text);
}

TEST(menu_fdf, expansion_menu_zfog_accepts_singleton_and_disabled_rows) {
    menuImport_t saved = mi;
    bool saved_expansion = test_fs_expansion;
    cstring_t rows[] = {
        "[MenuZFog]\nStyle=0\nStart=321\nEnd=6543\nColor=255,20,30,40\n",
        "[MenuZFog]\nStyle=-1\nStart=321\nEnd=6543\nColor=255,20,30,40\n",
    };
    FOR_LOOP(i, 2) {
        test_glue_setup();
        test_fs_expansion = true;
        test_menu_fog_text = rows[i];
        mi.FS_ReadFile = test_menu_fog_read;
        M_SetActive(true);
        UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_MAIN_MENU }, NULL, NULL);
        UI_DrawGlueScene();
        T_EQ(captured_glue_view.fogEnable, i == 0);
        if (!i) {
            T_FEQ(captured_glue_view.fogStart, 321, 0.001f);
            T_FEQ(captured_glue_view.fogEnd, 6543, 0.001f);
            T_FEQ(captured_glue_view.fogColor.z, 40 / 255.0f, 0.001f);
        }
    }
    UI_ResetGlueSceneModels();
    test_fs_expansion = saved_expansion;
    mi = saved;
}

TEST(menu_fdf, glue_background_birth_hands_off_to_stand_at_authored_duration) {
    menuImport_t saved = mi;
    uint32_t const start = M_Time();
    char expected_stand[32];

    test_glue_setup();
    M_SetActive(true);
    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_MAIN_MENU }, NULL, NULL);
    UI_DrawGlueScene();
    T_STREQ(captured_entity_anim, "Birth@0.0000");

    M_Refresh(start + 500);
    UI_DrawGlueScene();
    T_STREQ(captured_entity_anim, "Birth@0.5000");

    M_Refresh(start + 1000);
    UI_DrawGlueScene();
    snprintf(expected_stand, sizeof(expected_stand), "Stand@%.4f", (float)(M_Time() % 1000) / 1000.0f);
    T_STREQ(captured_entity_anim, expected_stand);

    UI_ResetGlueSceneModels();
    mi = saved;
}

TEST(menu_fdf, glue_background_without_birth_uses_menu_clock_for_stand) {
    menuImport_t saved = mi;
    char expected_stand[32];

    test_glue_setup();
    test_background_birth_available = false;
    M_SetActive(true);
    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_MAIN_MENU }, NULL, NULL);
    UI_DrawGlueScene();

    snprintf(expected_stand, sizeof(expected_stand), "Stand@%.4f", (float)(M_Time() % 1000) / 1000.0f);
    T_STREQ(captured_entity_anim, expected_stand);

    test_background_birth_available = true;
    UI_ResetGlueSceneModels();
    mi = saved;
}

TEST(menu_fdf, skip_glue_transitions_settles_scene_and_delivers_callbacks) {
    menuImport_t saved = mi;
    char expected_stand[32];
    test_glue_setup();
    test_skip_menu_transitions = true;

    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_MAIN_MENU }, NULL, test_glue_changed);
    T_EQ(captured_glue_changes, 1);
    T_ASSERT(!UI_GlueIsTransitioning());
    UI_DrawGlueScene();
    snprintf(expected_stand, sizeof(expected_stand), "Stand@%.4f", (float)(M_Time() % 1000) / 1000.0f);
    T_STREQ(captured_entity_anim, expected_stand);
    T_STREQ(captured_sprite_anim[0], "MainMenu Stand");

    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_OPTIONS }, test_glue_changed, test_glue_changed);
    T_EQ(captured_glue_changes, 3);
    T_ASSERT(!UI_GlueIsTransitioning());
    captured_sprite_calls = 0;
    UI_DrawGlueScene();
    T_STREQ(captured_sprite_anim[0], "Options Stand");

    UI_ResetGlueSceneModels();
    mi = saved;
}

TEST(menu_fdf, glue_background_advances_isolated_particle_view_time) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\UI\\EscMenuTemplates.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\DialogWar3.fdf",
        "UI\\FrameDef\\Glue\\MainMenu.fdf",
    };
    menuImport_t saved = mi;

    load_ui_files(files, sizeof(files) / sizeof(files[0]));
    memset(&mi, 0, sizeof(mi));
    mi.Printf = test_ui_printf;
    test_command_imports();
    mi.GetRenderer = test_get_renderer;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;
    UI_ResetGlueSceneModels();
    T_ASSERT(mainMenuScreen.load());
    mainMenuScreen.init();
    UI_GotoGluePanel(mainMenuScreen.glue, NULL, NULL);
    M_SetActive(true);
    M_Refresh(1000);
    captured_glue_views = 0;
    UI_DrawGlueScene();
    T_EQ(captured_glue_views, 1);
    T_EQ(captured_glue_view.time, 1000);
    T_ASSERT(captured_glue_view.rdflags & RDF_ISOLATED_PARTICLES);

    M_Refresh(1016);
    T_EQ(captured_glue_views, 2);
    T_EQ(captured_glue_view.time, 1016);
    T_EQ(captured_glue_view.deltaTime, 16);

    mainMenuScreen.shutdown();
    UI_ResetGlueSceneModels();
    mi = saved;
}

/* A click must finish its event stack before screen lifecycle callbacks run. */
TEST(menu_fdf, console_queue_defers_clicks_and_separates_commands) {
    menuImport_t saved = mi;
    test_glue_setup();
    Cmd_ExecuteString("menu_main");
    test_glue_tick(1000);
    frameDef_t *button = UI_FindFrame("OptionsButton");
    T_NOT_NULL(button);
    mi.Cmd_ExecuteText = Cbuf_AddText;
    mi.Cvar_Set = test_cvar_set;
    button->event_handler(button, MENU_MOUSE_DOWN, 0, 0, 1);
    button->event_handler(button, MENU_MOUSE_UP, 0, 0, 1);
    T_ASSERT(UI_GetCurrentScreen() == &mainMenuScreen);
    T_ASSERT(!M_IsTransitioning());
    Cbuf_Execute();
    T_ASSERT(M_IsTransitioning());
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &optionsMenuScreen);
    UI_QueueCommand("menu_video_mode 5");
    UI_QueueCommand("menu_single_player_difficulty 2");
    Cbuf_Execute();
    T_STREQ(Cvar_String("vid_mode", ""), "5");
    T_STREQ(captured_cvar_name, "wc3_campaign_difficulty");
    T_STREQ(captured_cvar_value, "2");
    Cmd_ExecuteString("menu_ingame");
    UI_ResetGlueSceneModels();
    mi = saved;
}

TEST(menu_fdf, text_input_respects_menu_activity_and_transition_lock) {
    menuImport_t saved = mi;
    test_glue_setup();
    Cmd_ExecuteString("menu_video");
    test_glue_tick(1000);
    frameDef_t *edit = UI_FindFrame("GamePortEditBox");
    T_NOT_NULL(edit);
    UI_SetEditValue(edit, "1234");
    UI_EditboxFocusOnHit(edit);
    M_SetActive(false);
    M_TextInput("5");
    T_STREQ(UI_EditValue(edit), "1234");
    M_SetActive(true);
    M_TextInput("5");
    T_STREQ(UI_EditValue(edit), "12345");
    Cmd_ExecuteString("menu_main");
    T_ASSERT(M_IsTransitioning());
    M_TextInput("6");
    menuExport_t api = M_GetAPI(mi);
    api.KeyEvent(8, 0, true, M_Time());
    T_STREQ(UI_EditValue(edit), "12345");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(!M_IsTransitioning());
    Cmd_ExecuteString("menu_ingame");
    UI_ResetGlueSceneModels();
    mi = saved;
}

TEST(menu_fdf, console_commands_reject_malformed_numeric_arguments) {
    menuImport_t saved = mi;
    test_glue_setup();
    mi.Cvar_Set = test_cvar_set;
    char const *bad[] = {
        "menu_video_mode", "menu_video_mode -1", "menu_video_mode 4294967296",
        "menu_video_mode 999999999999999999999999999999999", "menu_video_mode 1junk",
        "menu_video_mode 1 2", "menu_single_player_difficulty -1", "menu_single_player_difficulty 2junk",
        "menu_game_setup_slot_type 1", "menu_game_setup_slot_race 1 2 3",
    };
    FOR_LOOP(i, sizeof(bad) / sizeof(bad[0])) {
        captured_command[0] = captured_cvar_name[0] = forwarded_command[0] = 0;
        Cmd_ExecuteString(bad[i]);
        T_STREQ(captured_command, "");
        T_STREQ(captured_cvar_name, "");
        T_STREQ(forwarded_command, "");
    }
    Cmd_ExecuteString(" \tmenu_video_mode \"5\"  // console comment");
    T_STREQ(captured_command, "seta vid_native 0\nseta vid_fullscreen 0\nseta vid_mode 5\n");
    UI_ResetGlueSceneModels();
    mi = saved;
}

/* Selector rows are named <ListBox>Row<slot><Part>; a blank or unused slot hides the whole row. */
static frameDef_t *sp_row(cstring_t box, uint32_t row, cstring_t part) {
    char name[64];
    snprintf(name, sizeof(name), "%sRow%u%s", box, (unsigned)row, part);
    return UI_FindFrame(name);
}

static bool sp_row_shows(cstring_t box, uint32_t row, cstring_t header, cstring_t name, bool camera,
                         uint32_t item) {
    frameDef_t *slot = sp_row(box, row, "");
    frameDef_t *label = sp_row(box, row, "Label"), *desc = sp_row(box, row, "Desc");
    frameDef_t *arrow = sp_row(box, row, "Button"), *cam = sp_row(box, row, "CameraButton");
    frameDef_t *button = camera ? cam : arrow;
    char command[64];

    snprintf(command, sizeof(command), "%s %u",
             strcmp(box, "CampaignListBox") ? "menu_single_player_mission_select" : "menu_single_player_campaign_select",
             (unsigned)item);
    return slot && label && desc && arrow && cam && !slot->hidden && !strcmp(label->Text, header) &&
        !strcmp(desc->Text, name) && !button->hidden && (camera ? arrow : cam)->hidden &&
        !strcmp(button->OnClick, command);
}

static bool sp_row_blank(cstring_t box, uint32_t row) {
    frameDef_t *slot = sp_row(box, row, "");
    return slot && slot->hidden;
}

/* Draw each cloned retail button state through the real menu path so authored tile geometry reaches the renderer. */
static void sp_row_icon_geometry(cstring_t box) {
    cstring_t const parts[] = { "Button", "CameraButton" };
    uint32_t const states[] = { 0, UIFLAG_PRESSED, UIFLAG_DISABLED };
    FOR_LOOP(i, 2) {
        frameDef_t *button = sp_row(box, 0, parts[i]);
        if (!require_not_null(button)) return;
        bool hidden = button->hidden;
        uint32_t flags = button->ui_flags;
        button->hidden = false;
        FOR_LOOP(j, 3) {
            button->ui_flags = states[j];
            captured_backdrop = (drawBackdrop_t){0};
            UI_DrawFrame(button);
            T_NOT_NULL(captured_backdrop.bg.texture);
            T_NOT_NULL(captured_backdrop.edge.texture);
            T_FEQ(captured_backdrop.backgroundSize, .032f, .00001f);
            T_FEQ(captured_backdrop.screen.w, .032f, .00001f);
            T_FEQ(captured_backdrop.screen.h, .032f, .00001f);
            T_FEQ(captured_backdrop.insets.left, j == 2 ? .004f : .007f, .00001f);
            T_EQ(captured_backdrop.flags, DRAW_TILE);
        }
        button->hidden = hidden;
        button->ui_flags = flags;
    }
}

TEST(menu_fdf, console_screen_commands_and_campaign_shortcuts) {
    menuImport_t saved = mi;
    test_glue_setup();
    mi.Cvar_Set = test_cvar_set;
    const struct { cstring_t cmd; uiScreen_t *screen; } cases[] = {
        { "menu_main", &mainMenuScreen },
        { "menu_quit", &mainMenuScreen },
        { "menu_disconnected", &mainMenuScreen },
        { "menu_realm_select", &mainMenuScreen },
        { "menu_credits", &creditsMenuScreen },
        { "menu_game", &singlePlayerMenuScreen },
        { "menu_single_player_skirmish", &gameSetupScreen },
        { "menu_multiplayer", &lanJoinScreen },
        { "menu_startserver", &lanJoinScreen },
        { "menu_joinserver", &lanJoinScreen },
        { "menu_options", &optionsMenuScreen },
        { "menu_video", &optionsMenuScreen },
        { "menu_options_sound", &optionsMenuScreen },
        { "menu_options_gameplay", &optionsMenuScreen },
        { "menu_options_interface", &optionsMenuScreen },
        { "menu_options_multiplayer", &optionsMenuScreen },
        { "menu_options_video", &optionsMenuScreen },
        { "menu_options_quality", &optionsMenuScreen },
        { "menu_options_hotkeys", &optionsMenuScreen },
        { "menu_keys", &optionsMenuScreen },
        { "menu_options_apply", &mainMenuScreen },
        { "menu_options_cancel", &mainMenuScreen },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(cases[0])) {
        forwarded_command[0] = 0;
        Cmd_ExecuteString(cases[i].cmd);
        test_glue_tick(667);
        test_glue_tick(1000);
        T_ASSERT(UI_GetCurrentScreen() == cases[i].screen);
        T_ASSERT(!M_IsTransitioning());
        T_STREQ(forwarded_command, "");
    }
    Cmd_ExecuteString("menu_loadgame");
    T_STREQ(captured_command, "load quick\n");
    Cmd_ExecuteString("menu_savegame");
    T_STREQ(captured_command, "save quick\n");
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_campaign");
    test_glue_tick(667);
    const struct { cstring_t cmd, title; } races[] = {
        { "menu_single_player_campaign_human", "The Scourge of Lordaeron" },
        { "menu_single_player_campaign_undead", "Path of the Damned" },
        { "menu_single_player_campaign_orc", "The Invasion of Kalimdor" },
        { "menu_single_player_campaign_night_elf", "Eternity's End" },
        { "menu_single_player_campaign_tutorial", "Exodus of the Horde" },
    };
    FOR_LOOP(i, sizeof(races) / sizeof(races[0])) {
        captured_model_path = NULL;
        Cmd_ExecuteString(races[i].cmd);
        T_STREQ(UI_FindFrame("MissionName")->Text, races[i].title);
        /* The 1.00 War3.mpq Tutorial layout has no Background key; its skin-name fallback must still load. */
        if (strstr(races[i].cmd, "tutorial")) T_STREQ(captured_model_path, "TutorialBackdrop");
        T_ASSERT(!UI_FindFrame("MissionSelectFrame")->hidden);
        Cmd_ExecuteString("menu_single_player_campaign_back");
        T_ASSERT(!UI_FindFrame("CampaignSelectFrame")->hidden);
    }
    /* The 1.00 Tutorial layout splits mission headers into TitleN and names cinematics without files. */
    {
        Cmd_ExecuteString("menu_single_player_campaign_tutorial");
#ifdef BZ_FFMPEG
        /* Intro, blank, Opening, two chapters: five slots centred 2.5 down; the Intro header comes from [Label]. */
        T_ASSERT(sp_row_shows("MissionListBox", 0, "", "The Prophecy", true, 0));
        T_ASSERT(sp_row_blank("MissionListBox", 1));
        T_ASSERT(sp_row_shows("MissionListBox", 2, "", "Thrall's Vision", true, 1));
        T_ASSERT(sp_row_shows("MissionListBox", 3, "Chapter One", "Chasing Visions", false, 2));
        T_STREQ(sp_row("MissionListBox", 2, "CameraButton")->OnClick, "menu_single_player_mission_select 1");
#else
        T_ASSERT(sp_row_shows("MissionListBox", 0, "Chapter One", "Chasing Visions", false, 0));
        T_ASSERT(sp_row_shows("MissionListBox", 1, "Chapter Two", "Departures", false, 1));
#endif
        Cmd_ExecuteString("menu_single_player_campaign_back");
    }
    Cmd_ExecuteString("menu_ingame");
    UI_ResetGlueSceneModels();
    mi = saved;
}

/* Exercise real screen commands, moving contents and input locks at the handoff edges. */
TEST(menu_fdf, glue_options_tabs_keep_right_controls_and_defer_left_content) {
    menuImport_t saved = mi;
    test_glue_setup();
    Cmd_ExecuteString("menu_options");
    test_glue_tick(1000);
    frameDef_t *old = UI_FindFrame("GameplayPanel"), *next = UI_FindFrame("VideoPanel");
    frameDef_t *button = UI_FindFrame("VideoButton"), *edit = UI_FindFrame("GamePortEditBox");
    T_NOT_NULL(old); T_NOT_NULL(next); T_NOT_NULL(button); T_NOT_NULL(edit);
    T_ASSERT(!old->hidden && next->hidden);
    T_FEQ(UI_ScreenFrameOffset(old), 0, 0.00001f);
    T_FEQ(UI_ScreenFrameOffset(button), 0, 0.00001f);
    Cmd_ExecuteString("menu_video");
    test_glue_tick(0);
    T_STREQ(captured_sprite_anim[0], "Options Morph Alternate@0.0000");
    T_STREQ(captured_sprite_anim[1], "MultiplayerPreGameChat Stand"); /* the right box tall enough for six page buttons */
    T_ASSERT(!old->hidden && next->hidden); // Selection still belongs to the outgoing tab.
    T_FEQ(UI_ScreenFrameOffset(old), 0, 0.00001f);
    T_FEQ(UI_ScreenFrameOffset(edit), UI_ScreenFrameOffset(old), 0.00001f);
    T_FEQ(UI_ScreenFrameOffset(button), 0, 0.00001f);
    T_ASSERT(M_IsTransitioning());
    test_glue_tick(400);
    T_ASSERT(UI_ScreenFrameOffset(old) < -0.07f);
    T_FEQ(UI_ScreenFrameOffset(button), 0, 0.00001f);
    test_glue_tick(266);
    T_ASSERT(!old->hidden && next->hidden);
    test_glue_tick(1);
    T_ASSERT(old->hidden && !next->hidden);
    T_STREQ(captured_sprite_anim[0], "Options Morph@0.0000");
    T_ASSERT(UI_ScreenFrameOffset(next) < -0.59f);
    test_glue_tick(700);
    T_ASSERT(UI_ScreenFrameOffset(next) > 0.015f); // Native landing overshoot.
    T_FEQ(UI_ScreenFrameOffset(button), 0, 0.00001f);
    test_glue_tick(299);
    T_FEQ(UI_ScreenFrameOffset(next), 0, 0.001f);
    test_glue_tick(1);
    T_FEQ(UI_ScreenFrameOffset(next), 0, 0.00001f);
    T_ASSERT(!M_IsTransitioning());
    Cmd_ExecuteString("menu_video"); // Reselecting the same page must not animate.
    T_ASSERT(!M_IsTransitioning());
    Cmd_ExecuteString("menu_options_sound");
    test_glue_tick(300);
    Cmd_ExecuteString("menu_options_gameplay"); // Latest page wins without restarting the exit.
    test_glue_tick(367);
    T_ASSERT(!old->hidden && next->hidden);
    test_glue_tick(1000);
    T_ASSERT(!UI_FindFrame("GameplayPanel")->hidden);
    T_ASSERT(UI_FindFrame("SoundPanel")->hidden);
    T_ASSERT(!M_IsTransitioning());
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_fdf, glue_lan_content_never_draws_on_outgoing_main_panels) {
    menuImport_t saved = mi;
    test_glue_setup();
    Cmd_ExecuteString("menu_main");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_multiplayer");
    T_ASSERT(UI_GetCurrentScreen() == &mainMenuScreen);
    captured_text_draws = 0;
    test_glue_tick(0);
    T_FEQ(UI_ScreenFrameOffset(UI_FindFrame("OptionsButton")), 0, 0.00001f);
    T_STREQ(captured_sprite_anim[0], "MainMenu Death@0.0000");
    test_glue_tick(666);
    T_ASSERT(UI_GetCurrentScreen() == &mainMenuScreen);
    captured_text_draws = 0;
    test_glue_tick(1);
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    T_ASSERT(captured_text_draws > 0);
    T_ASSERT(UI_ScreenFrameOffset(UI_FindFrame("GameListPanel")) < -0.59f);
    T_ASSERT(UI_ScreenFrameOffset(UI_FindFrame("JoinButton")) < -0.59f);
    test_glue_tick(999);
    T_ASSERT(captured_text_draws > 0);
    test_glue_tick(1);
    T_ASSERT(captured_text_draws > 0);
    T_FEQ(UI_ScreenFrameOffset(UI_FindFrame("GameListPanel")), 0, 0.00001f);
    T_FEQ(UI_ScreenFrameOffset(UI_FindFrame("JoinButton")), 0, 0.00001f);
    Cmd_ExecuteString("menu_startserver");
    T_ASSERT(UI_ScreenFrameOffset(UI_FindFrame("GameListPanel")) < -0.59f);
    T_ASSERT(UI_GlueSideReady(UI_GLUE_RIGHT));
    T_ASSERT(UI_ScreenFrameOffset(UI_FindFrame("CreateButton")) < -0.59f);
    test_glue_tick(1000);
    T_STREQ(captured_sprite_anim[0], "BattlenetCustomCreate Stand");
    Cmd_ExecuteString("menu_ingame");
    T_ASSERT(!M_IsTransitioning());
    mi = saved;
}

/* Cross-side anchors remain in FDF space; nested content receives motion once. */
TEST(menu_fdf, glue_motion_translates_draw_rects_without_changing_anchors) {
    menuImport_t saved = mi;
    test_glue_setup();
    Cmd_ExecuteString("menu_options");
    test_glue_tick(1000);
    parse_fdf("motion.fdf",
        "Frame \"FRAME\" \"MotionRoot\" { Width 0.8, Height 0.6,"
        " Frame \"TEXT\" \"FixedLabel\" { Width 0.1, Height 0.02,"
        "  SetPoint TOPLEFT, \"MotionRoot\", TOPLEFT, 0.6, -0.4,"
        "  FrameFont \"MasterFont\", 0.013, \"\", Text \"Fixed\", }"
        " Frame \"FRAME\" \"GameplayPanel\" { Width 0.3, Height 0.4,"
        "  SetPoint TOPLEFT, \"FixedLabel\", TOPLEFT, -0.5, 0,"
        "  Frame \"TEXT\" \"MovingLabel\" { Width 0.1, Height 0.02,"
        "   SetPoint TOPLEFT, \"GameplayPanel\", TOPLEFT, 0, 0,"
        "   FrameFont \"MasterFont\", 0.013, \"\", Text \"Moving\", }"
        "  Frame \"TEXT\" \"SiblingLabel\" { Width 0.1, Height 0.02,"
        "   SetPoint TOPLEFT, \"MovingLabel\", BOTTOMLEFT, 0, -0.01,"
        "   FrameFont \"MasterFont\", 0.013, \"\", Text \"Sibling\", }"
        " } }");
    frameDef_t *root = UI_FindFrame("MotionRoot");
    T_NOT_NULL(root);
    Cmd_ExecuteString("menu_video");
    test_glue_tick(400);
    captured_text_draws = 0;
    UI_DrawFrame(root);
    T_EQ(captured_text_draws, 3);
    float offset = UI_GlueSideOffset(UI_GLUE_LEFT);
    T_ASSERT(offset < -0.07f);
    T_FEQ(captured_text_rects[0].y, 0.4f, 0.00001f);
    T_FEQ(captured_text_rects[1].y, 0.4f + offset, 0.00001f);
    T_FEQ(captured_text_rects[2].y, 0.43f + offset, 0.00001f);
    rect_t scene = {0, 0, .8f, .6f};
    captured_text_draws = 0;
    UI_DrawFrameInScene(root, &scene);
    T_FEQ(captured_text_rects[1].y, 0.4f, 0.00001f);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_fdf, glue_same_panel_screen_navigation_completes) {
    menuImport_t saved = mi;
    test_glue_setup();
    Cmd_ExecuteString("menu_main");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_credits");
    T_ASSERT(UI_GetCurrentScreen() == &creditsMenuScreen);
    Cmd_ExecuteString("menu_main");
    T_ASSERT(UI_GetCurrentScreen() == &mainMenuScreen);
    T_ASSERT(!M_IsTransitioning());

    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    Cmd_ExecuteString("menu_game");
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_ASSERT(M_IsTransitioning());
    test_glue_tick(667);
    T_ASSERT(UI_GetCurrentScreen() == &singlePlayerMenuScreen);
    T_ASSERT(!M_IsTransitioning());
    T_STREQ(captured_sprite_anim[0], "SinglePlayer Stand");
    Cmd_ExecuteString("menu_ingame");
    UI_ResetGlueSceneModels();
    mi = saved;
}

TEST(menu_fdf, glue_create_destination_and_live_lan_mode_changes) {
    menuImport_t saved = mi;
    test_glue_setup();
    Cmd_ExecuteString("menu_main");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_STREQ(captured_sprite_anim[0], "BattlenetCustomCreate Stand");
    T_STREQ(captured_sprite_anim[1], "BattlenetCustom Stand");
    Cmd_ExecuteString("menu_multiplayer");
    test_glue_tick(0);
    T_STREQ(captured_sprite_anim[0], "BattlenetCustomCreate Death@0.0000");
    test_glue_tick(667);
    T_STREQ(captured_sprite_anim[0], "BattlenetCustom Stand");
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(0);
    T_STREQ(captured_sprite_anim[0], "BattlenetCustomCreate Birth@0.0000");
    test_glue_tick(1000);
    T_STREQ(captured_sprite_anim[0], "BattlenetCustomCreate Stand");
    Cmd_ExecuteString("menu_ingame");
    UI_ResetGlueSceneModels();
    mi = saved;
}

TEST(menu_fdf, glue_morph_requests_queue_without_restarting) {
    menuImport_t saved = mi;
    glueDest_t base = { .panel = UI_GLUE_SINGLE_PLAYER }, tab = { .panel = UI_GLUE_SINGLE_PLAYER, .tab = 1 };
    test_glue_setup();
    UI_GotoGluePanel(base, NULL, NULL);
    test_glue_tick(1000);
    UI_GotoGluePanel(tab, NULL, NULL);
    test_glue_tick(500);
    UI_GotoGluePanel(tab, NULL, NULL);
    test_glue_tick(0);
    T_STREQ(captured_sprite_anim[0], "SinglePlayerSkirmish Morph@0.5000");
    UI_GotoGluePanel(base, NULL, NULL);
    test_glue_tick(0);
    T_STREQ(captured_sprite_anim[0], "SinglePlayerSkirmish Morph@0.5000");
    test_glue_tick(500);
    T_STREQ(captured_sprite_anim[0], "SinglePlayerSkirmish Morph Alternate@0.0000");
    test_glue_tick(667);
    T_STREQ(captured_sprite_anim[0], "SinglePlayer Stand");

    UI_GotoGluePanel(tab, NULL, NULL);
    test_glue_tick(500);
    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_OPTIONS, .tab = 1 }, NULL, NULL);
    test_glue_tick(500); // Finish the in-flight skirmish Morph before leaving.
    test_glue_tick(667);
    test_glue_tick(1000);
    T_STREQ(captured_sprite_anim[0], "Options Stand Alternate");
    UI_ResetGlueSceneModels();
    mi = saved;
}

TEST(menu_fdf, glue_startup_screen_override_completes_birth) {
    menuImport_t saved = mi;
    test_glue_setup();
    Cmd_ExecuteString("menu_main");
    test_glue_tick(250);
    Cmd_ExecuteString("menu_options");
    T_ASSERT(UI_GetCurrentScreen() == &optionsMenuScreen);
    T_ASSERT(M_IsTransitioning());
    test_glue_tick(999);
    T_ASSERT(M_IsTransitioning());
    test_glue_tick(1);
    T_ASSERT(!M_IsTransitioning());
    T_STREQ(captured_sprite_anim[0], "Options Stand Alternate");
    Cmd_ExecuteString("menu_ingame");
    UI_ResetGlueSceneModels();
    mi = saved;
}

TEST(menu_fdf, glue_nondefault_tabs_exit_before_entering_next) {
    menuImport_t saved = mi;
    test_glue_setup();
    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_BATTLENET_CUSTOM, .tab = 1 }, NULL, NULL);
    test_glue_tick(1000);
    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_BATTLENET_CUSTOM, .tab = 2 }, NULL, NULL);
    test_glue_tick(0);
    T_STREQ(captured_sprite_anim[0], "BattlenetCustomCreate Death@0.0000");
    test_glue_tick(667);
    T_STREQ(captured_sprite_anim[0], "BattlenetAdvancedOptions Morph@0.0000");
    test_glue_tick(1000);
    T_STREQ(captured_sprite_anim[0], "BattlenetAdvancedOptions Morph@1.0000");
    UI_ResetGlueSceneModels();
    mi = saved;
}

TEST(menu_fdf, glue_retarget_and_close_deliver_only_latest_completion) {
    menuImport_t saved = mi;
    test_glue_setup();
    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_MAIN_MENU }, NULL, test_glue_changed);
    test_glue_tick(500);
    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_OPTIONS, .tab = 1 }, NULL, test_glue_changed);
    test_glue_tick(1000);
    T_EQ(captured_glue_changes, 1);
    T_STREQ(captured_sprite_anim[0], "Options Stand Alternate");
    UI_GotoGluePanel((glueDest_t){ .panel = UI_GLUE_MAIN_MENU }, test_glue_changed, test_glue_changed);
    test_glue_tick(300);
    UI_CloseGluePanel(test_glue_changed);
    test_glue_tick(367);
    T_EQ(captured_glue_changes, 2);
    test_glue_tick(1000);
    T_EQ(captured_glue_changes, 2);
    UI_ResetGlueSceneModels();
    mi = saved;
}

/* The fixture contains only the original MDLX SEQS chunk, not rendering data. */
static void test_glue_sequence_exists(cstring_t anim) {
    void *data = NULL;
    int size = test_fs_read_file("UI\\Glues\\SpriteLayers\\TopLeftPanel.mdx", &data);
    char name[80];
    bool found = false;
    snprintf(name, sizeof(name), "%.79s", anim); /* name[80]: SEQS names are 80 bytes */
    char *ratio = strchr(name, '@');
    if (ratio) *ratio = 0;
    T_ASSERT(size >= 12);
    if (size >= 12) {
        uint32_t const *head = data;
        T_EQ(head[0], MAKEFOURCC('M', 'D', 'L', 'X'));
        T_EQ(head[1], MAKEFOURCC('S', 'E', 'Q', 'S'));
        T_EQ(head[2], size - 12);
        mdxSequence_t const *seqs = (mdxSequence_t const *)((uint8_t const *)data + 12);
        FOR_LOOP(i, head[2] / sizeof(*seqs))
            if (!strcmp(name, seqs[i].name)) found = true;
    }
    if (!found) fprintf(stderr, "Test: unauthored glue sequence '%s'\n", name);
    T_ASSERT(found);
    free(data);
}

TEST(menu_fdf, glue_all_tab_sequences_exist_in_authored_model) {
    menuImport_t saved = mi;
    const glueDest_t tabs[] = {
        { .panel = UI_GLUE_SINGLE_PLAYER, .tab = 1 },
        { .panel = UI_GLUE_OPTIONS, .tab = 1 },
        { .panel = UI_GLUE_MULTIPLAYER_PRE_GAME_CHAT, .tab = 1 },
        { .panel = UI_GLUE_BATTLENET_CUSTOM, .tab = 1 },
        { .panel = UI_GLUE_BATTLENET_CUSTOM, .tab = 2 },
    };
    test_glue_setup();
    FOR_LOOP(i, sizeof(tabs) / sizeof(tabs[0])) {
        glueDest_t base = { .panel = tabs[i].panel };
        UI_ResetGlueSceneModels();
        UI_GotoGluePanel(base, NULL, NULL);
        test_glue_tick(1000);
        UI_GotoGluePanel(tabs[i], NULL, NULL);
        test_glue_tick(500);
        test_glue_sequence_exists(captured_sprite_anim[0]);
        test_glue_tick(500);
        test_glue_sequence_exists(captured_sprite_anim[0]);
        UI_GotoGluePanel(base, NULL, NULL);
        test_glue_tick(300);
        test_glue_sequence_exists(captured_sprite_anim[0]);
    }
    UI_ResetGlueSceneModels();
    mi = saved;
}

TEST(menu_fdf, main_menu_edition_button_defers_restart_after_death_frame) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\UI\\EscMenuTemplates.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\DialogWar3.fdf",
        "UI\\FrameDef\\Glue\\MainMenu.fdf",
    };
    menuImport_t saved = mi;
    frameDef_t *root;
    frameDef_t *edition;

    load_ui_files(files, sizeof(files) / sizeof(files[0]));
    memset(&mi, 0, sizeof(mi));
    mi.Printf = test_ui_printf;
    test_command_imports();
    mi.GetRenderer = test_get_renderer;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;
    mi.FS_ReadFile = test_fs_read_file;
    mi.FS_FreeFile = test_fs_free_file;
    mi.Cmd_ExecuteText = test_cmd_execute_text;
    mi.Cvar_String = test_cvar_string;
    mi.Cvar_Set = test_cvar_set;
    test_fs_expansion = false;
    hide_expansion_campaign_file = false;
    captured_command[0] = '\0';
    captured_cvar_name[0] = '\0';
    captured_cvar_value[0] = '\0';
    captured_death_sprites = 0;

    T_ASSERT(mainMenuScreen.load());
    mainMenuScreen.init();
    UI_ResetGlueSceneModels();
    UI_GotoGluePanel(mainMenuScreen.glue, NULL, NULL);
    test_glue_tick(1000);
    root = UI_FindFrame("MainMenuFrame");
    edition = root ? UI_FindChildFrame(root, "EditionButton") : NULL;
    if (!require_not_null(root) || !require_not_null(edition)) {
        mi = saved;
        return;
    }
    T_STREQ(edition->OnClick, "menu_edition");

    Cmd_ExecuteString(edition->OnClick);
    T_STREQ(captured_command, "");
    UI_DrawGlueScene();
    T_EQ(captured_death_sprites, 2);
    T_ASSERT(!test_fs_expansion);
    T_STREQ(captured_command, "");
    Cmd_ExecuteString("menu_edition");
    T_STREQ(captured_command, "");
    M_SetActive(true);
    M_Refresh(M_Time() + 667);
    T_ASSERT(test_fs_expansion);
    T_STREQ(captured_cvar_name, "fs_expansion");
    T_STREQ(captured_cvar_value, "1");
    T_STREQ(captured_command, "menu_restart\n");
    mainMenuScreen.shutdown();
    mi = saved;
}

TEST(menu_fdf, main_menu_clones_expansion_switch_when_retail_button_is_absent) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\UI\\EscMenuTemplates.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\DialogWar3.fdf",
        "UI\\FrameDef\\Glue\\MainMenu.fdf",
    };
    menuImport_t saved = mi;
    frameDef_t *root, *edition, *expansion, *single_player;

    load_ui_files(files, sizeof(files) / sizeof(files[0]));
    memset(&mi, 0, sizeof(mi));
    mi.Printf = test_ui_printf;
    test_command_imports();
    mi.GetRenderer = test_get_renderer;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;
    mi.FS_ReadFile = test_fs_read_file;
    mi.FS_FreeFile = test_fs_free_file;
    mi.FS_IsArchiveMounted = test_fs_is_archive_mounted;
    mi.Cmd_ExecuteText = test_cmd_execute_text;
    mi.Cvar_String = test_cvar_string;
    mi.Cvar_Set = test_cvar_set;
    test_war3x_archive_mounted = true;

    T_ASSERT(mainMenuScreen.load());
    root = UI_FindFrame("MainMenuFrame");
    edition = root ? UI_FindChildFrame(root, "EditionButton") : NULL;
    if (!require_not_null(root) || !require_not_null(edition)) {
        mainMenuScreen.shutdown();
        UI_ResetGlueSceneModels();
        mi = saved;
        test_war3x_archive_mounted = false;
        return;
    }
    UI_FreeFrameTree(edition);
    mainMenuScreen.init();
    expansion = UI_FindChildFrame(root, "OpenWorkWorkExpansionButton");
    single_player = UI_FindChildFrame(root, "SinglePlayerButton");
    if (!require_not_null(expansion) || !require_not_null(single_player)) {
        mainMenuScreen.shutdown();
        UI_ResetGlueSceneModels();
        mi = saved;
        test_war3x_archive_mounted = false;
        return;
    }
    T_STREQ(expansion->OnClick, "menu_edition");
    T_FEQ(single_player->Width, 0.149f, 0.0001f);

    mainMenuScreen.shutdown();
    T_NULL(UI_FindChildFrame(root, "OpenWorkWorkExpansionButton"));
    test_war3x_archive_mounted = false;
    mi = saved;
}

TEST(menu_fdf, main_menu_edition_button_rolls_back_when_tft_data_is_missing) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\UI\\EscMenuTemplates.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\DialogWar3.fdf",
        "UI\\FrameDef\\Glue\\MainMenu.fdf",
    };
    menuImport_t saved = mi;
    frameDef_t *root;

    load_ui_files(files, sizeof(files) / sizeof(files[0]));
    memset(&mi, 0, sizeof(mi));
    mi.Printf = test_ui_printf;
    test_command_imports();
    mi.GetRenderer = test_get_renderer;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;
    mi.FS_ReadFile = test_fs_read_file;
    mi.FS_FreeFile = test_fs_free_file;
    mi.Cmd_ExecuteText = test_cmd_execute_text;
    mi.Cvar_String = test_cvar_string;
    mi.Cvar_Set = test_cvar_set;
    test_fs_expansion = false;
    hide_expansion_campaign_file = true;
    captured_command[0] = '\0';
    captured_printf[0] = '\0';

    T_ASSERT(mainMenuScreen.load());
    mainMenuScreen.init();
    UI_ResetGlueSceneModels();
    UI_GotoGluePanel(mainMenuScreen.glue, NULL, NULL);
    test_glue_tick(1000);
    root = UI_FindFrame("MainMenuFrame");
    if (!require_not_null(root)) {
        hide_expansion_campaign_file = false;
        mi = saved;
        return;
    }

    Cmd_ExecuteString("menu_edition");
    M_SetActive(true);
    M_Refresh(M_Time() + 667);
    T_ASSERT(!test_fs_expansion);
    T_STREQ(captured_command, "menu_restart\n");
    T_ASSERT(strstr(captured_printf, "The Frozen Throne data is unavailable.") != NULL);

    hide_expansion_campaign_file = false;
    mainMenuScreen.shutdown();
    mi = saved;
}

static void test_single_player_campaign_profile(bool tft) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\SinglePlayerMenu.fdf",
        "UI\\FrameDef\\Glue\\CampaignMenu.fdf",
        "UI\\FrameDef\\Glue\\MapListBox.fdf",
    };
    menuImport_t saved = mi;
    frameDef_t *root;
    frameDef_t *campaign_button;
    frameDef_t *skirmish_button;
    frameDef_t *cancel_button;
    frameDef_t *back_button;
    frameDef_t *campaign_select_frame;
    frameDef_t *mission_select_frame;
    frameDef_t *mission_name;
    frameDef_t *mission_name_header;
    frameDef_t *mission_list_box;
    frameDef_t *difficulty_title;
    frameDef_t *campaign_list_box;
    frameDef_t *human_button;

    hide_expansion_campaign_file = false;
    test_fs_expansion = tft;
    test_campaign_visibility = NULL;
    remove(test_campaign_progress_path);
    load_ui_files(files, sizeof(files) / sizeof(files[0]));

    memset(&mi, 0, sizeof(mi));
    mi.Printf = test_ui_printf;
    test_command_imports();
    mi.GetRenderer = test_get_renderer;
    mi.Cmd_ExecuteText = test_cmd_execute_text;
    mi.Cvar_String = test_cvar_string;
    mi.Cvar_Set = test_cvar_set;
    mi.FS_ReadFile = test_fs_read_file;
    mi.FS_FreeFile = test_fs_free_file;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;
    mi.PlayMovie = test_play_movie;
    mi.UserPath = test_user_path;

    if (!singlePlayerMenuScreen.load()) {
        T_ASSERT(false);
        mi = saved;
        return;
    }
    captured_printf[0] = '\0';
    singlePlayerMenuScreen.init();
    if (!tft) T_ASSERT(strstr(captured_printf, "campaign 'Tutorial' has no Background key") != NULL);

    root = UI_FindFrame("SinglePlayerMenu");
    campaign_button = UI_FindFrame("CampaignButton");
    skirmish_button = UI_FindFrame("SkirmishButton");
    cancel_button = UI_FindFrame("CancelButton");
    back_button = UI_FindFrame("BackButton");

    if (!require_not_null(root)) {
        mi = saved;
        return;
    }
    if (!require_not_null(campaign_button)) {
        mi = saved;
        return;
    }
    if (!require_not_null(skirmish_button)) {
        mi = saved;
        return;
    }
    if (!require_not_null(cancel_button)) {
        mi = saved;
        return;
    }
    if (!require_not_null(back_button)) { mi = saved; return; }
    T_ASSERT(!root->hidden);
    T_STREQ(campaign_button->OnClick, "menu_single_player_campaign");
    T_STREQ(skirmish_button->OnClick, "menu_single_player_skirmish");
    T_STREQ(cancel_button->OnClick, "menu_main");
    T_STREQ(back_button->OnClick, "menu_single_player_campaign_back");

    SinglePlayerMenu_ShowCampaign();
    campaign_select_frame = UI_FindFrame("CampaignSelectFrame");
    human_button = UI_FindFrame("HumanButton");
    campaign_list_box = UI_FindFrame("CampaignListBox");

    if (!require_not_null(human_button) || !require_not_null(campaign_list_box)) {
        mi = saved;
        return;
    }
    /* Retail-patched clients build the selector at runtime; the static 1.00 rows stay hidden. */
    T_ASSERT(human_button->Parent && human_button->Parent->hidden);
    T_ASSERT(UI_FindFrame("TutorialFrame") && UI_FindFrame("TutorialFrame")->hidden);
    T_ASSERT(!campaign_list_box->hidden);
    T_ASSERT(campaign_list_box->Parent == campaign_select_frame);
    T_FEQ(campaign_list_box->Width, 0.27f, 0.001f);
    T_FEQ(campaign_list_box->Height, 0.315625f, 0.0001f);
    T_FEQ(campaign_list_box->Points.x[FPP_MIN].offset, -0.287f, 0.001f);
    T_FEQ(campaign_list_box->Points.y[FPP_MIN].offset, -0.1274f, 0.0001f);
    /* Four campaigns, each followed by a blank slot: eight of ten slots, centred one slot down. */
    T_FEQ(sp_row("CampaignListBox", 0, "")->Points.y[FPP_MIN].offset, -0.0315625f, 0.0001f);
    T_ASSERT(tft ? sp_row_shows("CampaignListBox", 0, "Sentinels Campaign", "Terror of the Tides", false, 0)
                 : sp_row_shows("CampaignListBox", 0, "Human Campaign", "The Scourge of Lordaeron", false, 0));
    T_ASSERT(sp_row_blank("CampaignListBox", 1));
    T_ASSERT(tft ? sp_row_shows("CampaignListBox", 2, "Alliance Campaign", "Curse of the Blood Elves", false, 1)
                 : sp_row_shows("CampaignListBox", 2, "Undead Campaign", "Path of the Damned", false, 1));
    T_ASSERT(sp_row_blank("CampaignListBox", 7));
    T_ASSERT(sp_row_blank("CampaignListBox", 8));
    sp_row_icon_geometry("CampaignListBox");

    captured_command[0] = '\0';
    Cmd_ExecuteString(tft ? "menu_single_player_campaign_select 1" : "menu_single_player_campaign_select 0");
    T_STREQ(captured_command, "");

    mission_select_frame = UI_FindFrame("MissionSelectFrame");
    mission_name = UI_FindFrame("MissionName");
    mission_name_header = UI_FindFrame("MissionNameHeader");
    mission_list_box = UI_FindFrame("MissionListBox");
    if (!require_not_null(mission_select_frame) ||
        !require_not_null(mission_name) ||
        !require_not_null(mission_name_header) ||
        !require_not_null(mission_list_box)) {
        mi = saved;
        return;
    }
    T_ASSERT(campaign_select_frame->hidden);
    T_ASSERT(!mission_select_frame->hidden);
    T_ASSERT(!mission_list_box->hidden);
    sp_row_icon_geometry("MissionListBox");
    /* Retail shows Human's fourteen rows unscrolled: the mission box has sixteen slots on the same 0.285 centre. */
    T_FEQ(mission_list_box->Height, 16 * 0.0315625f, 0.0001f);
    T_FEQ(mission_list_box->Points.y[FPP_MIN].offset, -0.2852f + 8 * 0.0315625f, 0.0001f);
    T_STREQ(mission_name->Text,
            tft ? "Curse of the Blood Elves" : "The Scourge of Lordaeron");
    T_STREQ(mission_name_header->Text,
            tft ? "Alliance Campaign" : "Human Campaign");
#ifdef BZ_FFMPEG
    /* Intro, blank, Opening, three missions, Ending: seven of sixteen slots, centred 4.5 down. */
    T_FEQ(sp_row("MissionListBox", 0, "")->Points.y[FPP_MIN].offset, -4.5f * 0.0315625f, 0.0001f);
    T_ASSERT(sp_row_shows("MissionListBox", 0, "Introduction",
                          tft ? "Alliance Introduction" : "Human Introduction", true, 0));
    T_ASSERT(sp_row_blank("MissionListBox", 1));
    T_ASSERT(sp_row_shows("MissionListBox", 2, "Cinematic", tft ? "Alliance Opening" : "Human Opening", true, 1));
    T_ASSERT(tft ? sp_row_shows("MissionListBox", 3, "Chapter One", "Misconceptions", false, 2)
                 : sp_row_shows("MissionListBox", 3, "", "The Defense of Strahnbrad", false, 2));
    T_ASSERT(sp_row_shows("MissionListBox", 6, "Cinematic", tft ? "Alliance Ending" : "Human Ending", true, 5));
    captured_movie_path[0] = '\0';
    captured_command[0] = '\0';
    Cmd_ExecuteString(sp_row("MissionListBox", 0, "CameraButton")->OnClick);
    T_STREQ(captured_movie_path,
            tft ? "Movies\\HumanXIntro.mpq" : "Movies\\HumanIntro.mpq");
    T_STREQ(captured_command, "");
#else
    /* Three missions centred in sixteen slots: the column starts 6.5 slots down. */
    T_FEQ(sp_row("MissionListBox", 0, "")->Points.y[FPP_MIN].offset, -6.5f * 0.0315625f, 0.0001f);
    T_ASSERT(tft ? sp_row_shows("MissionListBox", 0, "Chapter One", "Misconceptions", false, 0)
                 : sp_row_shows("MissionListBox", 0, "", "The Defense of Strahnbrad", false, 0));
    T_ASSERT(tft ? sp_row_shows("MissionListBox", 1, "Chapter Two", "A Dark Covenant", false, 1)
                 : sp_row_shows("MissionListBox", 1, "", "Blackrock & Roll", false, 1));
    T_ASSERT(sp_row_blank("MissionListBox", 3));
#endif

    Cmd_ExecuteString(back_button->OnClick);
    T_ASSERT(!campaign_select_frame->hidden);
    T_ASSERT(mission_select_frame->hidden);

    if (!tft) {
        /* Eighteen missions overflow the sixteen slots: the column starts at the top and the wheel scrolls it. */
        float x = 0, y = 0;
        bool found = false;

        SinglePlayerMenu_LaunchCampaign("Scroll");
        singlePlayerMenuScreen.draw();
        T_FEQ(sp_row("MissionListBox", 0, "")->Points.y[FPP_MIN].offset, 0.0f, 0.0001f);
        T_ASSERT(sp_row_shows("MissionListBox", 0, "", "Scroll 0", false, 0));
        T_ASSERT(sp_row_shows("MissionListBox", 15, "", "Scroll 15", false, 15));
        /* The fixture CampaignMenu has no size, so the box may hang off its corner at negative coordinates. */
        for (float fy = -1.0f; fy < 1.0f && !found; fy += 0.005f)
            for (float fx = -1.0f; fx < 1.0f && !found; fx += 0.005f)
                if (UI_FrameContainsPoint(mission_list_box, fx, fy)) { x = fx; y = fy; found = true; }
        T_ASSERT(found);
        T_ASSERT(!singlePlayerMenuScreen.scroll(x, y, 0));
        T_ASSERT(singlePlayerMenuScreen.scroll(x, y, -1));
        T_ASSERT(sp_row_shows("MissionListBox", 0, "", "Scroll 1", false, 1));
        FOR_LOOP(i, 5) singlePlayerMenuScreen.scroll(x, y, -1);
        T_ASSERT(sp_row_shows("MissionListBox", 0, "", "Scroll 2", false, 2));
        T_ASSERT(sp_row_shows("MissionListBox", 15, "", "Scroll 17", false, 17));
        FOR_LOOP(i, 5) singlePlayerMenuScreen.scroll(x, y, 1);
        T_ASSERT(sp_row_shows("MissionListBox", 0, "", "Scroll 0", false, 0));
        Cmd_ExecuteString(back_button->OnClick);
        T_ASSERT(!campaign_select_frame->hidden);
    }

    captured_cvar_name[0] = '\0';
    captured_cvar_value[0] = '\0';
    Cmd_ExecuteString("menu_single_player_difficulty 2");
    T_STREQ(captured_cvar_name, "wc3_campaign_difficulty");
    T_STREQ(captured_cvar_value, "2");
    /* The Difficulty pop-up's own title: the mission screen's play pop-up is a clone with a title of the same name. */
    difficulty_title = UI_FindChildFrame(UI_FindChildFrame(UI_FindFrame("CampaignDifficultyBackdrop"), "DifficultySelect"),
                                         "CampaignPopupMenuTitleTextTemplate");
    if (difficulty_title) {
        T_STREQ(difficulty_title->Text, UI_GetString("HARD"));
    }

    {
        wc3CampaignProgress_t progress;
        uint32_t const edition = tft ? WC3_CAMPAIGN_EDITION_TFT : WC3_CAMPAIGN_EDITION_ROC;
        wc3CampaignProgressKey_t const undead = MAKE(wc3CampaignProgressKey_t,
                                                      .edition = edition,
                                                      .campaign = 2);
        wc3CampaignProgressKey_t const human02 = MAKE(wc3CampaignProgressKey_t,
                                                       .edition = edition,
                                                       .campaign = 1,
                                                       .mission = 1);

        wc3_campaign_progress_init(&progress);
        T_ASSERT(wc3_campaign_progress_set_campaign(&progress, undead, true));
        T_ASSERT(wc3_campaign_progress_set_mission(&progress, human02, true));
        T_ASSERT(wc3_campaign_progress_complete_mission(&progress, human02, 2));
        T_ASSERT(wc3_campaign_progress_save(test_campaign_progress_path, &progress));
    }
    test_campaign_visibility = "unlocked";
    SinglePlayerMenu_ShowCampaign();
    /* Two campaigns plus their blanks: four slots centred three down, as in the retail fresh-profile capture. */
    T_FEQ(sp_row("CampaignListBox", 0, "")->Points.y[FPP_MIN].offset, -3.0f * 0.0315625f, 0.0001f);
    T_ASSERT(tft ? sp_row_shows("CampaignListBox", 0, "Alliance Campaign", "Curse of the Blood Elves", false, 0)
                 : sp_row_shows("CampaignListBox", 0, "Human Campaign", "The Scourge of Lordaeron", false, 0));
    T_ASSERT(sp_row_blank("CampaignListBox", 1));
    T_ASSERT(tft ? sp_row_shows("CampaignListBox", 2, "Scourge Campaign", "Legacy of the Damned", false, 1)
                 : sp_row_shows("CampaignListBox", 2, "Undead Campaign", "Path of the Damned", false, 1));
    T_ASSERT(sp_row_blank("CampaignListBox", 4));

    Cmd_ExecuteString("menu_single_player_campaign_select 0");
    {
        char completed_name[256];
        snprintf(completed_name, sizeof(completed_name), "%s (%s)",
                 tft ? "A Dark Covenant" : "Blackrock & Roll", UI_GetString("HARD"));
#ifdef BZ_FFMPEG
    T_ASSERT(tft ? sp_row_shows("MissionListBox", 4, "Chapter Two", completed_name, false, 3)
                 : sp_row_shows("MissionListBox", 4, "", completed_name, false, 3));
#else
    T_ASSERT(tft ? sp_row_shows("MissionListBox", 0, "Chapter One", "Misconceptions", false, 0)
                 : sp_row_shows("MissionListBox", 0, "", "The Defense of Strahnbrad", false, 0));
    T_ASSERT(tft ? sp_row_shows("MissionListBox", 1, "Chapter Two", completed_name, false, 1)
                 : sp_row_shows("MissionListBox", 1, "", completed_name, false, 1));
    T_ASSERT(sp_row_blank("MissionListBox", 2));
#endif
    }

    captured_command[0] = '\0';
    captured_cvar_name[0] = '\0';
    captured_cvar_value[0] = '\0';
#ifdef BZ_FFMPEG
    Cmd_ExecuteString("menu_single_player_mission_select 3");
#else
    Cmd_ExecuteString("menu_single_player_mission_select 1");
#endif
    T_STREQ(captured_cvar_name, "");
    T_STREQ(captured_cvar_value, "");
    T_STREQ(captured_command,
            tft
                ? "set wc3_campaign_launch 1\nmap \"Maps\\FrozenThrone\\Campaign\\HumanX02.w3x\"\nset wc3_campaign_launch 0"
                : "set wc3_campaign_launch 1\nmap \"Maps\\Campaign\\Human02.w3m\"\nset wc3_campaign_launch 0");

    remove(test_campaign_progress_path);
    hide_expansion_campaign_file = false;
    test_fs_expansion = false;
    test_campaign_visibility = NULL;
    mi = saved;
}

TEST(menu_fdf, single_player_screen_loads_roc_campaigns) {
    test_single_player_campaign_profile(false);
}

TEST(menu_fdf, single_player_screen_loads_tft_campaigns) {
    test_single_player_campaign_profile(true);
}

/* The menu command that a mission ending its campaign sends (G_CampaignMenuTarget): no screen is loaded then. */
static void test_campaign_return(cstring_t command, cstring_t title) {
    menuImport_t saved = mi;
    bool saved_expansion = test_fs_expansion;
    bool saved_skip_transitions = test_skip_menu_transitions;

    test_glue_setup();
    test_map = "Maps\\Campaign\\NightElf07.w3m";
    test_fs_expansion = false;
    test_skip_menu_transitions = true;
    test_campaign_visibility = NULL;
    test_campaign_strings_read_count = 0;
    remove(test_campaign_progress_path);
    mi.FS_ReadFile = test_campaign_strings_fs_read;
    mi.FS_FreeFile = test_fs_free_file;
    mi.Cvar_String = test_cvar_string;
    mi.Cvar_Register = test_cvar_register;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;
    mi.GetRenderer = test_get_renderer;
    mi.UserPath = test_user_path;

    M_Init();
    T_NULL(UI_GetCurrentScreen()); /* Gameplay startup leaves no frontend screen initialized. */
    Cmd_ExecuteString(command);
    T_ASSERT(UI_GetCurrentScreen() == &singlePlayerMenuScreen);
    T_EQ(test_campaign_strings_read_count, 1);
    if (UI_FindFrame("MissionName"))
        T_STREQ(UI_FindFrame("MissionName")->Text, title);
    else
        T_ASSERT(false);
    T_ASSERT(UI_FindFrame("MissionSelectFrame") && !UI_FindFrame("MissionSelectFrame")->hidden);

    Cmd_ExecuteString("menu_single_player_campaign_back");
    T_ASSERT(UI_FindFrame("CampaignSelectFrame") && !UI_FindFrame("CampaignSelectFrame")->hidden);
    T_ASSERT(sp_row_shows("CampaignListBox", 0, "Human Campaign", "The Scourge of Lordaeron", false, 0));
    T_ASSERT(sp_row_shows("CampaignListBox", 6, "Night Elf Campaign", "Eternity's End", false, 3));
    T_EQ(test_campaign_strings_read_count, 1);

    M_Shutdown();
    test_map = "";
    remove(test_campaign_progress_path);
    test_fs_expansion = saved_expansion;
    test_skip_menu_transitions = saved_skip_transitions;
    mi = saved;
}

TEST(menu_fdf, campaign_return_shortcut_loads_campaign_data_after_gameplay) {
    test_campaign_return("menu_single_player_campaign_human", "The Scourge of Lordaeron");
    test_campaign_return("menu_single_player_campaign_undead", "Path of the Damned");
    test_campaign_return("menu_single_player_campaign_orc", "The Invasion of Kalimdor");
    test_campaign_return("menu_single_player_campaign_night_elf", "Eternity's End");
    test_campaign_return("menu_single_player_campaign_tutorial", "Exodus of the Horde");
}

TEST(menu_fdf, campaign_backdrops_play_birth_before_stand) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\SinglePlayerMenu.fdf",
        "UI\\FrameDef\\Glue\\CampaignMenu.fdf",
        "UI\\FrameDef\\Glue\\MapListBox.fdf",
    };
    menuImport_t saved = mi;
    char expected_stand[32];

    test_glue_setup();
    load_ui_files(files, sizeof(files) / sizeof(files[0]));
    mi.Printf = test_ui_printf;
    test_command_imports();
    mi.GetRenderer = test_get_renderer;
    mi.Cvar_String = test_cvar_string;
    mi.FS_ReadFile = test_fs_read_file;
    mi.FS_FreeFile = test_fs_free_file;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;
    mi.UserPath = test_user_path;
    test_fs_expansion = false;
    test_campaign_visibility = NULL;
    remove(test_campaign_progress_path);

    T_ASSERT(singlePlayerMenuScreen.load());
    singlePlayerMenuScreen.init();
    SinglePlayerMenu_ShowCampaign();
    captured_entity_anim[0] = '\0';
    singlePlayerMenuScreen.draw();
    T_STREQ(captured_entity_anim, "Birth@0.0000");

    M_SetActive(true);
    M_Refresh(M_Time() + 500);
    singlePlayerMenuScreen.draw();
    T_STREQ(captured_entity_anim, "Birth@0.5000");
    T_EQ(captured_glue_view.deltaTime, 500);
    T_ASSERT(captured_glue_view.rdflags & RDF_ISOLATED_PARTICLES);
    M_Refresh(M_Time() + 500);
    singlePlayerMenuScreen.draw();
    snprintf(expected_stand, sizeof(expected_stand), "Stand@%.4f",
             (float)(M_Time() % 1000) / 1000.0f);
    T_STREQ(captured_entity_anim, expected_stand);
    M_Refresh(M_Time() + 250);
    singlePlayerMenuScreen.draw();
    snprintf(expected_stand, sizeof(expected_stand), "Stand@%.4f",
             (float)(M_Time() % 1000) / 1000.0f);
    T_STREQ(captured_entity_anim, expected_stand);

    Cmd_ExecuteString("menu_single_player_campaign_orc");
    singlePlayerMenuScreen.draw();
    T_STREQ(captured_entity_anim, "Birth@0.0000");
    M_Refresh(M_Time() + 500);
    singlePlayerMenuScreen.draw();
    T_STREQ(captured_entity_anim, "Birth@0.5000");
    M_Refresh(M_Time() + 500);
    singlePlayerMenuScreen.draw();
    snprintf(expected_stand, sizeof(expected_stand), "Stand@%.4f",
             (float)(M_Time() % 1000) / 1000.0f);
    T_STREQ(captured_entity_anim, expected_stand);

    test_skip_menu_transitions = true;
    Cmd_ExecuteString("menu_single_player_campaign_human");
    singlePlayerMenuScreen.draw();
    snprintf(expected_stand, sizeof(expected_stand), "Stand@%.4f",
             (float)(M_Time() % 1000) / 1000.0f);
    T_STREQ(captured_entity_anim, expected_stand);
    test_skip_menu_transitions = false;

    remove(test_campaign_progress_path);
    mi = saved;
}

TEST(menu_fdf, campaign_backdrops_use_authored_fog_and_reset_between_scenes) {
    cstring_t files[] = {
        "UI\\FrameDef\\GlobalStrings.fdf",
        "UI\\FrameDef\\Glue\\StandardTemplates.fdf",
        "UI\\FrameDef\\Glue\\SinglePlayerMenu.fdf",
        "UI\\FrameDef\\Glue\\CampaignMenu.fdf",
        "UI\\FrameDef\\Glue\\MapListBox.fdf",
    };
    menuImport_t saved = mi;
    bool saved_expansion = test_fs_expansion;

    FOR_LOOP(edition, 2) {
        test_glue_setup();
        load_ui_files(files, sizeof(files) / sizeof(files[0]));
        mi.GetRenderer = test_get_renderer;
        mi.MemAlloc = test_ui_mem_alloc;
        mi.MemFree = test_ui_mem_free;
        test_fs_expansion = edition != 0;
        T_ASSERT(singlePlayerMenuScreen.load());
        singlePlayerMenuScreen.init();
        SinglePlayerMenu_ShowCampaign();
        if (!edition) {
            SinglePlayerMenu_LaunchCampaign("Tutorial");
            singlePlayerMenuScreen.draw();
            T_ASSERT(captured_glue_view.fogEnable);
            T_FEQ(captured_glue_view.fogStart, 17, .001f);
            T_FEQ(captured_glue_view.fogEnd, 2017, .001f);
            T_FEQ(captured_glue_view.fogColor.x, 3 / 255.0f, .001f);
            T_FEQ(captured_glue_view.fogColor.y, 53 / 255.0f, .001f);
            T_FEQ(captured_glue_view.fogColor.z, 79 / 255.0f, .001f);
            T_ASSERT(!(captured_glue_view.rdflags & RDF_NOFOG));
        }
        SinglePlayerMenu_LaunchCampaign("Human");
        singlePlayerMenuScreen.draw();
        T_ASSERT(captured_glue_view.fogEnable);
        T_FEQ(captured_glue_view.fogStart, edition ? 23 : 19, .001f);
        T_FEQ(captured_glue_view.fogEnd, edition ? 9023 : 9019, .001f);
        T_FEQ(captured_glue_view.fogColor.z, (edition ? 57 : 55) / 255.0f, .001f);
        SinglePlayerMenu_LaunchCampaign("Orc");
        singlePlayerMenuScreen.draw();
        T_ASSERT(!captured_glue_view.fogEnable);
        SinglePlayerMenu_LaunchCampaign("Human");
        singlePlayerMenuScreen.draw();
        T_ASSERT(captured_glue_view.fogEnable);
        T_FEQ(captured_glue_view.fogStart, edition ? 23 : 19, .001f);
        singlePlayerMenuScreen.shutdown();
    }
    test_fs_expansion = saved_expansion;
    mi = saved;
}

static char const *utf16le_src_ascii;
static int utf16le_fs_read(cstring_t file_name, void **buf) {
    char const *src = utf16le_src_ascii;
    size_t len = strlen(src);
    /* Encode as UTF-16 LE: BOM (FF FE) then each ASCII char as two bytes. */
    size_t out_size = 2 + len * 2;
    unsigned char *data = malloc(out_size + 2);
    if (!data) return -1;
    data[0] = 0xFF; data[1] = 0xFE;
    for (size_t i = 0; i < len; i++) {
        data[2 + i * 2]     = (unsigned char)src[i];
        data[2 + i * 2 + 1] = 0x00;
    }
    data[out_size]     = 0;
    data[out_size + 1] = 0;
    *buf = data;
    (void)file_name;
    return (int)out_size;
}

static void utf16le_fs_free(void *buf) { free(buf); }

TEST(menu_fdf, utf16le_fdf_is_parsed_correctly) {
    menuImport_t saved = mi;
    frameDef_t *frame;

    reset_ui_state();
    UI_ClearTemplates();

    utf16le_src_ascii =
        "/* UTF-16 LE block comment at file start */\n"
        "// UTF-16 LE line comment\n"
        "Frame \"BACKDROP\" \"UTF16Frame\" {\n"
        "    Width 0.75,\n"
        "    Height 0.50,\n"
        "}\n";

    memset(&mi, 0, sizeof(mi));
    mi.FS_ReadFile = utf16le_fs_read;
    mi.FS_FreeFile = utf16le_fs_free;
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;
    mi.ImageIndex = fake_image_index;
    mi.FontIndex = test_font_index;
    mi.Printf = test_ui_printf;
    test_command_imports();

    UI_ParseFDF("utf16le_test.fdf");
    mi = saved;

    frame = UI_FindFrame("UTF16Frame");
    if (!require_not_null(frame)) return;
    T_EQ(frame->Type, FT_BACKDROP);
    T_FEQ(frame->Width, 0.75f, 0.01f);
    T_FEQ(frame->Height, 0.50f, 0.01f);
}

/* Parsing a template must not fetch art that an instantiated frame overrides. */
TEST(menu_fdf, unused_template_texture_stays_unloaded) {
    reset_ui_state();
    parse_fdf("template_art.fdf",
              "Frame \"BACKDROP\" \"Template\" { BackdropBackground \"Unused.blp\", }"
              "Frame \"BACKDROP\" \"Panel\" INHERITS \"Template\" { BackdropBackground \"Used.blp\", }");
    frameDef_t *panel = UI_FindFrame("Panel");
    if (!require_not_null(panel)) return;
    T_EQ(fake_texture_id, 0);
    T_NOT_NULL(UI_GetTexture(panel->Backdrop.Background));
    T_STREQ(captured_image_path, "Used.blp");
    T_EQ(fake_texture_id, 1);
    T_NOT_NULL(UI_GetTexture(UI_FindFrame("Template")->Backdrop.Background));
    T_STREQ(captured_image_path, "Unused.blp"); /* A real consumer still reaches the renderer's diagnostic path. */
    T_EQ(fake_texture_id, 2);
    T_NULL(UI_GetTexture(0)); T_NULL(UI_GetTexture(1024)); T_NULL(UI_GetTexture(50));
}

static int test_theme_read(cstring_t name, void **buf) {
    cstring_t text = "[Default]\nBackground=Default.blp\n[Human]\nBackground=Human.blp\nConsoleTexture05=Custom05.blp\n";
    (void)name; *buf = strdup(text); return (int)strlen(text);
}

static int test_versioned_theme_read(cstring_t name, void **buf) {
    cstring_t text =
        "[Default]\n"
        "GlueSpriteLayerBackground_V0=RocBackground.mdl\n"
        "GlueSpriteLayerBackground_V1=TftBackground.mdl\n"
        "GlueSpriteLayerTopLeft_V0=RocTopLeft.mdl\n"
        "GlueSpriteLayerTopLeft_V1=TftTopLeft.mdl\n"
        "CampaignFile_V0=UI\\CampaignStrings.txt\n"
        "CampaignFile_V1=UI\\CampaignStrings_exp.txt\n"
        "MainMenuLogo=SharedLogo.mdl\n"
        "MainMenuLogo_V0=RocLogo.mdl\n"
        "MainMenuLogo_V1=TftLogo.mdl\n"
        "OnlyTft_V1=TftOnly.mdl\n";
    (void)name; *buf = strdup(text); return (int)strlen(text);
}

TEST(menu_fdf, versioned_theme_keys_follow_expansion_edition) {
    menuImport_t saved = mi;

    reset_ui_state();
    mi.FS_ReadFile = test_versioned_theme_read;
    mi.FS_FreeFile = test_fs_free_file;
    mi.Cvar_String = test_cvar_string;
    UI_LoadTheme("UI\\war3skins.txt");

    test_fs_expansion = false;
    T_STREQ(Theme_String("GlueSpriteLayerBackground", "Default"), "RocBackground.mdl");
    T_STREQ(Theme_String("GlueSpriteLayerTopLeft", "Default"), "RocTopLeft.mdl");
    T_STREQ(Theme_String("CampaignFile", "Default"), "UI\\CampaignStrings.txt");

    test_fs_expansion = true;
    T_STREQ(Theme_String("GlueSpriteLayerBackground", "Default"), "TftBackground.mdl");
    T_STREQ(Theme_String("GlueSpriteLayerTopLeft", "Default"), "TftTopLeft.mdl");
    T_STREQ(Theme_String("CampaignFile", "Default"), "UI\\CampaignStrings_exp.txt");

    test_fs_expansion = false;
    UI_ClearTheme();
    mi = saved;
}

TEST(menu_fdf, unversioned_theme_key_precedes_edition_variant) {
    menuImport_t saved = mi;

    reset_ui_state();
    mi.FS_ReadFile = test_versioned_theme_read;
    mi.FS_FreeFile = test_fs_free_file;
    mi.Cvar_String = test_cvar_string;
    UI_LoadTheme("UI\\war3skins.txt");

    test_fs_expansion = false;
    T_STREQ(Theme_String("MainMenuLogo", "Default"), "SharedLogo.mdl");
    test_fs_expansion = true;
    T_STREQ(Theme_String("MainMenuLogo", "Default"), "SharedLogo.mdl");

    test_fs_expansion = false;
    T_STREQ(Theme_String("OnlyTft", "Default"), "OnlyTft");

    UI_ClearTheme();
    mi = saved;
}

TEST(menu_fdf, deferred_texture_cache_uses_menu_theme) {
    menuImport_t saved = mi;
    reset_ui_state();
    mi.FS_ReadFile = test_theme_read; mi.FS_FreeFile = test_fs_free_file;
    UI_LoadTheme("UI\\war3skins.txt");
    uint32_t index = UI_LoadTexture("Background", true);
    T_EQ(UI_LoadTexture("Background", true), index);
    T_EQ(fake_texture_id, 0);
    T_NOT_NULL(UI_GetTexture(index));
    T_STREQ(captured_image_path, "Default.blp");
    T_EQ(texture_releases, 0); T_EQ(fake_texture_id, 1);
    T_NOT_NULL(UI_GetTexture(index)); T_EQ(fake_texture_id, 1);
    T_STREQ(Theme_String("Background", "Human"), "Human.blp");
    UI_ClearTheme(); mi = saved;
}

static uint32_t menu_test_refreshes, menu_test_connected;
static void test_lan_refresh(void) { menu_test_refreshes++; }
static uint32_t test_lan_count(void) { return 1; }
static void test_lan_connect(uint32_t index) { menu_test_connected = index; }
static bool test_lan_server(uint32_t index, menuLanGame_t *out) {
    /* an address, as every row the client lists has: the list keeps a selection by its host's address */
    *out = (menuLanGame_t){ .address = "192.0.2.1:27910", .hostname = "Fixture game",
                            .mapname = "Maps\\Melee\\TwinRivers.w3m", .maxPlayers = 2 };
    return index == 0;
}
static int test_menu_map_list(cstring_t path, cstring_t ext, string_t out, int size) {
    cstring_t map = !strcmp(ext, ".w3m") ? "Maps\\Melee\\TwinRivers.w3m" : "Maps\\FrozenThrone\\TwinRivers.w3x";
    (void)path;
    snprintf(out, size, "%s", map);
    return 1;
}

static int test_menu_map_list_with_sidecar(cstring_t path, cstring_t ext, string_t out, int size) {
    size_t used;

    (void)path;
    if (strcmp(ext, ".w3m")) {
        return 0;
    }
    snprintf(out, size, "%s", "Maps\\Melee\\._TwinRivers.w3m");
    used = strlen(out) + 1;
    snprintf(out + used, size - used, "%s", "Maps\\Melee\\TwinRivers.w3m");
    return 2;
}

/* AppleDouble sidecars have no W3I, so they sort first and used to be the
 * first clickable row; the real map must become index zero instead. */
TEST(menu_fdf, sidecar_map_files_are_not_listed) {
    menuImport_t saved = mi;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_with_sidecar;
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_refresh");
    Cmd_ExecuteString("menu_lan_select 0");
    Cmd_ExecuteString("menu_lan_open");
    Cmd_ExecuteString("menu_lan_select 1"); /* row 0 is "[..]" */
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Melee\\TwinRivers.w3m");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* The LAN screens refresh every frame. Finding the selected map's preview reads the whole map file, so it happens
 * when the selection changes, not on every refresh: it read the map 30 times a second, and a protected map logged
 * what its MPQ header carries each time. */
TEST(menu_fdf, lan_create_reads_selected_map_once) {
    menuImport_t saved = mi;
    uint32_t reads;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list;
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_refresh");
    Cmd_ExecuteString("menu_lan_select 1"); /* the folders are FrozenThrone and Melee */
    Cmd_ExecuteString("menu_lan_open");
    Cmd_ExecuteString("menu_lan_select 1"); /* row 0 is "[..]" */
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Melee\\TwinRivers.w3m");
    reads = map_reads;
    T_ASSERT(reads > 0);
    for (int i = 0; i < 30; i++)
        test_glue_tick(16);
    T_EQ(map_reads, reads);
    Cmd_ExecuteString("menu_lan_refresh"); /* a refresh rescans the maps and finds the preview again */
    T_ASSERT(map_reads > reads);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Localized Blizzard maps start their war3map.wts with the UTF-8 BOM re-encoded through a Windows code page, which hid
 * the first string (the map name) and left the raw TRIGSTR_000 in the list: the Polish maps' CP1250 first, then the
 * German ones' CP1252. 80 maps of the German Frozen Throne begin so, and 39 of them with their own name, Twisted Meadows
 * ("Wiesenwogen") among them. */
TEST(menu_fdf, map_strings_survive_mangled_bom) {
    menuImport_t saved = mi;
    char mangled[] = "\xC4\x8F\xC2\xBB\xC5\xBCSTRING 0\r\n{\r\nGrabie\xC5\xBC\r\n}\r\n\r\nSTRING 1\r\n{\r\n1na1\r\n}\r\n";
    char german[] = "\xC3\xAF\xC2\xBB\xC2\xBFSTRING 1\r\n{\r\nWiesenwogen\r\n}\r\n\r\nSTRING 2\r\n{\r\n1 gg. 1\r\n}\r\n";
    char real[] = "\xEF\xBB\xBFSTRING 0\r\n{\r\nName\r\n}\r\n";
    mapInfo_t info;
    char out[64];

    memset(&mi, 0, sizeof(mi));
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;

    memset(&info, 0, sizeof(info));
    UI_ParseTrigStrings(mangled, &info);
    UI_ResolveMapInfoString(&info, "TRIGSTR_000", out, sizeof(out));
    T_STREQ(out, "Grabie\xC5\xBC");
    UI_ResolveMapInfoString(&info, "TRIGSTR_001", out, sizeof(out));
    T_STREQ(out, "1na1");
    UI_FreeMapInfo(&info);

    memset(&info, 0, sizeof(info));
    UI_ParseTrigStrings(german, &info);
    UI_ResolveMapInfoString(&info, "TRIGSTR_001", out, sizeof(out));
    T_STREQ(out, "Wiesenwogen");
    UI_ResolveMapInfoString(&info, "TRIGSTR_002", out, sizeof(out));
    T_STREQ(out, "1 gg. 1");
    UI_FreeMapInfo(&info);

    memset(&info, 0, sizeof(info));
    UI_ParseTrigStrings(real, &info);
    UI_ResolveMapInfoString(&info, "TRIGSTR_000", out, sizeof(out));
    T_STREQ(out, "Name");
    UI_FreeMapInfo(&info);
    mi = saved;
}

static char const test_world_edit_strings[] =
    "\xEF\xBB\xBF[WorldEditStrings]\r\nWESTRING_MAPSIZE_TINY=Bardzo ma\xC5\x82""a\r\n"
    "WESTRING_MAPSIZE_LARGE=Du\xC5\xBC""a\r\nWESTRING_LOCALE_LORDAERON_WINTER=Zima Lordaeronu\r\n";

static char const test_world_edit_data[] =
    "[MapSizes]\r\nNumSizes=3\r\nSize00=5000,WESTRING_MAPSIZE_TINY\r\nSize01=9000,WESTRING_MAPSIZE_SMALL\r\n"
    "Size02=999999,WESTRING_MAPSIZE_LARGE\r\n";
static char const test_world_edit_data_stock[] =
    "[MapSizes]\r\nNumSizes=9\r\nSize00=6600,WESTRING_MAPSIZE_TINY\r\nSize01=12800,WESTRING_MAPSIZE_EXTRASMALL\r\n"
    "Size02=21000,WESTRING_MAPSIZE_SMALL\r\nSize03=31000,WESTRING_MAPSIZE_MEDIUM\r\n"
    "Size04=43500,WESTRING_MAPSIZE_LARGE\r\nSize05=74000,WESTRING_MAPSIZE_EXTRALARGE\r\n"
    "Size06=135000,WESTRING_MAPSIZE_HUGE\r\nSize07=215000,WESTRING_MAPSIZE_EPIC\r\n"
    "Size08=999999,WESTRING_MAPSIZE_LEGENDARY\r\n";
static char const *test_world_edit_sizes = test_world_edit_data;

static int test_world_edit_read(cstring_t path, void **out) {
    cstring_t const text = !strcmp(path, "UI\\WorldEditGameStrings.txt") ? test_world_edit_strings
                         : !strcmp(path, "UI\\WorldEditData.txt") ? test_world_edit_sizes : NULL;
    *out = (void *)text;
    return text ? (int)strlen(text) : -1;
}

static void test_world_edit_free(handle_t data) { (void)data; }

/* Size labels follow UI\WorldEditData.txt's [MapSizes] bands (the largest area, in cells, of each) and name them from
 * the localized string table; a key the table lacks shows as the key. Tileset labels fall back to English. */
TEST(menu_fdf, map_size_and_tileset_use_localized_strings) {
    menuImport_t saved = mi;

    memset(&mi, 0, sizeof(mi));
    mi.MemAlloc = test_ui_mem_alloc;
    mi.MemFree = test_ui_mem_free;
    UI_ClearWorldEditStrings();
    test_world_edit_sizes = test_world_edit_data;
    mi.FS_ReadFile = test_world_edit_read;
    mi.FS_FreeFile = test_world_edit_free;
    /* A non-stock table: three bands at 5000, 9000 and the rest. */
    T_STREQ(UI_MapSizeName(64, 64), "Bardzo ma\xC5\x82""a"); /* 4096 */
    T_STREQ(UI_MapSizeName(80, 100), "WESTRING_MAPSIZE_SMALL"); /* 8000: key absent from the string table */
    T_STREQ(UI_MapSizeName(96, 96), "Du\xC5\xBC""a"); /* 9216, past the second band */
    T_STREQ(UI_MapSizeName(480, 480), "Du\xC5\xBC""a");
    /* Retail's nine bands: a 96 x 96 map is Extra Small, 200 x 200 Large, 256 x 256 Extra Large. */
    UI_ClearWorldEditStrings();
    test_world_edit_sizes = test_world_edit_data_stock;
    T_STREQ(UI_MapSizeName(64, 64), "Bardzo ma\xC5\x82""a");
    T_STREQ(UI_MapSizeName(96, 96), "WESTRING_MAPSIZE_EXTRASMALL");
    T_STREQ(UI_MapSizeName(160, 160), "WESTRING_MAPSIZE_MEDIUM");
    T_STREQ(UI_MapSizeName(200, 200), "Du\xC5\xBC""a");
    T_STREQ(UI_MapSizeName(256, 256), "WESTRING_MAPSIZE_EXTRALARGE");
    T_STREQ(UI_MapTilesetName('W'), "Zima Lordaeronu");
    T_STREQ(UI_MapTilesetName('J'), "Dalaran Ruins");
    T_NULL(UI_MapTilesetName('?'));
    UI_ClearWorldEditStrings();
    mi = saved;
}

/* Map descriptions use CRLF; a lone CR draws as a missing glyph. */
TEST(menu_fdf, map_info_text_normalizes_line_breaks) {
    char text[] = "One\r\nTwo\rThree\tFour\nFive";

    UI_SanitizeMapInfoText(text);
    T_STREQ(text, "One\nTwo\nThree Four\nFive");
}

static int test_menu_map_list_folders(cstring_t path, cstring_t ext, string_t out, int size) {
    static cstring_t const files[] = {
        "Maps\\Zeta.w3m", "Maps\\Alpha.w3m", "Maps\\Download\\Inner.w3m", "Maps\\Download\\Deep\\Leaf.w3m",
    };
    size_t used = 0;
    int count = 0;

    (void)path;
    if (!strcmp(ext, ".w3x")) {
        snprintf(out, size, "%s", "Maps\\Hidden.w3x");
        return 1;
    }
    if (strcmp(ext, ".w3m")) {
        return 0;
    }
    for (uint32_t i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        used += (size_t)snprintf(out + used, size - used, "%s", files[i]) + 1;
        count++;
    }
    return count;
}

/* Folders come first, Enter opens them, "[..]" returns and re-selects the folder that was left. */
TEST(menu_fdf, map_list_browses_folders) {
    menuImport_t saved = mi;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_folders;
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_refresh");
    /* Root: the Download folder, then maps; the first map is selected by default. */
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Alpha.w3m");
    /* Reign of Chaos hides the .w3x map: the root holds only Download, Alpha and Zeta. */
    Cmd_ExecuteString("menu_lan_select 2");
    Cmd_ExecuteString("menu_lan_select 3"); /* out of range, ignored */
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Zeta.w3m");
    Cmd_ExecuteString("menu_lan_select 0");
    T_NULL(LAN_SelectedMapPath());
    Cmd_ExecuteString("menu_lan_open");
    /* Download: "[..]" is selected, then folder Deep, then the map. */
    T_NULL(LAN_SelectedMapPath());
    Cmd_ExecuteString("menu_lan_select 2");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Download\\Inner.w3m");
    Cmd_ExecuteString("menu_lan_select 1");
    Cmd_ExecuteString("menu_lan_open");
    Cmd_ExecuteString("menu_lan_select 1");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Download\\Deep\\Leaf.w3m");
    Cmd_ExecuteString("menu_lan_select 0");
    Cmd_ExecuteString("menu_lan_open"); /* up to Download, Deep selected */
    Cmd_ExecuteString("menu_lan_select 0");
    Cmd_ExecuteString("menu_lan_open"); /* up to the root, Download selected */
    T_NULL(LAN_SelectedMapPath());
    Cmd_ExecuteString("menu_lan_select 1");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Alpha.w3m");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* A map whose path does not fit the list's PATHSTR, and Alpha. */
static int test_menu_map_list_long(cstring_t path, cstring_t ext, string_t out, int size) {
    char longest[sizeof(PATHSTR) + 32];

    (void)path;
    if (strcmp(ext, ".w3m"))
        return 0;
    memset(longest, 'x', sizeof(longest) - 1);
    longest[sizeof(longest) - 1] = '\0';
    memcpy(longest, "Maps\\", 5);
    memcpy(longest + sizeof(longest) - 5, ".w3m", 4);
    return snprintf(out, size, "%s%c%s", longest, '\0', "Maps\\Alpha.w3m") > 0 ? 2 : 0;
}

/* A path too long for the map list is left out (and logged), never cut into a path that names no map. */
TEST(menu_fdf, map_list_leaves_out_a_path_too_long_for_it) {
    menuImport_t saved = mi;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_long;
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_refresh");
    T_EQ(LAN_MapListState()->count, 1u);
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Alpha.w3m");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* menu_lan_pick opens a map's folder and selects it by path, so a script does not depend on which folders sort
 * ahead of it (an install's Maps may hold a "compat" folder before "Download"). */
TEST(menu_fdf, map_list_picks_a_map_by_path) {
    menuImport_t saved = mi;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_folders;
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_pick Maps\\Download\\Deep\\Leaf.w3m");
    Cmd_ExecuteString("menu_lan_refresh");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Download\\Deep\\Leaf.w3m");
    Cmd_ExecuteString("menu_lan_select 0"); /* "[..]": the list shows the map's own folder */
    Cmd_ExecuteString("menu_lan_open");
    Cmd_ExecuteString("menu_lan_select 2");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Download\\Inner.w3m");
    /* The pick is used once: the next refresh keeps the current selection. */
    Cmd_ExecuteString("menu_lan_refresh");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Download\\Inner.w3m");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* The single-player custom game is one screen: picking a map in the list stays local, nothing is published. */
TEST(menu_fdf, skirmish_screen_follows_map_list_selection) {
    menuImport_t saved = mi;
    frameDef_t *start;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_folders;
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    /* The first map of the root is selected by default. */
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Alpha.w3m");
    start = UI_FindFrame("StartGameButton");
    T_NOT_NULL(start);
    Cmd_ExecuteString("menu_lan_select 2");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Zeta.w3m");
    T_NULL(strstr(captured_command, "lobby_"));
    /* Return accepts the selected map and Escape cancels, as in the original client. */
    captured_command[0] = '\0';
    T_ASSERT(LAN_MapListKeyEvent(13));
    T_ASSERT(strstr(captured_command, "menu_game_setup_start") != NULL);
    captured_command[0] = '\0';
    gameSetupScreen.key_event(27, true);
    T_ASSERT(strstr(captured_command, "menu_game") != NULL);
    /* Home, End, PageUp and PageDown move the selection by rows (five rows are visible here). */
    T_ASSERT(LAN_MapListKeyEvent(146));
    T_NULL(LAN_SelectedMapPath());
    T_ASSERT(LAN_MapListKeyEvent(147));
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Zeta.w3m");
    T_ASSERT(LAN_MapListKeyEvent(144));
    T_NULL(LAN_SelectedMapPath());
    T_ASSERT(LAN_MapListKeyEvent(145));
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Zeta.w3m");
    /* A folder row has no map: nothing can be started. */
    Cmd_ExecuteString("menu_lan_select 0");
    T_NULL(LAN_SelectedMapPath());
    T_ASSERT(start->disabled);
    Cmd_ExecuteString("menu_lan_open");
    Cmd_ExecuteString("menu_lan_select 2");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Download\\Inner.w3m");
    T_ASSERT(!start->disabled);
    /* Leaving and reopening starts again at the root with the first map and its lobby. */
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Alpha.w3m");
    T_NULL(strstr(captured_command, "lobby_"));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Skirmish.fdf's button under the map description swaps the map info for AdvancedOptionsPane.fdf in place and back,
 * at the place the FDF authors, without moving the glue panels. */
TEST(menu_fdf, skirmish_advanced_options_button_swaps_map_info_in_place) {
    menuImport_t saved = mi;
    frameDef_t *skirmish, *map_panel, *adv_panel, *map_button, *adv_button, *pane, *container;
    rect_t rect, root;
    char result[256];

    test_glue_setup();
    mi.GetRenderer = test_get_renderer;
    mi.FS_GetFileList = test_menu_map_list_folders;
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    test_glue_tick(0);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    skirmish = UI_FindFrame("Skirmish");
    if (!require_not_null(skirmish)) { mi = saved; return; }
    map_panel = UI_FindChildFrame(skirmish, "MapInfoPanel");
    adv_panel = UI_FindChildFrame(skirmish, "AdvancedOptionsPanel");
    map_button = UI_FindChildFrame(skirmish, "MapInfoButton");
    adv_button = UI_FindChildFrame(skirmish, "AdvancedOptionsButton");
    container = UI_FindChildFrame(skirmish, "AdvancedOptionsPaneContainer");
    pane = UI_FindFrame("AdvancedOptionsPane");
    T_NOT_NULL(map_panel); T_NOT_NULL(adv_panel); T_NOT_NULL(map_button); T_NOT_NULL(adv_button); T_NOT_NULL(pane);
    if (!map_panel || !adv_panel || !map_button || !adv_button || !pane) { mi = saved; return; }
    /* The map info shows first; its button reads KEY_ADVANCED_OPTIONS and sits where Skirmish.fdf puts it. */
    T_ASSERT(!map_panel->hidden);
    T_ASSERT(adv_panel->hidden);
    T_STREQ(UI_FindChildFrame(map_button, "MapInfoButtonText")->Text, "Fixture Advanced Options");
    T_ASSERT(UI_FrameLaidOutRect(map_button, &rect));
    /* The undrawn Skirmish root fills the screen like the drawn GameChatroom root. */
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("GameChatroom"), &root));
    T_ASSERT(fabsf((root.x + root.w - 0.015f - 0.032f) - (rect.x + rect.w)) < 0.0005f);
    T_ASSERT(fabsf((root.y + 0.36f + 0.015625f) - rect.y) < 0.0005f);
    /* A real click opens the advanced options in place of the map info, with the glue panels at rest. */
    captured_command[0] = '\0';
    T_ASSERT(UI_ClickFrame("MapInfoButton", 1, result, sizeof(result)));
    T_STREQ(captured_command, "menu_game_setup_advanced 1");
    Cmd_ExecuteString(captured_command);
    test_glue_tick(0);
    T_ASSERT(map_panel->hidden);
    T_ASSERT(!adv_panel->hidden);
    T_ASSERT(UI_FindChildFrame(UI_FindFrame("GameChatroom"), "MapInfoPaneContainer")->hidden);
    T_ASSERT(pane->Parent == container);
    T_ASSERT(UI_FrameLaidOutRect(UI_FindChildFrame(pane, "LockTeamsCheckBox"), &rect));
    T_STREQ(UI_FindChildFrame(adv_button, "AdvancedOptionsButtonText")->Text, "Fixture Map Info");
    T_STREQ(captured_sprite_anim[0], "SinglePlayerSkirmish Stand");
    T_STREQ(captured_sprite_anim[1], "SinglePlayerSkirmish Stand");
    /* Single player's custom game offers the options but Random Races and Observers, as 1.29.2's (the rest of the
     * pane's behaviour is test_menu_advanced_options.c). */
    T_ASSERT(!UI_FindChildFrame(pane, "LockTeamsCheckBox")->disabled);
    T_ASSERT(!UI_FindChildFrame(pane, "MapVisibilityMenu")->disabled);
    T_ASSERT(UI_FindChildFrame(pane, "RandomRacesCheckBox")->disabled);
    T_ASSERT(UI_FindChildFrame(pane, "ObserversMenu")->disabled);
    T_STREQ(UI_PopupTitleTextFrame(UI_FindChildFrame(pane, "ObserversMenu"))->Text, "Fixture No Observers");
    T_STREQ(UI_PopupTitleTextFrame(UI_FindChildFrame(pane, "MapVisibilityMenu"))->Text, "Fixture Default Visibility");
    /* The other button brings the map info back. */
    captured_command[0] = '\0';
    T_ASSERT(UI_ClickFrame("AdvancedOptionsButton", 1, result, sizeof(result)));
    T_STREQ(captured_command, "menu_game_setup_advanced 0");
    Cmd_ExecuteString(captured_command);
    test_glue_tick(0);
    T_ASSERT(!map_panel->hidden);
    T_ASSERT(adv_panel->hidden);
    T_ASSERT(!UI_FindChildFrame(UI_FindFrame("GameChatroom"), "MapInfoPaneContainer")->hidden);
    /* Leaving with the options open and coming back opens on the map info again. */
    Cmd_ExecuteString("menu_game_setup_advanced 1");
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    T_ASSERT(!map_panel->hidden);
    T_ASSERT(adv_panel->hidden);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

static int test_menu_map_list_transport(cstring_t path, cstring_t ext, string_t out, int size) {
    (void)path;
    if (strcmp(ext, ".w3m")) {
        return 0;
    }
    snprintf(out, size, "%s", "Maps\\Transport.w3m");
    return 1;
}

/* A connect target left by a remote lobby must not lock the solo screen in guest mode. */
TEST(menu_fdf, skirmish_ignores_stale_connect_target) {
    menuImport_t saved = mi;
    frameDef_t *start;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_folders;
    mi.Cvar_Set = test_cvar_set;
    mi.Cvar_String = test_cvar_string;
    snprintf(test_connect_target, sizeof(test_connect_target), "192.0.2.1");
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_EQ(test_connect_target[0], '\0');
    start = UI_FindFrame("StartGameButton");
    T_NOT_NULL(start);
    T_ASSERT(!start->disabled);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Slots come from the real map; choosing the loaded map again and a lobby echo of that map change nothing. */
TEST(menu_fdf, skirmish_keeps_slot_edits_over_reselect_and_lobby_echo) {
    menuImport_t saved = mi;
    lobbyState_t echo = {
        .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 2,
        .slots = {
            { .visible = true, .type = LOBBY_SLOT_HUMAN, .map_player = 0 },
            { .visible = true, .type = LOBBY_SLOT_OPEN, .map_player = 1, .race = 3, .team = 4, .color = 7 },
        },
    };
    unsigned slot, visible, player, type, race, team, color;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_transport;
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Transport.w3m");
    GameSetup_SetSlotType(1, 3); /* the name popup row Computer (Normal) */
    Cmd_ExecuteString("menu_lan_select 0"); /* the row of the map that is already loaded */
    GameSetup_UpdateLobbySetup(&echo);     /* a stale echo of the same map */
    captured_command[0] = '\0';
    T_ASSERT(GameSetup_StartGame());
    T_ASSERT(strstr(captured_command, "lobby_slot 1 ") != NULL);
    T_EQ(sscanf(strstr(captured_command, "lobby_slot 1 "), "lobby_slot %u %u %u %u %u %u %u",
                &slot, &visible, &player, &type, &race, &team, &color), 7);
    T_EQ(type, LOBBY_SLOT_COMPUTER);
    T_ASSERT(race != 3 && team != 4 && color != 7);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

static cstring_t test_slot_popup_text(cstring_t row_name, cstring_t popup_name) {
    frameDef_t *popup = UI_FindChildFrame(UI_FindFrame(row_name), popup_name);
    frameDef_t *text = popup ? UI_PopupTitleTextFrame(popup) : NULL;
    return text && text->Text ? text->Text : "";
}

static void test_start_slot(uint32_t index, unsigned *type, unsigned *race) {
    char prefix[32];
    cstring_t line;
    unsigned slot, visible, player, team, color;

    snprintf(prefix, sizeof(prefix), "lobby_slot %u ", (unsigned)index);
    line = strstr(captured_command, prefix);
    T_NOT_NULL(line);
    if (line) T_EQ(sscanf(line, "lobby_slot %u %u %u %u %u %u %u", &slot, &visible, &player, type, race, &team, &color), 7);
}

/* PlayerSlot.fdf lays out a Custom Game row (DownloadValue, then name, race, team, colour and handicap at their FDF
 * widths), its texts are GlobalStrings.fdf's, the profile's own slot is a plain name field, the map's other User slot
 * is a Computer (Normal), and races start at Random unless the W3I fixes the player settings. */
TEST(menu_fdf, skirmish_slots_follow_player_slot_fdf_strings_and_w3i) {
    menuImport_t saved = mi;
    struct { cstring_t name; float width; } const columns[] = {
        { "NameMenu", 0.178125f }, { "RaceMenu", 0.09f }, { "TeamButton", 0.09f },
        { "ColorButton", 0.04f }, { "HandicapMenu", 0.055f },
    };
    rect_t container, rect;
    frameDef_t *own, *other, *arrow;
    unsigned type, race;
    float x;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_transport;
    mi.Cvar_Set = test_cvar_set;
    snprintf(test_player_name, sizeof(test_player_name), "ref");
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Transport.w3m");
    UI_DrawFrame(UI_FindFrame("GameChatroom"));
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("TeamSetupContainer"), &container));
    /* The name popup starts DownloadValue's 0.0225 plus 0.0035 in; each column follows the last at its FDF width. */
    x = container.x + 0.026f;
    FOR_LOOP(i, sizeof(columns) / sizeof(columns[0])) {
        T_ASSERT(UI_FrameLaidOutRect(UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot0"), columns[i].name), &rect));
        T_FEQ(rect.x, x, 0.0001f);
        T_FEQ(rect.w, columns[i].width, 0.0001f);
        x += columns[i].width;
    }
    own = UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot0"), "NameMenu");
    other = UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot1"), "NameMenu");
    T_NOT_NULL(own);
    T_NOT_NULL(other);
    T_STREQ(test_slot_popup_text("CreateGamePlayerSlot0", "NameMenu"), "ref");
    T_ASSERT(own->disabled);
    arrow = UI_FindChildFrame(own, own->Popup.ArrowFrame);
    T_ASSERT(arrow && arrow->hidden);
    T_STREQ(test_slot_popup_text("CreateGamePlayerSlot1", "NameMenu"), "Fixture Computer (Normal)");
    T_ASSERT(!other->disabled);
    arrow = UI_FindChildFrame(other, other->Popup.ArrowFrame);
    T_ASSERT(arrow && !arrow->hidden);
    FOR_LOOP(i, 2) {
        cstring_t row = i ? "CreateGamePlayerSlot1" : "CreateGamePlayerSlot0";
        frameDef_t *team = UI_FindChildFrame(UI_FindChildFrame(UI_FindFrame(row), "TeamButton"), "TeamButtonTitle");
        /* The W3I says Human for both, but without Fixed Player Settings the race is the player's choice. */
        T_STREQ(test_slot_popup_text(row, "RaceMenu"), "Fixture Random");
        T_STREQ(test_slot_popup_text(row, "HandicapMenu"), "Fixture 100%");
        T_NOT_NULL(team);
        T_STREQ(team ? team->Text : "", "Fixture Team 1"); /* the fixture's one custom force holds both players */
    }
    captured_command[0] = '\0';
    T_ASSERT(GameSetup_StartGame());
    test_start_slot(0, &type, &race);
    T_EQ(type, LOBBY_SLOT_HUMAN);
    T_EQ(race, kPlayerRaceNone);
    test_start_slot(1, &type, &race);
    T_EQ(type, LOBBY_SLOT_COMPUTER);
    T_EQ(race, kPlayerRaceNone);
    T_ASSERT(strstr(captured_command, "lobby_slot 0 1 0 1 0 0 0 1 100 \"ref\"") != NULL); /* Normal, 100% */
    T_ASSERT(strstr(captured_command, "\"Fixture Computer (Normal)\"") != NULL);

    /* Fixed Player Settings: the W3I's Orc and Night Elf hold and cannot be changed. */
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\FixedSettings.w3m\"");
    T_STREQ(test_slot_popup_text("CreateGamePlayerSlot0", "RaceMenu"), "Fixture Orc");
    T_STREQ(test_slot_popup_text("CreateGamePlayerSlot1", "RaceMenu"), "Fixture Night Elf");
    T_ASSERT(UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot1"), "RaceMenu")->disabled);
    captured_command[0] = '\0';
    T_ASSERT(GameSetup_StartGame());
    test_start_slot(0, &type, &race);
    T_EQ(race, kPlayerRaceOrc);
    test_start_slot(1, &type, &race);
    T_EQ(type, LOBBY_SLOT_COMPUTER);
    T_EQ(race, kPlayerRaceNightElf);
    snprintf(test_player_name, sizeof(test_player_name), "Player");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Opens a slot row's popup, draws it and clicks the row as a player would, then runs the command the click queued. */
static void test_pick_slot_popup_row(cstring_t row_name, cstring_t popup_name, cstring_t menu_name, uint32_t item) {
    frameDef_t *popup = UI_FindChildFrame(UI_FindFrame(row_name), popup_name);
    frameDef_t *menu = popup ? UI_FindChildFrame(popup, menu_name) : NULL;

    T_NOT_NULL(menu);
    if (!menu) return;
    T_ASSERT(item < menu->Menu.ItemCount);
    UI_TogglePopup(popup);
    popup_row_text = menu->Menu.Items[item].text;
    popup_row_rect = (rect_t){0};
    UI_DrawFrame(UI_FindFrame("GameChatroom"));
    T_ASSERT(popup_row_rect.h > 0);
    captured_command[0] = 0;
    UI_PopupSelectItem(popup_row_rect.x + popup_row_rect.w / 2, popup_row_rect.y + popup_row_rect.h / 2);
    popup_row_text = NULL;
    Cbuf_AddText(captured_command);
    Cbuf_AddText("\n");
    captured_command[0] = 0;
    Cbuf_Execute();
}

/* Custom Game's name popup offers retail's Open, Closed and a computer per AI level (GlobalStrings COMPUTER_NEWBIE,
 * _NORMAL, _INSANE), and the handicap popup PlayerSlot.fdf's PERCENT_100 ... PERCENT_50 rows; it used to offer only
 * Computer (Normal) and no handicap at all. Picking Computer (Insane) and 70% reaches Start's lobby_slot line, which
 * process_map_launch.lobby_slots_reach_main_and_only_computer_starts_ai carries into the started game. Our own two, a Hard
 * one with retail's word for it and a Master, stand among retail's where their strength puts them (#2139). */
TEST(menu_fdf, custom_game_slot_difficulty_and_handicap) {
    menuImport_t saved = mi;
    cstring_t const names[] = {
        "Fixture Open", "Fixture Closed", "Fixture Computer (Easy)", "Fixture Computer (Normal)",
        "Fixture Computer (Fixture Hard)", "Fixture Computer (Insane)", "Fixture Computer (Master)",
    };
    static struct { uint32_t row, level; cstring_t name; } const ours[] = {
        { 4, WC3_AI_DIFFICULTY_HARD, "Fixture Computer (Fixture Hard)" },
        { 6, WC3_AI_DIFFICULTY_MASTER, "Fixture Computer (Master)" },
    };
    unsigned f[9];

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_transport;
    mi.Cvar_Set = test_cvar_set;
    snprintf(test_player_name, sizeof(test_player_name), "ref");
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    FOR_LOOP(edition, 2) {
        frameDef_t *row, *name_menu, *handicap_menu;

        test_fs_expansion = edition;
        Cmd_ExecuteString("menu_single_player_skirmish");
        test_glue_tick(1000);
        Cmd_ExecuteString("menu_game_setup_map \"Maps\\Transport.w3m\""); /* fresh slots from the map */
        row = UI_FindFrame("CreateGamePlayerSlot1");
        name_menu = UI_FindChildFrame(UI_FindChildFrame(row, "NameMenu"), "NamePopupMenuMenu");
        handicap_menu = UI_FindChildFrame(UI_FindChildFrame(row, "HandicapMenu"), "HandicapPopupMenuMenu");
        T_NOT_NULL(name_menu);
        T_NOT_NULL(handicap_menu);
        if (!name_menu || !handicap_menu) break;
        T_EQ(name_menu->Menu.ItemCount, sizeof(names) / sizeof(names[0]));
        FOR_LOOP(i, MIN(name_menu->Menu.ItemCount, sizeof(names) / sizeof(names[0])))
            T_STREQ(name_menu->Menu.Items[i].text, names[i]);
        T_EQ(handicap_menu->Menu.ItemCount, 6);
        T_STREQ(handicap_menu->Menu.Items[3].text, "Fixture 70%");
        T_ASSERT(!UI_FindChildFrame(row, "HandicapMenu")->disabled);

        test_pick_slot_popup_row("CreateGamePlayerSlot1", "NameMenu", "NamePopupMenuMenu", 5);
        test_pick_slot_popup_row("CreateGamePlayerSlot1", "HandicapMenu", "HandicapPopupMenuMenu", 3);
        T_STREQ(test_slot_popup_text("CreateGamePlayerSlot1", "NameMenu"), "Fixture Computer (Insane)");
        T_STREQ(test_slot_popup_text("CreateGamePlayerSlot1", "HandicapMenu"), "Fixture 70%");
        T_STREQ(test_slot_popup_text("CreateGamePlayerSlot0", "HandicapMenu"), "Fixture 100%");
        captured_command[0] = '\0';
        T_ASSERT(GameSetup_StartGame());
        T_NOT_NULL(strstr(captured_command, "lobby_slot 1 "));
        if (!strstr(captured_command, "lobby_slot 1 ")) break;
        T_EQ(sscanf(strstr(captured_command, "lobby_slot 1 "), "lobby_slot %u %u %u %u %u %u %u %u %u",
                    &f[0], &f[1], &f[2], &f[3], &f[4], &f[5], &f[6], &f[7], &f[8]), 9);
        T_EQ(f[3], LOBBY_SLOT_COMPUTER);
        T_EQ(f[7], WC3_AI_DIFFICULTY_INSANE);
        T_EQ(f[8], 70);
        T_ASSERT(strstr(captured_command, "\"Fixture Computer (Insane)\"") != NULL); /* the game's player name */
        T_ASSERT(strstr(captured_command, "lobby_slot 0 1 0 1 0 0 0 1 100 \"ref\"") != NULL);

        FOR_LOOP(i, sizeof(ours) / sizeof(*ours)) {
            test_pick_slot_popup_row("CreateGamePlayerSlot1", "NameMenu", "NamePopupMenuMenu", ours[i].row);
            T_STREQ(test_slot_popup_text("CreateGamePlayerSlot1", "NameMenu"), ours[i].name);
            captured_command[0] = '\0';
            T_ASSERT(GameSetup_StartGame());
            T_EQ(sscanf(strstr(captured_command, "lobby_slot 1 "), "lobby_slot %u %u %u %u %u %u %u %u %u",
                        &f[0], &f[1], &f[2], &f[3], &f[4], &f[5], &f[6], &f[7], &f[8]), 9);
            T_EQ(f[3], LOBBY_SLOT_COMPUTER);
            T_EQ(f[7], ours[i].level);
            T_ASSERT(strstr(captured_command, ours[i].name) != NULL);
        }

        /* Easy, then back to Open: an Open slot keeps the W3I name and Normal. */
        test_pick_slot_popup_row("CreateGamePlayerSlot1", "NameMenu", "NamePopupMenuMenu", 2);
        T_STREQ(test_slot_popup_text("CreateGamePlayerSlot1", "NameMenu"), "Fixture Computer (Easy)");
        test_pick_slot_popup_row("CreateGamePlayerSlot1", "NameMenu", "NamePopupMenuMenu", 0);
        captured_command[0] = '\0';
        T_ASSERT(GameSetup_StartGame());
        T_EQ(sscanf(strstr(captured_command, "lobby_slot 1 "), "lobby_slot %u %u %u %u %u %u %u %u %u",
                    &f[0], &f[1], &f[2], &f[3], &f[4], &f[5], &f[6], &f[7], &f[8]), 9);
        T_EQ(f[3], LOBBY_SLOT_OPEN);
        T_EQ(f[7], WC3_AI_DIFFICULTY_NORMAL);
        T_EQ(f[8], 70);
    }
    test_fs_expansion = false;
    snprintf(test_player_name, sizeof(test_player_name), "Player");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* A LAN guest's screen shows what the host chose: the lobby echo's AI level names the computer and its handicap
 * titles the handicap popup. */
TEST(menu_fdf, lan_lobby_echo_shows_ai_difficulty_and_handicap) {
    menuImport_t saved = mi;
    lobbyState_t echo = {
        .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 2, .local_slot = 0,
        .slots = {
            { .visible = true, .occupied = true, .type = LOBBY_SLOT_HUMAN, .map_player = 0, .name = "guest",
              .difficulty = WC3_AI_DIFFICULTY_NORMAL, .handicap = 50 },
            { .visible = true, .type = LOBBY_SLOT_COMPUTER, .map_player = 1, .team = 1, .color = 1,
              .difficulty = WC3_AI_DIFFICULTY_NEWBIE, .handicap = 80 },
        },
    };
    menuExport_t api;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_transport;
    mi.Cvar_Set = test_cvar_set;
    api = M_GetAPI(mi);
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_start");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    api.UpdateLobbySetup(&echo);
    T_STREQ(test_slot_popup_text("CreateGamePlayerSlot1", "NameMenu"), "Fixture Computer (Easy)");
    T_STREQ(test_slot_popup_text("CreateGamePlayerSlot1", "HandicapMenu"), "Fixture 80%");
    T_STREQ(test_slot_popup_text("CreateGamePlayerSlot0", "HandicapMenu"), "Fixture 50%");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* The LAN host lobby shares the rows: its own slot is the plain name field, the map's other User slot stays Open for
 * a player to join (as the lobby publishes it), and a guest's echo marks the guest's own slot instead. The host alone
 * may not start (NEED_MORE_THAN_ONE, test_menu_lobby_start.c). */
TEST(menu_fdf, lan_lobby_slots_keep_open_and_mark_the_local_slot) {
    menuImport_t saved = mi;
    lobbyState_t echo = {
        .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 2, .local_slot = 1,
        .slots = {
            { .visible = true, .type = LOBBY_SLOT_HUMAN, .map_player = 0, .name = "host" },
            { .visible = true, .type = LOBBY_SLOT_HUMAN, .map_player = 1, .name = "guest", .team = 1, .color = 1 },
        },
    };
    frameDef_t *own, *other;
    unsigned type, race;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_transport;
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    /* After Create, which applies the LAN name box (left from an earlier test's screen) to `name`. */
    snprintf(test_player_name, sizeof(test_player_name), "host");
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_lan_start");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    test_start_slot(1, &type, &race);
    T_EQ(type, LOBBY_SLOT_OPEN);
    own = UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot0"), "NameMenu");
    other = UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot1"), "NameMenu");
    T_NOT_NULL(own);
    T_NOT_NULL(other);
    T_STREQ(test_slot_popup_text("CreateGamePlayerSlot0", "NameMenu"), "host");
    T_ASSERT(own->disabled);
    T_STREQ(test_slot_popup_text("CreateGamePlayerSlot1", "NameMenu"), "Fixture Open");
    T_ASSERT(!other->disabled);
    T_STREQ(test_slot_popup_text("CreateGamePlayerSlot1", "RaceMenu"), "Fixture Random");
    T_ASSERT(!GameSetup_StartGame());
    /* A lobby echo names the recipient's own slot. */
    GameSetup_UpdateLobbySetup(&echo);
    T_ASSERT(!own->disabled);
    T_ASSERT(other->disabled);
    T_STREQ(test_slot_popup_text("CreateGamePlayerSlot1", "NameMenu"), "guest");
    snprintf(test_player_name, sizeof(test_player_name), "Player");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

static bool test_slot_row_hidden(uint32_t row) {
    char name[32];
    frameDef_t const *frame;

    snprintf(name, sizeof(name), "CreateGamePlayerSlot%u", (unsigned)row);
    frame = UI_FindFrame(name);
    T_NOT_NULL(frame);
    return !frame || frame->hidden;
}

/* A press and release on a frame at a point, as the mouse delivers them. */
static void test_press_frame_at(frameDef_t *frame, float x, float y) {
    T_NOT_NULL(frame);
    T_NOT_NULL(frame ? frame->event_handler : NULL);
    if (!frame || !frame->event_handler) return;
    frame->event_handler(frame, MENU_MOUSE_DOWN, x, y, 1);
    frame->event_handler(frame, MENU_MOUSE_UP, x, y, 1);
}

static cstring_t test_slot_team_title(cstring_t row) {
    frameDef_t const *title = UI_FindChildFrame(UI_FindChildFrame(UI_FindFrame(row), "TeamButton"), "TeamButtonTitle");
    T_NOT_NULL(title);
    return title ? title->Text : "";
}

/* A map with custom forces lists its slots under each force's name (the W3I's), in the forces' order, one line each
 * at a slot row's height; the team is the force's, so the team button shows its number and cannot be stepped. A map
 * without forces is a plain list whose host steps a slot's team. Neither outgrows the container: no scrollbar. */
TEST(menu_fdf, lobby_lists_slots_under_their_force_names) {
    menuImport_t saved = mi;
    struct { cstring_t frame, text; } const lines[] = {
        { "CreateGameForce0", "Defenders" }, { "CreateGamePlayerSlot0", NULL }, { "CreateGamePlayerSlot1", NULL },
        { "CreateGameForce1", "Spawns" }, { "CreateGamePlayerSlot2", NULL }, { "CreateGamePlayerSlot3", NULL },
    };
    rect_t container, rect;
    frameDef_t *bar;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_transport;
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\SlotList-forces.w3m\"");
    UI_DrawFrame(UI_FindFrame("GameChatroom"));
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("TeamSetupContainer"), &container));
    FOR_LOOP(i, sizeof(lines) / sizeof(lines[0])) {
        frameDef_t const *frame = UI_FindFrame(lines[i].frame);

        T_NOT_NULL(frame);
        T_ASSERT(frame && !frame->hidden);
        T_ASSERT(UI_FrameLaidOutRect(frame, &rect));
        T_FEQ(rect.y, container.y + (float)i * 0.025f, 0.0001f);
        T_FEQ(rect.x, container.x, 0.0001f);
        if (lines[i].text) T_STREQ(frame ? frame->Text : "", lines[i].text);
    }
    T_STREQ(test_slot_team_title("CreateGamePlayerSlot1"), "Fixture Team 1");
    T_STREQ(test_slot_team_title("CreateGamePlayerSlot2"), "Fixture Team 2");
    T_STREQ(test_slot_popup_text("CreateGamePlayerSlot2", "NameMenu"), "Fixture Computer (Normal)");
    T_ASSERT(UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot2"), "TeamButton")->disabled);
    GameSetup_SetSlotTeam(2, 0);
    T_STREQ(test_slot_team_title("CreateGamePlayerSlot2"), "Fixture Team 2");
    bar = UI_FindFrame("TeamSetupScrollBar");
    T_NOT_NULL(bar);
    T_FEQ(bar ? bar->Slider.MaxValue : -1.0f, 0.0f, 0.0001f);

    /* No custom forces: the two slots start the list, no name shows, and the host puts slot 1 on the other team. */
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\SlotList-plain.w3m\"");
    UI_DrawFrame(UI_FindFrame("GameChatroom"));
    T_ASSERT(UI_FindFrame("CreateGameForce0")->hidden && UI_FindFrame("CreateGameForce1")->hidden);
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("CreateGamePlayerSlot0"), &rect));
    T_FEQ(rect.y, container.y, 0.0001f);
    T_ASSERT(test_slot_row_hidden(2));
    T_ASSERT(!UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot1"), "TeamButton")->disabled);
    T_STREQ(test_slot_team_title("CreateGamePlayerSlot1"), "Fixture Team 2");
    GameSetup_SetSlotTeam(1, 0);
    T_STREQ(test_slot_team_title("CreateGamePlayerSlot1"), "Fixture Team 1");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* A 1.29 map's 24 players need more lines than TeamSetupContainer holds (15 of PlayerSlot's 0.025 in its 0.39):
 * TeamSetup.fdf's scrollbar shows at the container's right edge and its buttons and thumb move the list, the wheel
 * over the list scrolls it a line at a time, the first shown line sits at the container's top, and a computer's colour
 * steps through all 24 player colours (TeamColor00-23) before it wraps. */
TEST(menu_fdf, lan_lobby_scrolls_24_slots_and_cycles_24_colours) {
    menuImport_t saved = mi;
    lobbyState_t echo = { .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 24 };
    rect_t container, rect, bar_rect;
    unsigned slot, visible, player, type, race, team, color;
    frameDef_t *bar, *header;
    float cx, cy, bx;

    FOR_LOOP(i, 24) {
        echo.slots[i] = MAKE(lobbySlot_t, .visible = true, .type = LOBBY_SLOT_OPEN, .map_player = i, .team = i, .color = i);
    }
    /* Slots 15 and 23 hold computers, whose colours the host steps: nobody picks for an Open slot (1.29.2, #930). */
    echo.slots[15].type = echo.slots[23].type = LOBBY_SLOT_COMPUTER;
    echo.slots[15].occupied = echo.slots[23].occupied = true;
    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_transport;
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    snprintf(test_player_name, sizeof(test_player_name), "host");
    Cmd_ExecuteString("menu_lan_start");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    GameSetup_UpdateLobbySetup(&echo);
    UI_DrawFrame(UI_FindFrame("GameChatroom"));
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("TeamSetupContainer"), &container));
    /* 25 lines: the fixture's force "Team 1" over its players 0 and 1, then the echo's 22 slots of no force. */
    header = UI_FindFrame("CreateGameForce0");
    T_NOT_NULL(header);
    T_STREQ(header ? header->Text : "", "Team 1");
    T_ASSERT(UI_FrameLaidOutRect(header, &rect));
    T_FEQ(rect.y, container.y, 0.0001f);
    T_ASSERT(!test_slot_row_hidden(0) && !test_slot_row_hidden(13));
    T_ASSERT(test_slot_row_hidden(14) && test_slot_row_hidden(23));
    /* The scrollbar hangs from the container's top right corner and stands at the top of its ten further lines. */
    bar = UI_FindFrame("TeamSetupScrollBar");
    T_NOT_NULL(bar);
    T_ASSERT(UI_FrameLaidOutRect(bar, &bar_rect));
    T_FEQ(bar_rect.x + bar_rect.w, container.x + container.w, 0.0001f);
    T_FEQ(bar_rect.y, container.y, 0.0001f);
    T_FEQ(bar_rect.h, 0.38f, 0.0001f);
    T_FEQ(bar->Slider.MaxValue, 10.0f, 0.0001f);
    T_FEQ(bar->Slider.InitialValue, 10.0f, 0.0001f);

    /* Off the list the wheel is not the lobby's; over it, it stops once the last line is shown (slots 9-23). */
    cx = container.x + container.w * 0.5f, cy = container.y + container.h * 0.5f;
    T_ASSERT(!gameSetupScreen.scroll(container.x + container.w + 0.01f, cy, -1));
    T_ASSERT(!test_slot_row_hidden(0));
    FOR_LOOP(i, 12) T_ASSERT(gameSetupScreen.scroll(cx, cy, -1));
    T_ASSERT(test_slot_row_hidden(8));
    T_ASSERT(!test_slot_row_hidden(9) && !test_slot_row_hidden(23));
    UI_DrawFrame(UI_FindFrame("GameChatroom"));
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("CreateGamePlayerSlot9"), &rect));
    T_FEQ(rect.y, container.y, 0.0001f);
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("CreateGamePlayerSlot23"), &rect));
    T_FEQ(rect.y, container.y + 14.0f * rect.h, 0.0001f);
    T_ASSERT(rect.y + rect.h <= container.y + container.h + 0.0001f);
    T_ASSERT(header->hidden);
    T_FEQ(bar->Slider.InitialValue, 0.0f, 0.0001f);
    T_ASSERT(gameSetupScreen.scroll(cx, cy, 1));
    T_ASSERT(!test_slot_row_hidden(8) && test_slot_row_hidden(23));
    T_FEQ(bar->Slider.InitialValue, 1.0f, 0.0001f);

    /* The scrollbar's bottom button steps a line down and its top button a line up (the screen follows the bar's
     * value on its next refresh); a press at either end of the track between them takes the list to that end. */
    bx = bar_rect.x + bar_rect.w * 0.5f;
    test_press_frame_at(bar, bx, bar_rect.y + bar_rect.h - 0.005f);
    gameSetupScreen.refresh(0);
    T_ASSERT(test_slot_row_hidden(8) && !test_slot_row_hidden(23));
    test_press_frame_at(bar, bx, bar_rect.y + 0.005f);
    gameSetupScreen.refresh(0);
    T_ASSERT(!test_slot_row_hidden(8) && test_slot_row_hidden(23));
    test_press_frame_at(bar, bx, bar_rect.y + 0.017f);
    gameSetupScreen.refresh(0);
    T_ASSERT(!header->hidden && !test_slot_row_hidden(0) && test_slot_row_hidden(14));
    test_press_frame_at(bar, bx, bar_rect.y + bar_rect.h - 0.017f);
    gameSetupScreen.refresh(0);
    T_ASSERT(header->hidden && test_slot_row_hidden(8) && !test_slot_row_hidden(23));

    /* Colour 15 steps on to 16 (no longer back to red), the last player colour wraps to the first. */
    captured_command[0] = '\0';
    GameSetup_CycleSlotColor(15);
    T_NOT_NULL(strstr(captured_command, "lobby_slot 15 "));
    if (strstr(captured_command, "lobby_slot 15 ")) {
        T_EQ(sscanf(strstr(captured_command, "lobby_slot 15 "), "lobby_slot %u %u %u %u %u %u %u",
                    &slot, &visible, &player, &type, &race, &team, &color), 7);
        T_EQ(color, 16);
    }
    captured_command[0] = '\0';
    GameSetup_CycleSlotColor(23);
    T_NOT_NULL(strstr(captured_command, "lobby_slot 23 "));
    if (strstr(captured_command, "lobby_slot 23 ")) {
        T_EQ(sscanf(strstr(captured_command, "lobby_slot 23 "), "lobby_slot %u %u %u %u %u %u %u",
                    &slot, &visible, &player, &type, &race, &team, &color), 7);
        T_EQ(color, 0);
    }
    snprintf(test_player_name, sizeof(test_player_name), "Player");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Lobby packets only matter on the lobby screen or in the LAN/online flow, not in the solo menus. */
TEST(menu_fdf, stale_lobby_echo_does_not_open_setup_from_solo_menu) {
    menuImport_t saved = mi;
    lobbyState_t echo = { .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 1 };
    menuExport_t api;

    test_glue_setup();
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() != NULL);
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&echo);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() != &gameSetupScreen);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* A guest that connected from the LAN browser, or at startup from the main menu, still follows the lobby. */
TEST(menu_fdf, lobby_echo_takes_a_connected_guest_to_the_setup_screen) {
    menuImport_t saved = mi;
    lobbyState_t echo = {
        .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 2,
        .slots = { { .visible = true, .type = LOBBY_SLOT_HUMAN }, { .visible = true, .type = LOBBY_SLOT_OPEN, .map_player = 1 } },
    };
    menuExport_t api;

    FOR_LOOP(from_browser, 2) {
        test_glue_setup();
        mi.Cvar_Set = test_cvar_set;
        mi.Cvar_String = test_cvar_string;
        mi.LAN_RefreshServers = test_lan_refresh;
        mi.LAN_NumServers = test_lan_count;
        mi.LAN_Server = test_lan_server;
        mi.LAN_ConnectServer = test_lan_connect;
        snprintf(test_connect_target, sizeof(test_connect_target), "192.0.2.1");
        Cmd_ExecuteString("menu_main");
        test_glue_tick(667);
        test_glue_tick(1000);
        T_NOT_NULL(UI_GetCurrentScreen());
        if (from_browser) {
            Cmd_ExecuteString("menu_joinserver");
            test_glue_tick(1000);
            T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
        } else {
            T_ASSERT(UI_GetCurrentScreen() != &lanJoinScreen);
        }
        api = M_GetAPI(mi);
        api.UpdateLobbySetup(&echo);
        test_glue_tick(667);
        test_glue_tick(1000);
        T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
        Cmd_ExecuteString("menu_ingame");
        mi = saved;
    }
}

/* The host's own lobby screen keeps applying echoes. */
TEST(menu_fdf, lobby_echo_is_applied_on_the_host_lobby_screen) {
    menuImport_t saved = mi;
    lobbyState_t echo = {
        .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 2,
        .slots = {
            { .visible = true, .type = LOBBY_SLOT_HUMAN, .map_player = 0 },
            { .visible = true, .type = LOBBY_SLOT_COMPUTER, .map_player = 1 },
        },
    };
    menuExport_t api;
    unsigned slot, visible, player, type;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_transport;
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_start");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&echo);
    captured_command[0] = '\0';
    T_ASSERT(GameSetup_StartGame());
    T_ASSERT(strstr(captured_command, "lobby_slot 1 ") != NULL);
    T_EQ(sscanf(strstr(captured_command, "lobby_slot 1 "), "lobby_slot %u %u %u %u", &slot, &visible, &player, &type), 4);
    T_EQ(type, LOBBY_SLOT_COMPUTER); /* the map itself would have left it Open */
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

static void test_noop_action(void) {
}

/* While a screen transition is pending, the solo entry is refused and leaves everything as it was. */
TEST(menu_fdf, skirmish_entry_is_refused_while_a_transition_is_pending) {
    menuImport_t saved = mi;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_folders;
    mi.Cvar_Set = test_cvar_set;
    mi.Cvar_String = test_cvar_string;
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    snprintf(test_connect_target, sizeof(test_connect_target), "192.0.2.1");
    M_TransitionToAction(test_noop_action);
    Cmd_ExecuteString("menu_single_player_skirmish");
    T_STREQ(test_connect_target, "192.0.2.1");
    T_ASSERT(!LAN_IsSinglePlayerCreate());
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_EQ(test_connect_target[0], '\0');
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* No lobby is created for a map that cannot be read: Start refuses and sends nothing. */
TEST(menu_fdf, skirmish_start_refuses_an_unreadable_map) {
    menuImport_t saved = mi;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_folders;
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Alpha.w3m"); /* the fixture has no map data behind it */
    captured_command[0] = '\0';
    T_ASSERT(!GameSetup_StartGame());
    T_NULL(strstr(captured_command, "lobby_"));
    T_NULL(strstr(captured_command, "map "));
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* A guest backing out of the join or of the lobby is no longer a guest for late lobby packets. */
TEST(menu_fdf, guest_leaving_ignores_late_lobby_packets) {
    menuImport_t saved = mi;
    lobbyState_t echo = {
        .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 2,
        .slots = { { .visible = true, .type = LOBBY_SLOT_HUMAN }, { .visible = true, .type = LOBBY_SLOT_OPEN, .map_player = 1 } },
    };
    menuExport_t api;

    /* 0: leaving the browser for the main menu, 1: leaving the lobby for the main menu,
     * 2: leaving the lobby for the LAN list, where the packet is still addressed to the old lobby. */
    FOR_LOOP(variant, 3) {
        bool const from_setup = variant > 0;

        test_glue_setup();
        mi.Cvar_Set = test_cvar_set;
        mi.Cvar_String = test_cvar_string;
        mi.LAN_RefreshServers = test_lan_refresh;
        mi.LAN_NumServers = test_lan_count;
        mi.LAN_Server = test_lan_server;
        mi.LAN_ConnectServer = test_lan_connect;
        Cmd_ExecuteString("menu_joinserver");
        test_glue_tick(1000);
        T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
        snprintf(test_connect_target, sizeof(test_connect_target), "192.0.2.1"); /* the join was started */
        api = M_GetAPI(mi);
        if (from_setup) {
            api.UpdateLobbySetup(&echo);
            test_glue_tick(667);
            test_glue_tick(1000);
            T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
        }
        Cmd_ExecuteString(variant == 2 ? "menu_joinserver" : "menu_main");
        test_glue_tick(667);
        test_glue_tick(1000);
        T_EQ(test_connect_target[0], '\0');
        api.UpdateLobbySetup(&echo);
        test_glue_tick(667);
        test_glue_tick(1000);
        T_ASSERT(UI_GetCurrentScreen() != &gameSetupScreen);
        Cmd_ExecuteString("menu_ingame");
        mi = saved;
    }
}

TEST(menu_fdf, explicit_host_lobby_opens_setup_from_main_menu) {
    menuImport_t saved = mi;
    /* The host and a computer on another team: Start needs an opponent (NEED_MORE_THAN_ONE). */
    lobbyState_t echo = { .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 2,
        .slots = { { .visible = true, .occupied = true, .type = LOBBY_SLOT_HUMAN, .name = "host" },
                   { .visible = true, .type = LOBBY_SLOT_COMPUTER, .map_player = 1, .team = 1, .color = 1 } } };

    test_glue_setup();
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_main");
    test_glue_tick(667);
    test_glue_tick(1000);
    menuExport_t api = M_GetAPI(mi);
    api.UpdateLobbySetup(&echo);
    T_ASSERT(UI_GetCurrentScreen() != &gameSetupScreen);

    Cmd_ExecuteString("menu_host_lobby");
    api.UpdateLobbySetup(&echo);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    captured_command[0] = '\0';
    T_ASSERT(GameSetup_StartGame());
    /* A LAN host's Start asks its server for the countdown; the server queues the map command after it. */
    T_NOT_NULL(strstr(captured_command, "lobby_countdown\n"));
    T_NULL(strstr(captured_command, "map \""));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_fdf, guest_echo_does_not_override_pending_lan_exit) {
    menuImport_t saved = mi;
    lobbyState_t echo = { .active = true, .map_path = "Maps\\Transport.w3m" };

    test_glue_setup();
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_joinserver");
    test_glue_tick(1000);
    snprintf(test_connect_target, sizeof(test_connect_target), "192.0.2.1");
    menuExport_t api = M_GetAPI(mi);
    api.UpdateLobbySetup(&echo);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);

    Cmd_ExecuteString("menu_multiplayer");
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    api.UpdateLobbySetup(&echo);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    T_EQ(test_connect_target[0], '\0');
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* A LAN guest's Cancel and Escape end its session ("disconnect") and return to the game list, as in the original. They
 * used to open the create screen (Cancel) or the list (Escape) and stay connected, so the host kept the guest's slot. */
TEST(menu_fdf, lan_guest_lobby_exits_disconnect_and_open_the_game_list) {
    menuImport_t saved = mi;
    lobbyState_t echo = { .active = true, .map_path = "Maps\\Transport.w3m" };
    frameDef_t *cancel, *join;
    rect_t rect;

    FOR_LOOP(escape, 2) {
        test_glue_setup();
        mi.Cvar_Set = test_cvar_set;
        Cmd_ExecuteString("menu_joinserver");
        test_glue_tick(1000);
        snprintf(test_connect_target, sizeof(test_connect_target), "192.0.2.1");
        menuExport_t api = M_GetAPI(mi);
        api.UpdateLobbySetup(&echo);
        test_glue_tick(667);
        test_glue_tick(1000);
        T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
        cancel = UI_FindChildFrame(UI_FindFrame("GameChatroom"), "CancelButton");
        T_NOT_NULL(cancel);
        T_STREQ(cancel->OnClick, "menu_lobby_leave");
        captured_command[0] = '\0';
        if (escape) {
            api.KeyEvent(27, 0, true, M_Time());
            T_STREQ(captured_command, "menu_lobby_leave\n");
        }
        Cmd_ExecuteString("menu_lobby_leave");
        T_STREQ(captured_command, "disconnect\n");
        test_glue_tick(667);
        test_glue_tick(1000);
        T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
        join = UI_FindFrame("JoinButton");
        T_NOT_NULL(join);
        T_ASSERT(UI_FrameLaidOutRect(join, &rect)); /* the game list, not the create screen */
        T_EQ(test_connect_target[0], '\0');
        Cmd_ExecuteString("menu_ingame");
        mi = saved;
    }
}

/* Opens the lobby screen as the LAN host (no connect target) or as a guest of 192.0.2.1, as the lobby echo does. */
static menuExport_t test_open_lan_lobby(bool guest) {
    lobbyState_t echo = { .active = true, .map_path = "Maps\\Transport.w3m" };
    menuExport_t api;

    test_glue_setup();
    mi.Cvar_Set = test_cvar_set;
    if (guest) {
        Cmd_ExecuteString("menu_joinserver");
        test_glue_tick(1000);
        snprintf(test_connect_target, sizeof(test_connect_target), "192.0.2.1");
    } else {
        Cmd_ExecuteString("menu_host_lobby");
    }
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&echo);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    return api;
}

/* The frame named name inside root was drawn in the last frame. */
static bool test_frame_drawn(cstring_t root, cstring_t name) {
    rect_t rect;
    frameDef_t const *frame = UI_FindChildFrame(UI_FindFrame(root), name);
    return frame && UI_FrameLaidOutRect(frame, &rect);
}

/* A LAN host's Cancel and Escape end its game, as the original cancels a game its creator leaves: leaving the lobby
 * screen runs "disconnect", which ends the host's server (process_client_session.host_lobby_leave_unlists_the_game),
 * and they land where they always led, Cancel on the create screen and Escape on the game list. Neither ended anything
 * before: the game stayed listed with nobody hosting it. */
TEST(menu_fdf, lan_host_lobby_exits_end_the_game_and_keep_their_destinations) {
    menuImport_t saved = mi;
    char result[256];

    FOR_LOOP(escape, 2) {
        menuExport_t api = test_open_lan_lobby(false);
        captured_command[0] = '\0';
        if (escape)
            api.KeyEvent(27, 0, true, M_Time());
        else
            T_ASSERT(UI_ClickFrame("CancelButton", 1, result, sizeof(result)));
        T_STREQ(captured_command, escape ? "menu_multiplayer\n" : "menu_startserver");
        Cmd_ExecuteString(escape ? "menu_multiplayer" : "menu_startserver");
        T_STREQ(captured_command, "disconnect\n");
        test_glue_tick(667);
        test_glue_tick(1000);
        T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
        T_EQ(test_frame_drawn("LocalMultiplayerJoin", "JoinButton"), (bool)escape);
        T_EQ(test_frame_drawn("LocalMultiplayerCreate", "PlayButton"), !escape);
        Cmd_ExecuteString("menu_ingame");
        mi = saved;
    }
}

/* Every route off a LAN lobby screen ends its session, a menu command typed into the console too: the host's server
 * must not outlive its lobby, and a guest must not keep its slot. The single-player custom game has no session before
 * Start and the Internet room is left through Online_Leave, so their exits run no "disconnect". */
TEST(menu_fdf, only_a_lan_lobby_ends_its_session_when_left) {
    menuImport_t saved = mi;

    FOR_LOOP(guest, 2) {
        test_open_lan_lobby(guest);
        captured_command[0] = '\0';
        Cmd_ExecuteString("menu_main");
        T_STREQ(captured_command, "disconnect\n");
        test_glue_tick(667);
        test_glue_tick(1000);
        T_ASSERT(UI_GetCurrentScreen() == &mainMenuScreen);
        Cmd_ExecuteString("menu_ingame");
        mi = saved;
    }
    FOR_LOOP(escape, 2) { /* the Internet host's Cancel (menu_startserver) and Escape (menu_online) */
        test_open_lan_lobby(false);
        test_online_mode = true;
        captured_command[0] = '\0';
        Cmd_ExecuteString(escape ? "menu_online" : "menu_startserver");
        T_ASSERT(!strstr(captured_command, "disconnect"));
        Cmd_ExecuteString("menu_ingame");
        mi = saved;
    }
    test_glue_setup();
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    captured_command[0] = '\0';
    M_GetAPI(mi).KeyEvent(27, 0, true, M_Time());
    T_STREQ(captured_command, "menu_game\n");
    Cmd_ExecuteString("menu_game");
    T_ASSERT(!strstr(captured_command, "disconnect"));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Without the Internet service the room shows its status over the game list and disables Create Game. It used to do
 * that on the LAN list's own frames, which kept both: one visit to Battle.net showed its error on the LAN list and
 * left Create Game dead until a restart. The room now has frames of its own (OnlineBrowser, a clone). */
TEST(menu_fdf, lan_list_keeps_its_label_and_create_after_the_internet_room) {
    menuImport_t saved = mi;
    frameDef_t *online, *lan;

    test_glue_setup();
    mi.Cvar_Set = test_cvar_set;
    mi.Online_Status = NULL, mi.Online_Ready = NULL; /* no service */
    Cmd_ExecuteString("menu_online");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &onlineBrowserScreen);
    online = UI_FindFrame("OnlineBrowser");
    T_NOT_NULL(online);
    if (!online) { mi = saved; return; }
    T_STREQ(UI_FindChildFrame(online, "GameListLabel")->Text, "Internet play is not available.");
    T_ASSERT(UI_FindChildFrame(online, "CreateButton")->disabled);

    Cmd_ExecuteString("menu_multiplayer");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    lan = UI_FindFrame("LocalMultiplayerJoin");
    T_ASSERT(lan && lan != online);
    if (!lan) { mi = saved; return; }
    T_STREQ(UI_FindChildFrame(lan, "GameListLabel")->Text, UI_GetString("COLON_GAMES"));
    T_ASSERT(!UI_FindChildFrame(lan, "CreateButton")->disabled);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

static struct {
    menuLanGame_t games[4];
    uint32_t count;
    uint32_t refreshes;
    uint32_t drop_on_refresh;
    bool drop_all_after;
} test_lan_live;

static void test_lan_live_refresh(void) {
    test_lan_live.refreshes++;
    if (test_lan_live.drop_on_refresh && test_lan_live.refreshes >= test_lan_live.drop_on_refresh && test_lan_live.count > 1) {
        test_lan_live.games[0] = test_lan_live.games[1];
        test_lan_live.count = 1;
    }
    if (test_lan_live.drop_all_after && test_lan_live.refreshes >= test_lan_live.drop_on_refresh + 1)
        test_lan_live.count = 0;
}
static uint32_t test_lan_live_count(void) { return test_lan_live.count; }
static bool test_lan_live_server(uint32_t index, menuLanGame_t *out) {
    if (index >= test_lan_live.count) return false;
    *out = test_lan_live.games[index];
    return true;
}

/* An open LAN game list re-queries on a fixed interval, preserves the selected game by address when another game
 * drops, and empties when the last host cancels without reopening the list (issue #307). */
TEST(menu_fdf, lan_browser_refreshes_periodically_keeps_selection_and_drops_cancelled_game) {
    menuImport_t saved = mi;
    frameDef_t *creator;
    frameDef_t *join;

    test_glue_setup();
    mi.Cvar_Set = test_cvar_set;
    mi.LAN_RefreshServers = test_lan_live_refresh;
    mi.LAN_NumServers = test_lan_live_count;
    mi.LAN_Server = test_lan_live_server;
    mi.LAN_ConnectServer = test_lan_connect;
    menu_test_connected = UINT32_MAX;
    test_lan_live = (typeof(test_lan_live)){
        .games = {
            { .address = "192.0.2.10:27910", .hostname = "Alpha", .mapname = "Maps\\Melee\\TwinRivers.w3m", .maxPlayers = 2 },
            { .address = "192.0.2.20:27910", .hostname = "Beta", .mapname = "Maps\\Melee\\TwinRivers.w3m", .maxPlayers = 4 },
        },
        .count = 2,
    };

    M_Init();
    test_skip_menu_transitions = true;
    Cmd_ExecuteString("menu_joinserver");
    test_glue_tick(500);
    uint32_t const initial = test_lan_live.refreshes;
    T_ASSERT(initial >= 1u);
    test_lan_live.drop_on_refresh = initial + 1;
    Cmd_ExecuteString("menu_lan_select 1"); /* select Beta */
    creator = UI_FindFrame("GameCreatorValue");
    join = UI_FindFrame("JoinButton");
    T_NOT_NULL(creator);
    T_NOT_NULL(join);
    if (creator) T_STREQ(creator->Text, "Beta");

    /* Stay on the open LAN list: periodic refresh fires without reopening, Alpha drops, Beta stays selected. */
    FOR_LOOP(i, 4) test_glue_tick(600);
    T_ASSERT(test_lan_live.refreshes >= initial + 1u);
    if (creator) T_STREQ(creator->Text, "Beta");
    Cmd_ExecuteString("menu_lan_join");
    T_EQ(menu_test_connected, 0u); /* Beta shifted to slot 0 and stayed selected */

    /* Beta cancels too. Retail still accepts a click on Join, but cannot connect to the departed host. */
    test_lan_live.drop_all_after = true;
    FOR_LOOP(i, 4) test_glue_tick(600);
    T_ASSERT(test_lan_live.refreshes >= initial + 2u);
    T_EQ(test_lan_live.count, 0u);
    if (join) T_ASSERT(!(join->ui_flags & UIFLAG_DISABLED));
    menu_test_connected = UINT32_MAX;
    Cmd_ExecuteString("menu_lan_join");
    T_EQ(menu_test_connected, UINT32_MAX);
    T_ASSERT(!UI_FindFrame("DialogWar3")->hidden);

    M_Shutdown();
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* A LAN guest whose lobby closes under it (the host left, or can no longer be reached: the client runs
 * menu_disconnected) is dropped to the game list, as the original drops a leaving host's guests, with a box that says
 * so; it blocks the list until OK shows the list afresh. It used to land on the main menu. A host still gets the main
 * menu's box. */
TEST(menu_fdf, lan_guest_whose_lobby_closed_lands_on_the_game_list) {
    menuImport_t saved = mi;
    frameDef_t *modal, *dialog;
    char result[256];

    test_open_lan_lobby(true);
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_disconnected");
    T_STREQ(captured_command, "disconnect\n"); /* already disconnected: the client ignores it */
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    T_ASSERT(test_frame_drawn("LocalMultiplayerJoin", "JoinButton"));
    T_EQ(test_connect_target[0], '\0');
    modal = UI_FindFrame("LanLobbyClosedModal");
    dialog = UI_FindFrame("DialogWar3");
    T_ASSERT(modal && !modal->hidden && dialog && !dialog->hidden && dialog->Parent == modal);
    if (!modal || !dialog) { mi = saved; return; }
    T_STREQ(UI_FindChildFrame(dialog, "DialogText")->Text,
            "You were removed from the game, the game creator canceled it, or the connection was lost.");
    T_ASSERT(test_frame_drawn("DialogWar3", "DialogText"));
    T_ASSERT(!UI_ClickFrame("CancelButton", 1, result, sizeof(result))); /* the box is modal */
    captured_command[0] = '\0';
    T_ASSERT(UI_ClickFrame("DialogButtonOK", 1, result, sizeof(result)));
    T_STREQ(captured_command, "menu_multiplayer");
    Cmd_ExecuteString(captured_command);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    T_ASSERT(modal->hidden);
    T_ASSERT(UI_ClickFrame("CancelButton", 1, result, sizeof(result))); /* the list takes clicks again */
    T_STREQ(captured_command, "menu_main");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;

    test_open_lan_lobby(false);
    Cmd_ExecuteString("menu_disconnected");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &mainMenuScreen);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Entries with identical kind, path and name (two hosts of one map) at different rows are not a double click. */
TEST(menu_fdf, map_list_double_click_needs_the_same_row) {
    uiMapListState_t list;

    memset(&list, 0, sizeof(list));
    list.count = 2;
    FOR_LOOP(i, 2) {
        list.items[i].kind = UI_MAP_ITEM_MAP;
        snprintf(list.items[i].name, sizeof(list.items[i].name), "Player");
        snprintf(list.items[i].path, sizeof(list.items[i].path), "Maps\\Alpha.w3m");
    }
    T_ASSERT(!UI_MapListIsDoubleClick(&list, 0, 1000));
    T_ASSERT(!UI_MapListIsDoubleClick(&list, 1, 1100));
}

/* Opening a folder and coming back rebuilds the very same entry at the very same row: still not a double click. */
TEST(menu_fdf, map_list_double_click_breaks_when_folders_are_opened) {
    menuImport_t saved = mi;
    uiMapListState_t *list;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_folders;
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    list = LAN_MapListState();
    Cmd_ExecuteString("menu_lan_select 0"); /* the Download folder */
    T_ASSERT(!UI_MapListIsDoubleClick(list, 0, 1000));
    LAN_OpenSelectedFolder();               /* into Download, "[..]" selected */
    LAN_OpenSelectedFolder();               /* back to the root with Download selected */
    T_ASSERT(!UI_MapListIsDoubleClick(list, 0, 1200));
    T_ASSERT(UI_MapListIsDoubleClick(list, 0, 1300));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* A double click needs the same entry twice within the window; a rebuilt view reusing the row does not count. */
TEST(menu_fdf, map_list_double_click_matches_the_entry) {
    uiMapListState_t list;
    uiMapListState_t other;

    memset(&list, 0, sizeof(list));
    list.count = 2;
    list.items[0].kind = UI_MAP_ITEM_FOLDER;
    snprintf(list.items[0].name, sizeof(list.items[0].name), "Download");
    snprintf(list.items[0].path, sizeof(list.items[0].path), "Maps\\Download");
    list.items[1].kind = UI_MAP_ITEM_MAP;
    snprintf(list.items[1].name, sizeof(list.items[1].name), "Alpha");
    snprintf(list.items[1].path, sizeof(list.items[1].path), "Maps\\Alpha.w3m");
    other = list;

    T_ASSERT(!UI_MapListIsDoubleClick(&list, 0, 1000));
    T_ASSERT(UI_MapListIsDoubleClick(&list, 0, 1300));
    T_ASSERT(!UI_MapListIsDoubleClick(&list, 0, 1400)); /* a third click starts a new pair */
    T_ASSERT(!UI_MapListIsDoubleClick(&list, 0, 2000)); /* the window has passed */
    T_ASSERT(!UI_MapListIsDoubleClick(&list, 1, 2100)); /* another row */
    T_ASSERT(!UI_MapListIsDoubleClick(&list, 0, 2200));
    list.items[0] = list.items[1]; /* the folder opened and a map took its row */
    T_ASSERT(!UI_MapListIsDoubleClick(&list, 0, 2300));
    T_ASSERT(!UI_MapListIsDoubleClick(&other, 0, 2400)); /* another list */
    other.generation++;                                  /* the same entry, but the view was rebuilt */
    T_ASSERT(!UI_MapListIsDoubleClick(&other, 0, 2450));
    T_ASSERT(UI_MapListIsDoubleClick(&other, 0, 2500));
}

/* Start creates the lobby first, then configures it, then starts the map. A stale connect target is dropped. */
TEST(menu_fdf, skirmish_start_creates_lobby_in_order) {
    menuImport_t saved = mi;
    char const *lobby, *config, *map;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_transport;
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    captured_cvar_name[0] = captured_cvar_value[0] = '\0';
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_STREQ(captured_cvar_name, "connect");
    T_STREQ(captured_cvar_value, "");
    T_NULL(strstr(captured_command, "lobby_"));
    Cmd_ExecuteString("menu_lan_select 0");
    Cmd_ExecuteString("menu_lan_select 0"); /* the same row again changes nothing */
    T_NULL(strstr(captured_command, "lobby_"));
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_start");
    lobby = strstr(captured_command, "lobby_start_local \"Maps\\\\Transport.w3m\"");
    config = strstr(captured_command, "lobby_config ");
    map = strstr(captured_command, "map \"Maps\\\\Transport.w3m\"");
    T_NOT_NULL(lobby);
    T_NOT_NULL(config);
    T_NOT_NULL(map);
    T_ASSERT(lobby < config && config < map);
    T_NULL(UI_GetCurrentScreen());
    lobbyState_t echo = { .active = true, .map_path = "Maps\\Transport.w3m" };
    menuExport_t api = M_GetAPI(mi);
    api.UpdateLobbySetup(&echo);
    T_NULL(UI_GetCurrentScreen());
    mi = saved;
}

/* The LAN create list reopens where it was left, Return on a map goes on to the lobby and Escape goes back. */
TEST(menu_fdf, lan_create_list_remembers_folder_and_map) {
    menuImport_t saved = mi;

    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list_folders;
    mi.Cvar_Set = test_cvar_set;
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Alpha.w3m");
    Cmd_ExecuteString("menu_lan_select 0");
    Cmd_ExecuteString("menu_lan_open"); /* Download */
    Cmd_ExecuteString("menu_lan_select 2"); /* row 1 is the Deep folder */
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Download\\Inner.w3m");
    Cmd_ExecuteString("menu_main");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Download\\Inner.w3m");
    captured_command[0] = '\0';
    T_ASSERT(LAN_MapListKeyEvent(13));
    T_ASSERT(strstr(captured_command, "menu_lan_start") != NULL);
    captured_command[0] = '\0';
    lanJoinScreen.key_event(27, true);
    T_ASSERT(strstr(captured_command, "menu_multiplayer") != NULL);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Native preview placement must fit the entire authored border above the compact metadata rows. The full pane
 * follows retail 1.29.2's Custom Game capture (issue #42): authored preview, rows spanning both pane edges. */
TEST(menu_fdf, map_preview_fits_compact_and_full_panes) {
    menuImport_t saved = mi;
    test_glue_setup();
    T_ASSERT(UI_EnsureFDF("UI\\FrameDef\\Glue\\MapInfoPane.fdf"));
    frameDef_t *source = UI_FindFrame("MapInfoPane");
    T_NOT_NULL(source);
    float const authored = UI_FindChildFrame(source, "MinimapImage")->Width;
    frameDef_t *root = UI_CloneFrameTree(source, NULL);
    frameDef_t *preview = UI_FindChildFrame(root, "MinimapImage");
    frameDef_t *border = UI_FindChildFrame(root, "MinimapImageBackdrop");
    frameDef_t *label = UI_FindChildFrame(root, "SuggestedPlayersLabel");
    frameDef_t *value = UI_FindChildFrame(root, "SuggestedPlayersValue");
    frameDef_t *desc = UI_FindChildFrame(root, "MapDescValue");
    frameDef_t *name = UI_FindChildFrame(root, "MapNameValue");
    /* Game Setup lays the pane out at the lobby's compact height first, then at the custom-game height. */
    UI_SetSize(root, 0.234375f, 0.223125f);
    UI_LayoutMapInfoPane(root);
    float bottom = -preview->Points.y[FPP_MIN].offset + (preview->Height + border->Height) * 0.5f;
    T_ASSERT(bottom <= -label->Points.y[FPP_MIN].offset);
    T_FEQ(preview->Width / preview->Height, 1.0f, 0.0001f);
    float const compact = preview->Width;
    UI_LayoutMapInfoPane(root);
    T_FEQ(preview->Width, compact, 0.0001f);
    T_ASSERT(compact < authored);
    T_ASSERT(desc->hidden);
    UI_SetSize(root, 0.234375f, 0.2875f);
    UI_LayoutMapInfoPane(root);
    T_FEQ(preview->Width, authored, 0.0001f);
    /* Measured on retail's Custom Game capture from (2)BootyBay's war3map.mmp gold mines: 0.03125 drew it 3.5 px high. */
    T_FEQ(-preview->Points.y[FPP_MIN].offset, 0.0327f, 0.0001f);
    T_FEQ(-label->Points.y[FPP_MIN].offset, 0.174f, 0.0001f);
    /* The description label is as tall as its font, as retail sizes a lone line, so the text starts 0.002 below it. */
    T_FEQ(UI_FindChildFrame(root, "MapDescLabel")->Height, UI_FindChildFrame(root, "MapDescLabel")->Font.Size, 0.0001f);
    /* Labels and values reach both pane edges; the description fills the pane below its label. */
    T_ASSERT(label->Points.x[FPP_MIN].used && label->Points.x[FPP_MAX].used);
    T_ASSERT(label->Points.x[FPP_MIN].relativeTo == root && label->Points.x[FPP_MAX].relativeTo == root);
    T_FEQ(label->Points.x[FPP_MIN].offset + label->Points.x[FPP_MAX].offset, 0.0f, 0.0001f);
    T_ASSERT(value->Points.x[FPP_MAX].used && value->Points.x[FPP_MAX].relativeTo == label);
    T_ASSERT(!desc->hidden);
    /* Menu text wraps at an explicit width only: an anchored right edge left the description one clipped line. */
    T_FEQ(desc->Width, 0.234375f, 0.0001f);
    T_ASSERT(desc->Points.x[FPP_MIN].relativeTo == root && desc->Points.y[FPP_MAX].relativeTo == root);
    T_FEQ(desc->Points.x[FPP_MIN].offset, 0.0f, 0.0001f);
    /* The name is centred on the pane, sized to its text, with the player icon hanging off its left. */
    T_ASSERT(name->Points.x[FPP_MID].used && name->Points.x[FPP_MID].relativeTo == root);
    T_FEQ(name->Width, 0.0f, 0.0001f);
    T_ASSERT(UI_FindChildFrame(root, "MaxPlayersIcon")->Points.x[FPP_MAX].relativeTo == name);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

static uint8_t *test_w3i_maps[2]; /* [1] carries a strong-signature footer of noise, until the test signs it */
static int test_w3i_map_sizes[2];
static int64_t test_w3i_map_time; /* Maps\Alpha.w3m's modification time, as the engine reports it */

/* Two map archives, each with a minimal format-18 war3map.w3i (name, description, suggested players, a 96x96 playable
 * area): [0] "Unsigned", and [1] "Sealed", which ends in a 260-byte strong-signature footer as every map Blizzard
 * shipped does, here 'NGIS' and noise: a forged signature. */
static void test_build_w3i_maps(void) {
    static char const *const names[] = { "Unsigned", "Sealed" };
    cstring_t const path = Test_TempPath("w3i-map.w3m");

    FOR_LOOP(i, 2) {
        uint8_t w3i[256] = { 18 }, *p = w3i + 12;
        handle_t archive = NULL;
        FILE *file;
        long size;
        p += sprintf((char *)p, "%s", names[i]) + 2; /* the name, then an empty author */
        p += sprintf((char *)p, "%s", "Pirates once anchored here.") + 1;
        p += sprintf((char *)p, "%s", "1v1") + 1 + sizeof(mapCameraBounds_t);
        memcpy(p, &(size2_t){ 96, 96 }, sizeof(size2_t));
        p[sizeof(size2_t) + 4] = 'L';
        T_ASSERT(SFileCreateArchive(path, 0, 8, &archive));
        T_ASSERT(SFileAddFileFromBuffer(archive, "war3map.w3i", w3i, sizeof(w3i)));
        T_ASSERT(SFileCloseArchive(archive));
        file = fopen(path, "rb");
        T_NOT_NULL(file);
        T_EQ(fseek(file, 0, SEEK_END), 0);
        size = ftell(file);
        rewind(file);
        free(test_w3i_maps[i]);
        test_w3i_maps[i] = calloc(1, (size_t)size + 260);
        T_EQ(fread(test_w3i_maps[i], 1, (size_t)size, file), (size_t)size);
        fclose(file);
        test_w3i_map_sizes[i] = (int)size + (i ? 260 : 0);
        if (i)
            memcpy(test_w3i_maps[i] + size, "NGIS", 4), memset(test_w3i_maps[i] + size + 4, 0x5a, 256);
    }
}

static bool test_w3i_map_file_time(cstring_t name, int64_t *mtime) {
    *mtime = test_w3i_map_time;
    return !strcmp(name, "Maps\\Alpha.w3m");
}

/* Maps\Alpha.w3m is the signed copy and Maps\Zeta.w3m the unsigned one; everything else comes from tests.mpq. */
static int test_w3i_map_read(cstring_t name, void **buf) {
    int const i = !strcmp(name, "Maps\\Alpha.w3m") ? 1 : !strcmp(name, "Maps\\Zeta.w3m") ? 0 : -1;
    if (i < 0)
        return test_fs_read_file(name, buf);
    *buf = malloc((size_t)test_w3i_map_sizes[i]);
    memcpy(*buf, test_w3i_maps[i], (size_t)test_w3i_map_sizes[i]);
    return test_w3i_map_sizes[i];
}

/* Retail 1.29.2 shows the Blizzard seal (Icon-Map-Blizzard.blp, the logo on a scroll) right of the name of a map whose
 * strong signature verifies against Blizzard's War3 map key, and centres the player icon, name and seal as one group;
 * a map without one, or with a forged one ('NGIS' and noise), shows no seal and the icon and name are centred alone.
 * A test key stands in for Blizzard's. The answer is kept while the file's size and modification time stand: the
 * pane does not hash a map on every selection. Driven through the Custom Game screen. */
TEST(menu_fdf, map_pane_shows_the_blizzard_seal_for_signed_maps) {
    menuImport_t saved = mi;
    frameDef_t *pane, *auth, *name, *icon;

    test_glue_setup();
    UI_ClearWorldEditStrings();
    test_build_w3i_maps();
    Mpq_TestSetStrongKey(mpq_test_key_n, mpq_test_key_d);
    mi.FS_GetFileList = test_menu_map_list_folders;
    mi.FS_ReadFile = test_w3i_map_read;
    mi.FS_FileTime = test_w3i_map_file_time;
    mi.Cvar_Set = test_cvar_set;
    test_w3i_map_time = 1;
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    pane = UI_FindChildFrame(UI_FindFrame("MapInfoPaneContainer"), "MapInfoPane");
    T_NOT_NULL(pane);
    auth = UI_FindChildFrame(pane, "AuthIcon"), name = UI_FindChildFrame(pane, "MapNameValue");
    icon = UI_FindChildFrame(pane, "MaxPlayersIcon");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Alpha.w3m");
    T_STREQ(name->Text, "Sealed");
    T_ASSERT(auth->hidden); /* the forged footer */
    T_ASSERT(Mpq_TestSignStrong(test_w3i_maps[1], (uint32_t)test_w3i_map_sizes[1], "Maps\\Alpha.w3m"));
    test_w3i_map_time = 2;
    Cmd_ExecuteString("menu_lan_select 2");
    Cmd_ExecuteString("menu_lan_select 1");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Alpha.w3m");
    /* 96 x 96 = 9216 cells: the second [MapSizes] band of tests.mpq's WorldEditData.txt (up to 12800). */
    T_STREQ(UI_FindChildFrame(pane, "MapSizeValue")->Text, "Extra Small");
    T_ASSERT(!auth->hidden);
    T_STREQ(UI_TextureName(auth->Backdrop.Background), "UI\\Widgets\\Glues\\Icon-Map-Blizzard.blp");
    T_FEQ(name->Points.x[FPP_MID].offset, (icon->Width - auth->Width) * 0.5f, 0.0001f);
    Cmd_ExecuteString("menu_lan_select 2");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Zeta.w3m");
    T_ASSERT(auth->hidden);
    T_FEQ(name->Points.x[FPP_MID].offset, (icon->Width + 0.0025f) * 0.5f, 0.0001f);
    /* Forged again behind the same size and time, the kept answer stands; a new time verifies the map anew. */
    memset(test_w3i_maps[1] + test_w3i_map_sizes[1] - 256, 0x5a, 256);
    Cmd_ExecuteString("menu_lan_select 1");
    T_ASSERT(!auth->hidden);
    test_w3i_map_time = 3;
    Cmd_ExecuteString("menu_lan_select 2");
    Cmd_ExecuteString("menu_lan_select 1");
    T_ASSERT(auth->hidden);
    /* A folder row shows no map, so no seal either. */
    Cmd_ExecuteString("menu_lan_select 0");
    T_ASSERT(auth->hidden);
    Cmd_ExecuteString("menu_ingame");
    FOR_LOOP(i, 2) free(test_w3i_maps[i]), test_w3i_maps[i] = NULL;
    Mpq_TestSetStrongKey(NULL, NULL);
    mi = saved;
}

/* One map archive served as "Maps\Pictures.w3x": a format-18 war3map.w3i with `flags`, a 4-byte war3mapPreview.tga
 * unless `preview` is -1 (0 makes it empty), and the same for war3mapMap.blp with `minimap`. */
static void *test_picture_map;
static int test_picture_map_size;
static void test_build_picture_map(uint32_t flags, int preview, int minimap) {
    uint8_t w3i[128] = { 18 }, *p = w3i + 12;
    cstring_t const path = Test_TempPath("pictures.w3x");
    handle_t archive = NULL;
    FILE *file;
    p += sprintf((char *)p, "%s", "Pictures") + 2;
    p += 2 + sizeof(mapCameraBounds_t);
    memcpy(p + sizeof(size2_t), &flags, sizeof(flags));
    T_ASSERT(SFileCreateArchive(path, 0, 8, &archive));
    T_ASSERT(SFileAddFileFromBuffer(archive, "war3map.w3i", w3i, sizeof(w3i)));
    if (preview >= 0) T_ASSERT(SFileAddFileFromBuffer(archive, "war3mapPreview.tga", "TGA!", (uint32_t)preview));
    if (minimap >= 0) T_ASSERT(SFileAddFileFromBuffer(archive, "war3mapMap.blp", "BLP1", (uint32_t)minimap));
    T_ASSERT(SFileCloseArchive(archive));
    file = fopen(path, "rb");
    T_NOT_NULL(file);
    fseek(file, 0, SEEK_END);
    test_picture_map_size = (int)ftell(file);
    rewind(file);
    free(test_picture_map);
    test_picture_map = malloc((size_t)test_picture_map_size);
    T_EQ(fread(test_picture_map, 1, (size_t)test_picture_map_size, file), (size_t)test_picture_map_size);
    fclose(file);
}
static int test_picture_map_read(cstring_t name, void **buf) {
    if (strcmp(name, "Maps\\Pictures.w3x")) return test_fs_read_file(name, buf);
    *buf = malloc((size_t)test_picture_map_size);
    memcpy(*buf, test_picture_map, (size_t)test_picture_map_size);
    return test_picture_map_size;
}

/* Share the in-memory archive with the lobby screen test. */
void test_lobby_picture(bool hide) {
    test_build_picture_map(hide ? hide_minimap_in_preview_screens : 0, 4, 4);
    mi.FS_ReadFile = test_picture_map_read;
}

void test_lobby_picture_free(void) { free(test_picture_map); test_picture_map = NULL; }

/* Every map-info screen (Custom Game, LAN, map browser) shows the picture UI_FindMapPreviewTexture names. Uther Party
 * ships a zero-byte war3mapMap.blp: an empty member is no picture, so the next one is taken, and a map whose only
 * picture is empty has none. A W3I that hides the minimap in preview screens has none either; the map browser used to
 * show it, as only the Custom Game and LAN screens checked the flag. */
TEST(menu_fdf, map_preview_skips_empty_pictures_and_honours_the_hide_flag) {
    static const struct { uint32_t flags; int preview, minimap; cstring_t expect; } cases[] = {
        { 0, 4, 0, "Maps\\Pictures.w3x\\war3mapPreview.tga" },     /* Uther Party: custom preview, empty minimap */
        { 0, 0, 4, "Maps\\Pictures.w3x\\war3mapMap.blp" },         /* an empty custom preview gives way */
        { 0, -1, 4, "Maps\\Pictures.w3x\\war3mapMap.blp" },
        { 0, -1, 0, "" },                                          /* nothing but an empty minimap */
        { hide_minimap_in_preview_screens, 4, 4, "" },
    };
    menuImport_t saved = mi;
    PATHSTR preview;
    test_glue_setup();
    mi.FS_ReadFile = test_picture_map_read;
    FOR_LOOP(i, sizeof(cases) / sizeof(cases[0])) {
        test_build_picture_map(cases[i].flags, cases[i].preview, cases[i].minimap);
        T_EQ(UI_FindMapPreviewTexture("Maps\\Pictures.w3x", preview, sizeof(preview)), cases[i].expect[0] != '\0');
        T_STREQ(preview, cases[i].expect);
    }
    free(test_picture_map); test_picture_map = NULL;
    mi = saved;
}

/* Retail steps wrapped FDF text one font height per line (the German description's 0.010 font, 24 px apart at 1440);
 * the renderer's own line box is the TrueType ascent + descent, 1.215 font heights for FRIZQT__. */
TEST(menu_fdf, wrapped_text_steps_one_font_height_per_line) {
    menuImport_t saved = mi;
    test_glue_setup();
    T_ASSERT(UI_EnsureFDF("UI\\FrameDef\\Glue\\MapInfoPane.fdf"));
    frameDef_t *root = UI_CloneFrameTree(UI_FindFrame("MapInfoPane"), NULL);
    frameDef_t *desc = UI_FindChildFrame(root, "MapDescValue");
    UI_SetSize(root, 0.234375f, 0.2875f);
    UI_SetPoint(root, FRAMEPOINT_TOPLEFT, NULL, FRAMEPOINT_TOPLEFT, 0.1f, -0.05f);
    UI_LayoutMapInfoPane(root);
    UI_SetText(desc, "%s", "Pirates once anchored their ships in these quiet bays.");
    T_ASSERT(desc->Font.Size > 0.0f);
    fake_text_size = MAKE(vec2_t, 0.050f, desc->Font.Size * 1.215f);
    captured_line_height_text = desc->Text, captured_line_height = 0.0f;
    UI_DrawFrames((frameDef_t const *[]){ root }, 1);
    T_FEQ(captured_line_height * fake_text_size.y, desc->Font.Size, 0.00001f);
    captured_line_height_text = NULL;
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Retail 1.29.2 previews draw war3map.mmp's gold mines, neutral buildings and start locations on the generated
 * war3mapMap, so that image goes through the renderer's static minimap; a custom or site picture stays a texture. */
TEST(menu_fdf, map_preview_draws_generated_minimap_with_its_icons) {
    menuImport_t saved = mi;
    test_glue_setup();
    mi.GetRenderer = test_get_renderer;
    T_ASSERT(UI_EnsureFDF("UI\\FrameDef\\Glue\\MapInfoPane.fdf"));
    frameDef_t *root = UI_CloneFrameTree(UI_FindFrame("MapInfoPane"), NULL);
    frameDef_t *image = UI_FindChildFrame(root, "MinimapImage");
    UI_SetSize(root, 0.234375f, 0.2875f);
    UI_SetPoint(root, FRAMEPOINT_TOPLEFT, NULL, FRAMEPOINT_TOPLEFT, 0.1f, -0.05f);
    UI_LayoutMapInfoPane(root);

    UI_ShowMapPreview(image, "Maps\\FrozenThrone\\(2)Bootybay.w3m\\war3mapMap.blp");
    T_ASSERT(!image->hidden);
    T_ASSERT(image->ui_flags & UIFLAG_MINIMAP_PREVIEW);
    T_EQ(image->Texture.Image, 0);
    captured_minimap[0] = 0;
    UI_DrawFrames((frameDef_t const *[]){ root }, 1);
    T_STREQ(captured_minimap, "Maps\\FrozenThrone\\(2)Bootybay.w3m");
    T_FEQ(captured_minimap_rect.w, 0.13125f, 0.0001f);

    /* A custom preview replaces the minimap and draws as authored, without the flag of the previous map. */
    UI_ShowMapPreview(image, "Maps\\Custom.w3x\\war3mapPreview.tga");
    T_ASSERT(!(image->ui_flags & UIFLAG_MINIMAP_PREVIEW));
    T_ASSERT(image->Texture.Image != 0);
    captured_minimap[0] = 0;
    UI_DrawFrames((frameDef_t const *[]){ root }, 1);
    T_STREQ(captured_minimap, "");

    /* No preview, or a map whose W3I hides it: the frame is hidden and neither path draws. */
    UI_ShowMapPreview(image, "");
    T_ASSERT(image->hidden);
    T_ASSERT(!(image->ui_flags & UIFLAG_MINIMAP_PREVIEW));
    T_EQ(image->Texture.Image, 0);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_fdf, console_lan_and_lobby_commands_deliver_arguments) {
    menuImport_t saved = mi;
    test_glue_setup();
    mi.FS_GetFileList = test_menu_map_list;
    mi.Cvar_Set = test_cvar_set;
    mi.LAN_RefreshServers = test_lan_refresh;
    mi.LAN_NumServers = test_lan_count;
    mi.LAN_Server = test_lan_server;
    mi.LAN_ConnectServer = test_lan_connect;
    menu_test_refreshes = 0;
    menu_test_connected = UINT32_MAX;
    Cmd_ExecuteString("menu_joinserver");
    T_ASSERT(menu_test_refreshes > 0);
    Cmd_ExecuteString("menu_lan_select 0");
    Cmd_ExecuteString("menu_lan_join");
    T_EQ(menu_test_connected, 0);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_refresh");
    T_NULL(LAN_SelectedMapPath()); /* the root lists only folders */
    Cmd_ExecuteString("menu_lan_select 1");
    Cmd_ExecuteString("menu_lan_open"); /* Melee */
    Cmd_ExecuteString("menu_lan_select 1"); /* row 0 is "[..]" */
    T_NOT_NULL(LAN_SelectedMapPath());
    Cmd_ExecuteString("menu_lan_start");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\Melee\\TwinRivers.w3m\"");
    T_ASSERT(strstr(captured_command, "lobby_prepare \"Maps\\\\Melee\\\\TwinRivers.w3m\"") != NULL);
    lobbyState_t state = {
        .active = true, .map_path = "Maps\\Melee\\TwinRivers.w3m", .slot_count = 2,
        .slots = { { .visible = true, .type = LOBBY_SLOT_HUMAN }, { .visible = true, .type = LOBBY_SLOT_COMPUTER } },
    };
    GameSetup_UpdateLobbySetup(&state);
    /* The LAN lobby has none of Skirmish.fdf's panels: the advanced-options command leaves its map info alone. */
    Cmd_ExecuteString("menu_game_setup_advanced 1");
    T_ASSERT(UI_FindChildFrame(UI_FindFrame("Skirmish"), "MapInfoPanel")->hidden);
    T_ASSERT(UI_FindChildFrame(UI_FindFrame("Skirmish"), "AdvancedOptionsPanel")->hidden);
    T_ASSERT(!UI_FindChildFrame(UI_FindFrame("GameChatroom"), "MapInfoPaneContainer")->hidden);
    char const *commands[] = {
        "menu_game_setup_slot_type 1 1", "menu_game_setup_slot_race 0 1",
        "menu_game_setup_slot_team 0 1", "menu_game_setup_slot_color_next 0",
    };
    FOR_LOOP(i, sizeof(commands) / sizeof(commands[0])) {
        captured_command[0] = 0;
        Cmd_ExecuteString(commands[i]);
        unsigned slot, visible, player, type, race, team, color;
        T_EQ(sscanf(captured_command, "lobby_slot %u %u %u %u %u %u %u", &slot, &visible, &player, &type, &race, &team, &color), 7);
        T_EQ(slot, i == 0 ? 1u : 0u);
        if (i == 0) T_EQ(type, LOBBY_SLOT_CLOSED); /* name popup row 1: Open, Closed, Computer (Easy) ... */
        if (i == 1) T_EQ(race, 1);
        if (i == 2) T_EQ(team, 1);
        if (i == 3) T_EQ(color, 1);
    }
    Cmd_ExecuteString("menu_game_setup_chat 1 \"Host: hello  team\"");
    frameDef_t *chat = UI_FindFrame("ChatTextArea");
    T_NOT_NULL(chat);
    T_ASSERT(strstr(chat->Text, "|CFFFED312Host:|R hello  team|r") != NULL);
    Cmd_ExecuteString("menu_game_setup_chat hello everyone");
    T_ASSERT(strstr(chat->Text, "|CFF80D8FFhello everyone|r") != NULL);
    Cmd_ExecuteString("menu_game_setup_chat 0 \"123abc stays text\"");
    T_ASSERT(strstr(chat->Text, "123abc stays text") != NULL);
    /* A received line arrives as data: separators, quotes and UTF-8 are shown as typed. */
    menuExport_t chat_api = M_GetAPI(mi);
    T_NOT_NULL(chat_api.LobbyChat);
    chat_api.LobbyChat("Zażółć; \"gęślą\" // jaźń", false);
    T_ASSERT(strstr(chat->Text, "|CFF80D8FFZażółć; \"gęślą\" // jaźń|r") != NULL);
    Cmd_ExecuteString("menu_game_setup_slot_type 1 3"); /* the closed slot 1 plays again: Start needs two players */
    captured_command[0] = 0;
    Cmd_ExecuteString("menu_game_setup_start");
    /* The lobby stays through the server's countdown; the map command that follows it ends the screen. */
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_ASSERT(strstr(captured_command, "lobby_countdown\n") != NULL);
    Cmd_ExecuteString("menu_ingame");
    T_NULL(UI_GetCurrentScreen());
    chat_api.LobbyChat("Message received after leaving the lobby", false);
    T_NULL(UI_GetCurrentScreen());
    T_ASSERT(!chat->Text || strstr(chat->Text, "Message received after leaving the lobby") == NULL);
    /* Reuse the loaded lobby fixture to check the solo presentation contract. */
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    M_ShowGameSetupMenu();
    test_glue_tick(0);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_STREQ(captured_sprite_anim[0], "SinglePlayerSkirmish Stand");
    T_STREQ(captured_sprite_anim[1], "SinglePlayerSkirmish Stand");
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\Transport.w3m\"");
    test_glue_tick(0);
    T_STREQ(captured_sprite_anim[0], "SinglePlayerSkirmish Stand");
    T_STREQ(captured_sprite_anim[1], "SinglePlayerSkirmish Stand");
    chat_api.LobbyChat("Delayed multiplayer chat in solo setup", false);
    T_ASSERT(!chat->Text || strstr(chat->Text, "Delayed multiplayer chat in solo setup") == NULL);
    /* Select real popup rows: a visible title change alone must not conceal a rejected command. */
    struct { cstring_t popup, menu; uint32_t value, expect; } const picks[] = {
        { "NameMenu", "NamePopupMenuMenu", 3, LOBBY_SLOT_COMPUTER },
        { "NameMenu", "NamePopupMenuMenu", 1, LOBBY_SLOT_CLOSED },
        { "NameMenu", "NamePopupMenuMenu", 0, LOBBY_SLOT_OPEN },
        { "NameMenu", "NamePopupMenuMenu", 3, LOBBY_SLOT_COMPUTER },
        { "RaceMenu", "RacePopupMenuMenu", kPlayerRaceOrc, kPlayerRaceOrc },
        { "RaceMenu", "RacePopupMenuMenu", kPlayerRaceNone, kPlayerRaceNone },
        { "RaceMenu", "RacePopupMenuMenu", kPlayerRaceHuman, kPlayerRaceHuman },
    };
    FOR_LOOP(edition, 2) {
        test_fs_expansion = edition;
        Cmd_ExecuteString("menu_game_setup_map \"Maps\\Transport.w3m\""); /* fresh slots from the map */
        frameDef_t *row = UI_FindFrame("CreateGamePlayerSlot1");
        T_NOT_NULL(row);
        FOR_LOOP(i, sizeof(picks) / sizeof(picks[0])) {
            frameDef_t *popup = UI_FindChildFrame(row, picks[i].popup);
            frameDef_t *menu = UI_FindChildFrame(popup, picks[i].menu);
            T_NOT_NULL(popup);
            T_NOT_NULL(menu);
            UI_TogglePopup(popup);
            popup_row_text = menu->Menu.Items[picks[i].value].text;
            popup_row_rect = (rect_t){0};
            UI_DrawFrame(UI_FindFrame("GameChatroom"));
            T_ASSERT(popup_row_rect.h > 0);
            captured_command[0] = 0;
            UI_PopupSelectItem(popup_row_rect.x + popup_row_rect.w / 2, popup_row_rect.y + popup_row_rect.h / 2);
            popup_row_text = NULL;
            Cbuf_AddText(captured_command);
            Cbuf_AddText("\n");
            captured_command[0] = 0;
            Cbuf_Execute();
            unsigned slot = 0, visible = 0, player = 0, type = 0, race = 0, team = 0, color = 0;
            /* The solo screen keeps its edits local: nothing is sent until Start publishes them. */
            T_NULL(strstr(captured_command, "lobby_"));
            T_ASSERT(GameSetup_StartGame());
            char const *slot_line = strstr(captured_command, "lobby_slot 1 ");
            T_NOT_NULL(slot_line);
            T_EQ(sscanf(slot_line, "lobby_slot %u %u %u %u %u %u %u", &slot, &visible, &player, &type, &race, &team, &color), 7);
            T_EQ(slot, 1);
            T_EQ(player, 1);
            if (i < 4) T_EQ(type, picks[i].expect);
            else { T_EQ(type, LOBBY_SLOT_COMPUTER); T_EQ(race, picks[i].expect); }
        }
        captured_command[0] = 0;
        T_ASSERT(GameSetup_StartGame());
        unsigned f[7] = {0};
        T_ASSERT(strstr(captured_command, "lobby_slot 1 ") != NULL);
        T_EQ(sscanf(strstr(captured_command, "lobby_slot 1 "), "lobby_slot %u %u %u %u %u %u %u",
                    &f[0], &f[1], &f[2], &f[3], &f[4], &f[5], &f[6]), 7);
        T_EQ(f[3], LOBBY_SLOT_COMPUTER);
        T_EQ(f[4], kPlayerRaceHuman);
        T_EQ(f[6], 1);
        T_ASSERT(strstr(captured_command, "map ") != NULL);
    }
    test_fs_expansion = false;
    Cmd_ExecuteString("menu_ingame");
    UI_ResetGlueSceneModels();
    mi = saved;
}

/* ---- uidump / click diagnostics --------------------------------------------------------------------------- */

static char uidump_lines[8192];
static void uidump_collect(cstring_t line, void *user) {
    (void)user;
    strlcat(uidump_lines, line, sizeof(uidump_lines));
    strlcat(uidump_lines, "\n", sizeof(uidump_lines));
}

static void uidump_parse_fixture(void) {
    reset_ui_state();
    parse_fdf("uidump.fdf",
              "Frame \"FRAME\" \"UiRoot\" {"
              " Width 0.8, Height 0.6,"
              " Frame \"GLUETEXTBUTTON\" \"UiBtn\" {"
              "  Width 0.2, Height 0.1,"
              "  SetPoint TOPLEFT, \"UiRoot\", TOPLEFT, 0.1, -0.1,"
              " }"
              " Frame \"GLUETEXTBUTTON\" \"UiHiddenBtn\" {"
              "  Width 0.1, Height 0.05,"
              "  SetPoint TOPLEFT, \"UiRoot\", TOPLEFT, 0.5, -0.1,"
              " }"
              " Frame \"GLUETEXTBUTTON\" \"Dup\" {"
              "  Width 0.1, Height 0.05,"
              "  SetPoint TOPLEFT, \"UiRoot\", TOPLEFT, 0.1, -0.4,"
              " }"
              " Frame \"GLUETEXTBUTTON\" \"Dup\" {"
              "  Width 0.1, Height 0.05,"
              "  SetPoint TOPLEFT, \"UiRoot\", TOPLEFT, 0.5, -0.4,"
              " }"
              "}");
}

TEST(menu_fdf, uidump_prints_one_stable_line_per_frame) {
    menuImport_t saved = mi;
    size2_t const saved_window = test_window_size;
    frameDef_t *button, *hidden;
    unsigned id;
    char name[64], type[64], fdf[64], parent[64];
    float x, y, w, h, px, py, pw, ph;

    uidump_parse_fixture();
    mi.GetRenderer = test_get_renderer;
    test_window_size = MAKE(size2_t, 1280, 800);
    button = UI_FindFrame("UiBtn");
    hidden = UI_FindFrame("UiHiddenBtn");
    if (!require_not_null(button) || !require_not_null(hidden)) { test_window_size = saved_window; mi = saved; return; }
    UI_SetTextPointer(button, "say \"hi\"\nnow");
    UI_SetHidden(hidden, true);
    UI_DrawFrame(UI_FindFrame("UiRoot"));

    uidump_lines[0] = '\0';
    T_EQ(UI_DumpFrames("Btn", uidump_collect, NULL), 2);
    T_ASSERT(strstr(uidump_lines, "UIDUMP screen=- window=1280x800 scene=0.000000,0.000000,0.800000,0.600000\n") == uidump_lines);
    T_ASSERT(strstr(uidump_lines, "UIDUMP end n=2\n") != NULL);
    T_ASSERT(strstr(uidump_lines, " name=UiRoot ") == NULL); /* the filter is a substring of the name */
    T_EQ(sscanf(strstr(uidump_lines, "UIFRAME id="), "UIFRAME id=%u name=%63s type=%63s fdf=%63s parent=%63s", &id, name, type, fdf, parent), 5);
    T_STREQ(name, "UiBtn"); T_STREQ(type, "GLUETEXTBUTTON"); T_STREQ(fdf, "uidump.fdf"); T_STREQ(parent, "UiRoot");
    T_ASSERT(strstr(uidump_lines, " visible=1 enabled=1 interactive=1 hit=1 text=\"say \\\"hi\\\"\\nnow\" tex=- rect=0.100000,0.100000,0.200000,0.100000 px=") != NULL);
    T_EQ(sscanf(strstr(uidump_lines, " rect="), " rect=%f,%f,%f,%f px=%f,%f,%f,%f", &x, &y, &w, &h, &px, &py, &pw, &ph), 8);
    T_ASSERT(fabsf(px - 160.0f) < 0.06f && fabsf(py - 800.0f * 0.1f / 0.6f) < 0.06f);
    T_ASSERT(fabsf(pw - 320.0f) < 0.06f && fabsf(ph - 800.0f * 0.1f / 0.6f) < 0.06f);
    /* A hidden frame is listed, but it has no geometry and cannot be hit. */
    T_ASSERT(strstr(uidump_lines, "name=UiHiddenBtn type=GLUETEXTBUTTON fdf=uidump.fdf parent=UiRoot visible=0 enabled=1 interactive=0 hit=0 text=\"\" tex=- rect=- px=-\n") != NULL ||
             strstr(uidump_lines, "name=UiHiddenBtn type=GLUETEXTBUTTON fdf=uidump.fdf parent=UiRoot visible=0 enabled=1 interactive=1 hit=0 text=\"\" tex=- rect=- px=-\n") != NULL);
    test_window_size = saved_window;
    mi = saved;
}

static bool uidump_click_ok(cstring_t spec, uint32_t button, int *px, int *py) {
    char result[256];
    bool ok = UI_ClickFrame(spec, button, result, sizeof(result));
    if (ok) T_EQ(sscanf(strstr(result, " px="), " px=%d,%d", px, py), 2);
    else *px = *py = -1;
    return ok;
}

TEST(menu_fdf, click_by_name_lands_on_the_frame_centre_at_any_window_size) {
    menuImport_t saved = mi;
    size2_t const saved_window = test_window_size;
    UICANVASPOLICY const saved_policy = test_canvas_policy;
    struct { size2_t window; UICANVASPOLICY policy; } const cases[] = {
        { { 1280, 800 }, UI_CANVAS_STRETCH }, { { 1920, 1080 }, UI_CANVAS_STRETCH },
        { { 1600, 700 }, UI_CANVAS_EXPAND }, { { 1920, 1080 }, UI_CANVAS_EXPAND_CENTER },
    };

    uidump_parse_fixture();
    mi.GetRenderer = test_get_renderer;
    mi.Cmd_ExecuteText = test_cmd_execute_text;
    UI_SetOnClick(UI_FindFrame("UiBtn"), "test_click_button");
    FOR_LOOP(i, sizeof(cases) / sizeof(cases[0])) {
        rect_t rect, scene;
        int px, py;
        test_window_size = cases[i].window;
        test_canvas_policy = cases[i].policy;
        scene = test_get_scene_rect();
        UI_DrawFrame(UI_FindFrame("UiRoot"));
        T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("UiBtn"), &rect));
        captured_command[0] = '\0';
        T_ASSERT(uidump_click_ok("UiBtn", 1, &px, &py));
        T_ASSERT(abs(px - (int)lroundf((rect.x + rect.w * 0.5f - scene.x) / scene.w * (float)test_window_size.width)) <= 1);
        T_ASSERT(abs(py - (int)lroundf((rect.y + rect.h * 0.5f - scene.y) / scene.h * (float)test_window_size.height)) <= 1);
        T_STREQ(captured_command, "test_click_button");
    }
    test_window_size = saved_window;
    test_canvas_policy = saved_policy;
    mi = saved;
}

TEST(menu_fdf, click_refuses_frames_a_pointer_could_not_reach) {
    menuImport_t saved = mi;
    char result[256];
    int px, py, first_x, second_x;

    uidump_parse_fixture();
    mi.GetRenderer = test_get_renderer;
    mi.Cmd_ExecuteText = test_cmd_execute_text;
    UI_DrawFrame(UI_FindFrame("UiRoot"));

    T_ASSERT(!UI_ClickFrame("NoSuchFrame", 1, result, sizeof(result)));
    T_STREQ(result, "UICLICK fail name=NoSuchFrame reason=not-found");
    T_ASSERT(!UI_ClickFrame("UiBtn", 4, result, sizeof(result)));
    T_ASSERT(strstr(result, "reason=bad-arguments") != NULL);

    UI_SetEnabled(UI_FindFrame("UiBtn"), false);
    UI_DrawFrame(UI_FindFrame("UiRoot"));
    T_ASSERT(!UI_ClickFrame("UiBtn", 1, result, sizeof(result)));
    T_STREQ(result, "UICLICK fail name=UiBtn reason=disabled");
    UI_SetEnabled(UI_FindFrame("UiBtn"), true);

    UI_SetPoint(UI_FindFrame("UiBtn"), FRAMEPOINT_TOPLEFT, UI_FindFrame("UiRoot"), FRAMEPOINT_TOPLEFT, 1.5f, -0.1f);
    UI_DrawFrame(UI_FindFrame("UiRoot"));
    T_ASSERT(!UI_ClickFrame("UiBtn", 1, result, sizeof(result)));
    T_STREQ(result, "UICLICK fail name=UiBtn reason=outside-window");

    UI_SetHidden(UI_FindFrame("UiHiddenBtn"), true);
    UI_DrawFrame(UI_FindFrame("UiRoot"));
    T_ASSERT(!UI_ClickFrame("UiHiddenBtn", 1, result, sizeof(result)));
    T_ASSERT(strstr(result, "reason=hidden") != NULL || strstr(result, "reason=not-laid-out") != NULL);

    /* Same name twice: #n is explicit, a bare name takes the topmost (last drawn) one. */
    T_ASSERT(uidump_click_ok("Dup#1", 1, &first_x, &py));
    T_ASSERT(uidump_click_ok("Dup#2", 1, &second_x, &py));
    T_ASSERT(first_x < second_x);
    T_ASSERT(uidump_click_ok("Dup", 1, &px, &py));
    T_EQ(px, second_x);
    T_ASSERT(!UI_ClickFrame("Dup#3", 1, result, sizeof(result)));
    T_STREQ(result, "UICLICK fail name=Dup#3 reason=not-found");
    T_ASSERT(!UI_ClickFrame("Dup#4294967297", 1, result, sizeof(result)));
    T_STREQ(result, "UICLICK fail name=Dup#4294967297 reason=not-found");

    char long_name[sizeof(UINAME) + 1];
    memset(long_name, 'A', sizeof(long_name) - 1);
    long_name[sizeof(long_name) - 1] = '\0';
    T_ASSERT(!UI_ClickFrame(long_name, 1, result, sizeof(result)));
    T_ASSERT(strstr(result, "reason=bad-arguments") != NULL);
    mi = saved;
}

TEST(menu_fdf, click_command_is_enabled_only_by_the_exact_environment_value) {
    T_ASSERT(UI_ClickEnabledByEnvironment("1"));
    T_ASSERT(!UI_ClickEnabledByEnvironment(NULL));
    T_ASSERT(!UI_ClickEnabledByEnvironment(""));
    T_ASSERT(!UI_ClickEnabledByEnvironment("0"));
    T_ASSERT(!UI_ClickEnabledByEnvironment("true"));
    T_ASSERT(!UI_ClickEnabledByEnvironment("11"));
}

static bool test_menu_extra_map_present;
static int test_menu_map_list_dynamic(cstring_t path, cstring_t ext, string_t out, int size) {
    int used = 0, count = 0;
    cstring_t const maps[] = {
        "Maps\\Alpha.w3m",
        "Maps\\Zeta.w3m",
        "Maps\\Download\\Inner.w3m",
        "Maps\\Download\\Pasted.w3m",
    };
    uint32_t const n = test_menu_extra_map_present ? 4 : 3;
    (void)path;
    if (strcmp(ext, ".w3m")) return 0;
    FOR_LOOP(i, n) {
        int len = (int)strlen(maps[i]) + 1;
        if (used + len >= size) break;
        memcpy(out + used, maps[i], (size_t)len);
        used += len, count++;
    }
    if (used < size) out[used] = '\0';
    return count;
}

TEST(menu_fdf, maps_folder_shortcut_refresh_and_import_work_across_map_screens) {
    menuImport_t saved = mi;
    frameDef_t *btn;

    test_glue_setup();
    test_menu_extra_map_present = false;
    mi.Cvar_Register = test_cvar_register;
    mi.FS_RegisterArchiveMapSource = test_capture_map_archive_source;
    mi.FS_GetFileList = test_menu_map_list_dynamic;
    mi.Cvar_Set = test_cvar_set;
    mi.LAN_RefreshServers = test_lan_refresh;
    M_Init();

    /* Single-player Custom Game: Maps Folder button exists and tracks the active subfolder. */
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    btn = UI_FindChildFrame(UI_FindFrame("GameChatroom"), "MapsFolderButton");
    T_NOT_NULL(btn);
    if (btn) {
        T_ASSERT(!btn->hidden);
        T_STREQ(btn->OnClick, "menu_open_maps_folder");
    }
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_open_maps_folder");
    T_STREQ(captured_command, "open_maps_folder\n");

    /* Select Zeta, paste a new map on disk, and refresh: Zeta stays selected and new maps appear. */
    Cmd_ExecuteString("menu_lan_select 2");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Zeta.w3m");
    Cmd_ExecuteString("menu_lan_select 0");
    Cmd_ExecuteString("menu_lan_open");
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_open_maps_folder");
    T_STREQ(captured_command, "open_maps_folder \"Download\"\n");
    Cmd_ExecuteString("menu_lan_select 1");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Download\\Inner.w3m");
    test_menu_extra_map_present = true;
    Cmd_ExecuteString("menu_maps_refresh");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Download\\Inner.w3m");
    T_EQ(LAN_MapListState()->count, 3u); /* [..], Inner, Pasted */

    /* Drag-and-drop import jumps to and selects the imported map immediately. */
    Cmd_ExecuteString("menu_map_imported \"Maps\\Download\\Pasted.w3m\"");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Download\\Pasted.w3m");

    /* LAN Create Game also exposes the Maps Folder button. */
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    btn = UI_FindChildFrame(UI_FindFrame("GameSettingsPanel"), "MapsFolderButton");
    T_NOT_NULL(btn);
    if (btn) T_STREQ(btn->OnClick, "menu_open_maps_folder");

    /* LAN Browser: menu_maps_refresh must not trigger a LAN server broadcast refresh. */
    Cmd_ExecuteString("menu_joinserver");
    test_glue_tick(1000);
    menu_test_refreshes = 0;
    Cmd_ExecuteString("menu_maps_refresh");
    T_EQ(menu_test_refreshes, 0);

    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* The Internet game list (screens/online_browser.c) through its real commands: the service's rooms from fake
 * mi.Online_* imports, the open-slot and map filters, a column click, the search box, the refresh timer and Join. */
static menuLanGame_t const test_online_rooms[] = {
    { .address = "eos:a", .hostname = "Twisted Meadows", .mapname = "Maps\\Melee\\TwinRivers.w3m", .host = "Grubby",
      .players = 4, .slots = 4, .map = MENU_GAME_MAP_SAME },
    { .address = "eos:b", .hostname = "DotA Allstars", .mapname = "Maps\\Download\\DotA.w3x", .host = "moon",
      .players = 3, .slots = 10, .map = MENU_GAME_MAP_MISSING },
    { .address = "eos:c", .hostname = "Footmen Frenzy", .mapname = "Maps\\Melee\\TwinRivers.w3m", .host = "Ashley",
      .players = 1, .slots = 8, .map = MENU_GAME_MAP_SAME },
};
static uint32_t test_online_refreshes, test_online_joined;
static bool test_online_full;
static bool test_online_true(void) { return true; }
static void test_online_void(void) {}
static cstring_t test_online_status(void) { return "3 Internet games found."; }
static void test_online_refresh(bool full, bool rescan) { (void)rescan; test_online_refreshes++, test_online_full = full; }
static uint32_t test_online_count(void) { return sizeof(test_online_rooms) / sizeof(test_online_rooms[0]); }
static void test_online_join(uint32_t index) { test_online_joined = index; }
static bool test_online_game(uint32_t index, menuLanGame_t *out) {
    if (index >= test_online_count()) return false;
    *out = test_online_rooms[index];
    return true;
}

/* Row 0 joined: which of the service's rooms it is (its index), UINT32_MAX for an empty list. */
static uint32_t test_online_first_row(void) {
    test_online_joined = UINT32_MAX;
    Cmd_ExecuteString("menu_online_select 0");
    Cmd_ExecuteString("menu_online_join");
    return test_online_joined;
}

TEST(menu_fdf, internet_list_filters_sorts_searches_and_joins_by_service_index) {
    menuImport_t saved = mi;
    frameDef_t *root, *search;

    test_glue_setup();
    mi.Cvar_Set = test_cvar_set;
    mi.Online_Begin = test_online_true, mi.Online_Ready = test_online_true, mi.Online_Leave = test_online_void;
    mi.Online_Status = test_online_status, mi.Online_Refresh = test_online_refresh, mi.Online_Join = test_online_join;
    mi.Online_NumGames = test_online_count, mi.Online_Game = test_online_game;
    test_online_refreshes = 0;
    Cmd_ExecuteString("menu_online");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &onlineBrowserScreen);
    T_ASSERT(test_online_refreshes >= 1); /* signed in: the first search, for open rooms */
    T_ASSERT(!test_online_full);
    test_online_refreshes = 0;
    T_EQ(test_online_first_row(), 1u); /* most players first; the full room is hidden */
    Cmd_ExecuteString("menu_online_sort 1"); /* Game, A to Z */
    T_EQ(test_online_first_row(), 1u);
    Cmd_ExecuteString("menu_online_sort 1"); /* again: Z to A */
    T_EQ(test_online_first_row(), 2u);
    Cmd_ExecuteString("menu_online_slots 1"); /* All Games: a new search that lists full rooms */
    T_EQ(test_online_refreshes, 1u);
    T_ASSERT(test_online_full);
    test_glue_tick(16);
    T_EQ(test_online_first_row(), 0u); /* Twisted Meadows, now listed */
    Cmd_ExecuteString("menu_online_maps 1"); /* Maps I Have */
    Cmd_ExecuteString("menu_online_sort 2"); /* Host, A to Z: Ashley before Grubby, moon's game hidden */
    T_EQ(test_online_first_row(), 2u);
    root = UI_FindFrame("OnlineBrowser");
    search = root ? UI_FindChildFrame(root, "PlayerNameEditBox") : NULL;
    T_NOT_NULL(search);
    if (search) UI_SetEditValue(search, "TWISTED");
    test_glue_tick(16);
    T_EQ(test_online_first_row(), 0u);
    if (search) UI_SetEditValue(search, "nothing like it");
    test_glue_tick(16);
    T_EQ(test_online_first_row(), UINT32_MAX);
    test_online_refreshes = 0;
    test_glue_tick(15000); /* the list searches again by itself */
    T_EQ(test_online_refreshes, 1u);
    /* The list keeps its view across visits: leave the one it opened with, most players first in open rooms. */
    if (search) UI_SetEditValue(search, "");
    Cmd_ExecuteString("menu_online_slots 0");
    Cmd_ExecuteString("menu_online_maps 0");
    Cmd_ExecuteString("menu_online_sort 0");
    test_glue_tick(16);
    T_EQ(test_online_first_row(), 1u);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* The map browser (screens/map_browser.c) clones LocalMultiplayerJoin once, but the menu clears every frame when a game
 * starts (CL_SuspendMenu: M_Shutdown, UI_ClearTemplates): back from the game (M_Init), the browser must be made again,
 * its list bound and its popups keeping the order and player count chosen before. It kept the cleared frames. */
TEST(menu_fdf, map_browser_is_made_again_after_a_game_cleared_the_frames) {
    menuImport_t saved = mi;
    frameDef_t *list;

    test_glue_setup();
    mi.Cvar_Set = test_cvar_set;
    mi.Cvar_Register = test_cvar_register;
    FOR_LOOP(visit, 2) {
        M_Init();
        test_skip_menu_transitions = true;
        Cmd_ExecuteString("menu_map_browser");
        test_glue_tick(667);
        test_glue_tick(1000);
        T_ASSERT(UI_GetCurrentScreen() == &mapBrowserScreen);
        list = UI_FindChildFrame(UI_FindFrame("MapBrowser"), "MapListBox");
        T_NOT_NULL(list);
        T_ASSERT(list && list->MapListControl.State);
        T_ASSERT(test_frame_drawn("MapBrowser", "LoadButton"));
        T_NOT_NULL(UI_FindFrame("MapBrowserSortMenu"));
        if (!visit) Cmd_ExecuteString("menu_mapsite_sort 1"), Cmd_ExecuteString("menu_mapsite_players 2");
        Cmd_ExecuteString("menu_mapsite_search");
        T_STREQ(captured_command, "mapsite_search -sort downloads -players 4 \n");
        M_Shutdown(); /* a game starts */
    }
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Clicking a popup whose OnClick holds "%u" (Online Maps Sort/Players, Options video/sound cvars, campaign
 * difficulty) substitutes the chosen item's value instead of appending the index behind literal "%u" (issue #317). */
static void test_pick_popup_on_root(cstring_t root_name, cstring_t popup_name, cstring_t menu_name, uint32_t item,
                                    char *queued, size_t queued_size) {
    frameDef_t *root = UI_FindFrame(root_name);
    frameDef_t *popup = root ? UI_FindChildFrame(root, popup_name) : NULL;
    frameDef_t *menu = popup ? UI_FindChildFrame(popup, menu_name) : NULL;

    T_NOT_NULL(menu);
    if (!menu) return;
    T_ASSERT(item < menu->Menu.ItemCount);
    UI_TogglePopup(popup);
    popup_row_text = menu->Menu.Items[item].text;
    popup_row_rect = (rect_t){0};
    UI_DrawFrame(root);
    T_ASSERT(popup_row_rect.h > 0);
    captured_command[0] = 0;
    UI_PopupSelectItem(popup_row_rect.x + popup_row_rect.w / 2, popup_row_rect.y + popup_row_rect.h / 2);
    popup_row_text = NULL;
    snprintf(queued, queued_size, "%s", captured_command);
    Cbuf_AddText(queued);
    Cbuf_AddText("\n");
    captured_command[0] = 0;
    Cbuf_Execute();
}

TEST(menu_fdf, map_browser_filter_popups_apply_sort_and_players) {
    menuImport_t saved = mi;
    char queued[160];

    test_glue_setup();
    mi.Cvar_Set = test_cvar_set;
    mi.Cvar_Register = test_cvar_register;
    M_Init();
    test_skip_menu_transitions = true;
    /* Open from Create Local Game (LAN create), matching the reported local-mode path. */
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(667);
    Cmd_ExecuteString("menu_map_browser");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &mapBrowserScreen);
    Cmd_ExecuteString("menu_mapsite_sort 0");
    Cmd_ExecuteString("menu_mapsite_players 0");

    test_pick_popup_on_root("MapBrowser", "MapBrowserSortMenu", "MapBrowserSortPopupMenuMenu", 1, queued, sizeof(queued));
    T_STREQ(queued, "menu_mapsite_sort 1");
    T_STREQ(captured_command, "mapsite_search -sort downloads -players 0 \n");

    test_pick_popup_on_root("MapBrowser", "MapBrowserPlayersMenu", "MapBrowserPlayersPopupMenuMenu", 2, queued, sizeof(queued));
    T_STREQ(queued, "menu_mapsite_players 2");
    T_STREQ(captured_command, "mapsite_search -sort downloads -players 4 \n");
    Cmd_ExecuteString("menu_mapsite_sort 0");
    Cmd_ExecuteString("menu_mapsite_players 0");

    /* Options popups with non-sequential item values (com_maxfps: row 3 = 120) must substitute item.value, not row index. */
    Cmd_ExecuteString("menu_video");
    test_glue_tick(667);
    test_pick_popup_on_root("OptionsMenu", "com_maxfpsMenu", "com_maxfpsPopupMenuMenu", 3, queued, sizeof(queued));
    T_STREQ(queued, "seta com_maxfps 120");

    /* OnlineBrowser filter popups also embed "%u" and must substitute the chosen index. */
    Cmd_ExecuteString("menu_online");
    test_glue_tick(667);
    test_pick_popup_on_root("OnlineBrowser", "OnlineBrowserMapsMenu", "OnlineBrowserMapsPopupMenuMenu", 1, queued, sizeof(queued));
    T_STREQ(queued, "menu_online_maps 1");
    Cmd_ExecuteString("menu_online_maps 0"); /* the Internet list keeps its filters across visits */

    M_Shutdown();
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_fdf, edit_focus_updates_client_text_input_rect) {
    menuImport_t saved = mi;
    menuExport_t api;
    frameDef_t *edit;
    rect_t r, scene;
    size2_t win;
    int px, py;

    test_glue_setup();
    api = M_GetAPI(mi);
    M_Init();
    Cmd_ExecuteString("menu_joinserver");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    T_ASSERT(!test_text_input_active);

    edit = UI_FindFrame("PlayerNameEditBox");
    if (!require_not_null(edit)) { M_Shutdown(); mi = saved; return; }
    T_ASSERT(UI_FrameLaidOutRect(edit, &r) && r.w > 0.0f && r.h > 0.0f);
    win = mi.GetRenderer()->GetWindowSize();
    scene = UI_GetSceneRect();
    px = (int)((r.x + r.w * 0.5f - scene.x) * (float)win.width / scene.w);
    py = (int)((r.y + r.h * 0.5f - scene.y) * (float)win.height / scene.h);

    /* Focusing the edit box enables text input with its window-pixel rect so SteamOS docks the OSK clear of it. */
    M_MouseEvent(MENU_MOUSE_DOWN, px, py, 1, 0);
    M_MouseEvent(MENU_MOUSE_UP, px, py, 1, 0);
    T_ASSERT(test_text_input_active);
    T_ASSERT(test_text_input_rect.w > 10.0f && test_text_input_rect.h > 5.0f);
    T_ASSERT(test_text_input_rect.x >= 0.0f && test_text_input_rect.y >= 0.0f);

    /* Clearing focus via Escape turns text input back off. */
    api.KeyEvent(27, 0, true, M_Time());
    T_ASSERT(!test_text_input_active);

    M_Shutdown();
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* FDF FontJustificationOffset Y points up (e.g. BattleNet/EscMenu button templates use -0.001/-0.002 to nudge
 * text down), while screen rects are Y-down. Previously UI_DrawTextAligned added Offset.y without negating it. */
TEST(menu_fdf, button_text_negates_fdf_y_justification_offset) {
    frameDef_t *root;
    rect_t scene = { 0.0f, 0.0f, 0.8f, 0.6f };
    menuImport_t saved = mi;

    test_glue_setup();
    parse_fdf("button_offset.fdf",
        "Frame \"FRAME\" \"OffsetRoot\" { Width 0.8, Height 0.6,"
        " Frame \"GLUETEXTBUTTON\" \"TestOffsetBtn\" {"
        "  Width 0.2, Height 0.035,"
        "  SetPoint TOPLEFT, \"OffsetRoot\", TOPLEFT, 0.1, -0.2,"
        "  ButtonText \"TestOffsetBtnText\","
        "  Frame \"TEXT\" \"TestOffsetBtnText\" {"
        "   FrameFont \"MasterFont\", 0.013, \"\","
        "   FontJustificationOffset 0.01 -0.002,"
        "   Text \"OK\","
        "  }"
        " } }");
    root = UI_FindFrame("OffsetRoot");
    T_NOT_NULL(root);
    captured_text_draws = 0;
    UI_DrawFrameInScene(root, &scene);
    T_EQ(captured_text_draws, 1);
    T_FEQ(captured_text_rects[0].x, 0.110f, 0.0005f);
    T_FEQ(captured_text_rects[0].y, 0.202f, 0.0005f);
    mi = saved;
}
