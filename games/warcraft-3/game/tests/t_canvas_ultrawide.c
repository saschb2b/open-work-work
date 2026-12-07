/* The console's widescreen side tiles go out flagged UIFLAG_REPEAT_WIDESCREEN_X, so the client repeats them to the
 * edges of windows wider than the authored tiles reach (docs/architecture/ui-canvas.md). */
#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

static uint32_t repeat_tiles, repeat_other;
static __typeof__(gi.Write) saved_write;
static __typeof__(gi.AccessAsset) saved_access;
/* Classic (1.2x) ConsoleUI.fdf: the 4:3 tiles only, no ConsoleTexture05/06. */
static cstring_t const classic_console_fdf =
    "Frame \"SIMPLEFRAME\" \"ConsoleUI\" {\n DecorateFileNames,\n"
    " Texture { File \"ConsoleTexture01\", Width 0.256, Height 0.032, TexCoord 0, 1, 0, 0.125,"
    " AlphaMode \"ALPHAKEY\", Anchor TOPLEFT,0,0, }\n"
    " Texture { File \"ConsoleTexture04\", Width 0.032, Height 0.032, TexCoord 0, 1, 0, 0.125,"
    " AlphaMode \"ALPHAKEY\", Anchor TOPRIGHT,0,0, }\n"
    " Texture { File \"ConsoleTexture01\", Width 0.256, Height 0.176, TexCoord 0, 1, 0.3125, 1,"
    " AlphaMode \"ALPHAKEY\", Anchor BOTTOMLEFT,0,0, }\n"
    " Texture { File \"ConsoleTexture04\", Width 0.032, Height 0.176, TexCoord 0, 1, 0.3125, 1,"
    " AlphaMode \"ALPHAKEY\", Anchor BOTTOMRIGHT,0,0, }\n"
    "}\n";

static bool serve_classic_console(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    if (mode != GAME_ASSET_READ || !io || strcasecmp(path, "UI\\FrameDef\\UI\\ConsoleUI.fdf"))
        return saved_access(path, mode, io);
    io->size = (uint32_t)strlen(classic_console_fdf);
    io->bytes = gi.MemAlloc(io->size + 1);
    memcpy(io->bytes, classic_console_fdf, io->size + 1);
    return true;
}

static void count_repeat_frames(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type != PF_UIFRAME || !frame || !(frame->flagsvalue & UIFLAG_REPEAT_WIDESCREEN_X)) return;
    frame->flags.type == FT_TEXTURE ? repeat_tiles++ : repeat_other++;
}

static void write_console_for(edict_t *ent, UICANVASCLASS chrome) {
    ent->client->canvas = chrome;
    repeat_tiles = repeat_other = 0;
    UI_WriteStart(LAYER_CONSOLE);
    UI_WriteConsoleBackdrop(ent->client, 10, 20);
    UI_WriteEnd(ent);
}

/* The fixture's retail-layout ConsoleUI.fdf hangs four side tiles beside the root: a wide client receives all four
 * flagged to repeat, a standard client none, and nothing else in the console carries the flag. */
TEST(wc3_canvas_ultrawide, console_side_tiles_are_written_flagged_to_repeat) {
    edict_t *ent = &g_edicts[0];
    stbIniCache_t saved_theme = game.config.theme;
    saved_write = gi.Write;
    memset(&game.config.theme, 0, sizeof(game.config.theme));
    T_ASSERT(Stb_IniCacheLoad(&game.config.theme, "UI\\war3skins.txt"));
    UI_ResetHud();
    UI_LoadHudConsole();
    T_EQ(hud.console_wide_count, 4);
    ent->client->connected = true;
    gi.Write = count_repeat_frames;
    write_console_for(ent, UI_CANVAS_WIDE);
    T_EQ(repeat_tiles, 4); T_EQ(repeat_other, 0);
    write_console_for(ent, UI_CANVAS_STANDARD);
    T_EQ(repeat_tiles, 0); T_EQ(repeat_other, 0);
    gi.Write = saved_write;
    UI_ResetHud();
    Stb_IniCacheFree(&game.config.theme);
    game.config.theme = saved_theme;
}

/* Classic data authors no side tiles: the console gets four built from ConsoleTexture01 (top strip and pillar),
 * hung outside the root, the right ones mirrored, and written flagged to repeat for wide clients only. */
TEST(wc3_canvas_ultrawide, classic_console_gets_side_tiles_from_its_own_art) {
    edict_t *ent = &g_edicts[0];
    stbIniCache_t saved_theme = game.config.theme;
    frameDef_t const *tile01 = NULL;
    saved_write = gi.Write; saved_access = gi.AccessAsset;
    memset(&game.config.theme, 0, sizeof(game.config.theme));
    T_ASSERT(Stb_IniCacheLoad(&game.config.theme, "UI\\war3skins.txt"));
    UI_ResetHud();
    gi.AccessAsset = serve_classic_console;
    UI_LoadHudConsole();
    gi.AccessAsset = saved_access;
    T_NOT_NULL(hud.console.ConsoleUI);
    FOR_LOOP(i, MAX_UI_CLASSES) {
        frameDef_t const *it = frames + i;
        if (it->inuse && it->Parent == hud.console.ConsoleUI && !strcmp(UI_ImageKey(it->Texture.Image), "ConsoleTexture01")) {
            tile01 = it;
            break;
        }
    }
    T_NOT_NULL(tile01);
    T_EQ(hud.console_wide_count, 4);
    FOR_LOOP(i, hud.console_wide_count) {
        frameDef_t const *side = hud.console_wide[i];
        bool const right = i & 1;
        T_EQ(side->Type, FT_TEXTURE);
        T_ASSERT(side->Parent == hud.console.ConsoleUI);
        T_EQ(side->Texture.Image, tile01->Texture.Image);
        T_ASSERT(side->ui_flags & UIFLAG_REPEAT_WIDESCREEN_X);
        /* Left tiles end at the root's left edge, right tiles start at its right edge, mirrored. */
        T_ASSERT(right ? side->Texture.TexCoord.min.x > side->Texture.TexCoord.max.x
                       : side->Texture.TexCoord.min.x < side->Texture.TexCoord.max.x);
    }
    ent->client->connected = true;
    gi.Write = count_repeat_frames;
    write_console_for(ent, UI_CANVAS_WIDE);
    T_EQ(repeat_tiles, 4); T_EQ(repeat_other, 0);
    write_console_for(ent, UI_CANVAS_STANDARD);
    T_EQ(repeat_tiles, 0);
    gi.Write = saved_write;
    UI_ResetHud();
    Stb_IniCacheFree(&game.config.theme);
    game.config.theme = saved_theme;
}
#endif
