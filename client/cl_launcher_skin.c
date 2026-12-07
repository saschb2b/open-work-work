/*
 * cl_launcher_skin.c - the launcher's look and sound, taken from the install in use (docs/first-run-setup.md, "The
 * look"): its archives are opened for the launcher only, and the game says in its config.cfg what to take from them
 * (the cl_launcher_skin_* cvars, games/warcraft-3/share/config.cfg): the main-menu scene, logo, music and font, the
 * painting over the news, the accent colour, the click and the sound the launcher starts with. A value "@Key" is a key
 * of the game's theme file (cl_launcher_theme, section cl_launcher_theme_section), looked up as Key_V0 for the first
 * edition and Key_V1 for the second, then as Key; a cvar named with _v0 or _v1 holds one edition's value. Engine code:
 * it names no game file of its own.
 */
#include "client.h"
#include "client/cl_launcher.h"
#include "common/stb_slk.h"
#include "sound/s_local.h"

#define SKIN_PATH_MAX 1024 // bytes; one asset value: a path, or a playlist of paths the theme lists with ';'
#define SKIN_START_GAP 400 // milliseconds; the start sound waits this long, so it does not clip on the device's opening

/* Where each of the painting's four tiles lies in the whole picture, in the order the skin lists them: top left, top
 * right, bottom left, bottom right, as the game cuts its loading screens. */
static struct { float x, y; } const skin_tiles[] = {
    { 0, 0 },
    { 1, 0 },
    { 0, 1 },
    { 1, 1 },
};
#define SKIN_TILES (sizeof(skin_tiles) / sizeof(*skin_tiles))

static struct {
    bool wc3;                          /* an install lent its archives */
    bool tft;                          /* that install has The Frozen Throne */
    bool shown_tft;                    /* the edition the skin shows */
    handle_t archives[3];              /* War3.mpq, War3x.mpq, War3Patch.mpq mounted for the launcher */
    stbIniCache_t theme;               /* the game's theme file, for the "@Key" values */
    model_t *menu, *logo;              /* the edition's main-menu scene and logo */
    uint32_t menu_time, logo_time;
    texture_t *art[SKIN_TILES];        /* the painting over the news; NULL tiles when the skin names none */
    color32_t accent;
    char font[MAX_PATHLEN];            /* the game's display font; empty: Noto Sans */
    char expansion[8];                 /* fs_expansion before the launcher: The Frozen Throne art needs it on */
    bool sound;                        /* the sound device opened */
    uint32_t start_at;                 /* SDL_GetTicks when the start sound is due; 0: played or none */
    bool music;                        /* the edition's music is playing */
} skin;

/* An asset of the launcher for the edition shown, into out ("" when the skin names none). */
static string_t CL_SkinAsset(cstring_t name, string_t out, size_t size) {
    char var[64], key[96];
    snprintf(var, sizeof(var), "cl_launcher_skin_%s_v%d", name, skin.shown_tft);
    cstring_t value = Cvar_String(var, "");
    if (!*value) snprintf(var, sizeof(var), "cl_launcher_skin_%s", name), value = Cvar_String(var, "");
    if (*value != '@') return snprintf(out, size, "%s", value), out;
    cstring_t const section = Cvar_String("cl_launcher_theme_section", "");
    snprintf(key, sizeof(key), "%s_V%d", value + 1, skin.shown_tft);
    cstring_t found = Stb_IniCacheFind(&skin.theme, section, key);
    if (!found) found = Stb_IniCacheFind(&skin.theme, section, value + 1);
    if (!found) fprintf(stderr, "launcher: the theme names no %s for %s\n", value + 1, name);
    snprintf(out, size, "%s", found ? found : "");
    return out;
}

cstring_t CL_SkinFont(void) { return skin.font[0] ? skin.font : NULL; }
color32_t CL_SkinAccent(void) { return skin.accent.a ? skin.accent : (color32_t){ 22, 102, 216, 255 }; }

/* The edition's music when the window has the focus and the player wants it (Settings, cl_launcher_music); behind the
 * game it started, or turned off, none. */
static void CL_SkinMusicFollow(bool focused) {
    char list[SKIN_PATH_MAX];
    bool const want = skin.sound && focused && Cvar_Integer("cl_launcher_music", 1);
    if (want == skin.music) return;
    skin.music = want;
    if (!want) {
        CL_MusicStopMenu();
        return;
    }
    if (!*CL_SkinAsset("music", list, sizeof(list))) {
        skin.music = false;
        return;
    }
    /* behind the launcher, not at full blast: the skin's share of the player's own music volume, all of it unset */
    float const share = *CL_SkinAsset("music_volume", list, sizeof(list)) ? (float)atof(list) : 1.0f;
    CL_MusicSetVolume((int32_t)(127 * MAX(0.0f, MIN(1.0f, share))));
    CL_MusicPlayMenu(CL_SkinAsset("music", list, sizeof(list)));
}

/* The menu art of an install: its archives are opened for the launcher only, with the sound device for its music,
 * click and start sound. The first install that lends it keeps it until the launcher ends; source is the install in
 * use, or the best one found. */
void CL_SkinLoad(wc3Data_t const *source) {
    static cstring_t const names[3] = { "War3.mpq", "War3x.mpq", "War3Patch.mpq" };
    char path[SKIN_PATH_MAX];

    if (skin.wc3 || !source || !source->roc) return;
    for (int i = 0; i < 3; i++) {
        PATHSTR file;
        if ((i == 1 && !source->tft) || (i == 2 && !source->old_patch)) continue;
        if (FS_IsArchiveMounted(names[i])) continue; /* already the game's; not ours to close */
        if (WC3Data_ArchivePath(source->path, names[i], file, sizeof(file))) skin.archives[i] = FS_AddArchive(file);
    }
    if (!skin.archives[0] && !FS_IsArchiveMounted("War3.mpq")) return;
    /* The file system hides War3x.mpq content unless The Frozen Throne is the active edition. */
    snprintf(skin.expansion, sizeof(skin.expansion), "%s", Cvar_String("fs_expansion", "0"));
    skin.tft = source->tft;
    if (source->tft) Cvar_Set("fs_expansion", "1");
    skin.wc3 = true;
    cstring_t const theme = Cvar_String("cl_launcher_theme", "");
    if (!Stb_IniCacheLoad(&skin.theme, theme))
        fprintf(stderr, "launcher: no theme file %s; its keys stay empty\n", theme);
    skin.sound = S_Init(); /* after the archives: the game's sound tables are in them */
    if (!skin.sound) fprintf(stderr, "launcher: no sound device; the launcher stays silent\n");
    CL_MusicInit();
    skin.start_at = *CL_SkinAsset("start_sound", path, sizeof(path)) ? SDL_GetTicks() + SKIN_START_GAP : 0;
    CL_SkinEdition(source->tft);
}

/* The edition's own look: its main-menu scene and logo, the painting over the news, the accent, the display font and
 * its music. fs_expansion follows, since War3x.mpq hides the Reign of Chaos scene's files. */
void CL_SkinEdition(bool tft) {
    char path[SKIN_PATH_MAX];
    unsigned r, g, b;
    if (!skin.wc3) return;
    skin.shown_tft = tft && skin.tft;
    Cvar_Set("fs_expansion", skin.shown_tft ? "1" : "0");
    skin.menu = *CL_SkinAsset("scene", path, sizeof(path)) ? re.LoadModel(path) : NULL;
    skin.logo = *CL_SkinAsset("logo", path, sizeof(path)) ? re.LoadModel(path) : NULL;
    skin.menu_time = 0, skin.logo_time = SDL_GetTicks();
    memset(skin.art, 0, sizeof(skin.art));
    char *next = CL_SkinAsset("art", path, sizeof(path)), *tile;
    for (uint32_t i = 0; i < SKIN_TILES && (tile = strtok_r(next, ";", &next)); i++) skin.art[i] = re.LoadTexture(tile);
    if (path[0] && !skin.art[SKIN_TILES - 1])
        fprintf(stderr, "launcher: the painting needs %u tiles separated by ';'\n", (unsigned)SKIN_TILES);
    skin.accent = sscanf(CL_SkinAsset("accent", path, sizeof(path)), "%u %u %u", &r, &g, &b) == 3
                      ? (color32_t){ (uint8_t)r, (uint8_t)g, (uint8_t)b, 255 } : (color32_t){ 0 };
    CL_SkinAsset("font", skin.font, sizeof(skin.font));
    look.font_height = 0; /* the fonts again, in the game's face */
    if (skin.music) skin.music = false, CL_SkinMusicFollow(true); /* the other edition's music */
}

void CL_SkinUnload(void) {
    if (skin.music) CL_MusicStopMenu();
    if (skin.sound) CL_MusicShutdown(), S_Shutdown();
    Stb_IniCacheFree(&skin.theme);
    for (int i = 0; i < 3; i++) FS_RemoveArchive(skin.archives[i]);
    if (skin.wc3) Cvar_Set("fs_expansion", skin.expansion);
    memset(&skin, 0, sizeof(skin));
}

/* Once a frame: the start sound when it is due, the music following the window's focus, the music's decoder. */
void CL_SkinFrame(bool focused) {
    char path[SKIN_PATH_MAX];
    if (skin.start_at && SDL_GetTicks() >= skin.start_at) {
        skin.start_at = 0;
        if (skin.sound) S_PlaySoundFile(CL_SkinAsset("start_sound", path, sizeof(path)));
    }
    CL_SkinMusicFollow(focused);
    if (skin.sound) CL_MusicUpdate();
}

/* A press of a control: the game's own click. */
void CL_SkinClick(void) {
    char name[96];
    if (skin.sound && *CL_SkinAsset("click", name, sizeof(name))) S_PlaySoundByName(name);
}

/* The page's colour, and over it the edition's animated main-menu scene, as menu_glue_scene.c draws it, when an
 * install lends it. The launcher covers all but its art column. */
void CL_SetupBackground(float W, float H) {
    uint32_t const now = SDL_GetTicks();
    renderEntity_t entity = { .model = skin.menu, .scale = 1.0f, .number = MAX_GAME_ENTITIES - 2,
                              .instance_id = (uintptr_t)&skin,
                              .flags = RF_NO_SHADOW | RF_NO_FOGOFWAR | RF_PORTRAIT_LIGHTING };
    CL_SetupFill(0, 0, W, H, SETUP_BAR);
    if (!skin.wc3 || !skin.menu || !re.SetEntityAnimFrame(skin.menu, "Stand", &entity)) return;
    re.RenderFrame(&(viewDef_t){ .viewport = { 0, 0, 1, 1 }, .num_entities = 1, .entities = &entity, .time = now,
                                 .deltaTime = skin.menu_time && now >= skin.menu_time ? now - skin.menu_time : 0,
                                 .rdflags = RDF_NOWORLDMODEL | RDF_NOFRUSTUMCULL | RDF_USE_ENTITY_CAMERA |
                                            RDF_ISOLATED_PARTICLES });
    skin.menu_time = now;
    CL_SceneFDF();
}

/* The edition's main-menu logo at x, y (its model's own origin, as the main menu's logo frame places it); false
 * without one, so the caller writes the name instead. */
bool CL_SkinLogo(float x, float y) {
    if (!skin.logo) return false;
    re.DrawSprite(&(drawSprite_t){ .model = skin.logo, .anim = "Stand", .x = x, .y = y, .start_time = skin.logo_time,
                                   .id = &skin.logo });
    CL_SceneFDF();
    return true;
}

bool CL_SkinHasArt(void) {
    for (uint32_t i = 0; i < SKIN_TILES; i++)
        if (!skin.art[i]) return false;
    return true;
}

/* The painting in r: the part the skin's view names (cl_launcher_skin_art_view "left top width", fractions of the
 * picture its four tiles make; "0 0.3 1" when it names none) at r's width, as tall as r is. Each tile is drawn where
 * that part crosses it, with the matching part of its texture; false without a painting. */
bool CL_SkinArt(rect_t const *r) {
    char view[64];
    size2_t size[SKIN_TILES];
    float vx = 0, vy = 0.3f, vw = 1;
    for (uint32_t i = 0; i < SKIN_TILES; i++) {
        if (!skin.art[i]) return false;
        size[i] = re.GetTextureSize(skin.art[i]);
    }
    float const pw = (float)(size[0].width + size[1].width), ph = (float)(size[0].height + size[2].height);
    if (pw <= 0 || ph <= 0) return false;
    if (*CL_SkinAsset("art_view", view, sizeof(view)) && sscanf(view, "%f %f %f", &vx, &vy, &vw) != 3)
        fprintf(stderr, "launcher: art_view \"%s\" is not \"left top width\"\n", view), vx = 0, vy = 0.3f, vw = 1;
    float const k = r->w / (vw * pw), sw = vw * pw, sh = MIN(ph, r->h / k);  /* screen per picture pixel; the part */
    float const sx = vx * pw, sy = MIN(vy * ph, ph - sh);
    for (uint32_t i = 0; i < SKIN_TILES; i++) {
        float const tx = skin_tiles[i].x * size[0].width, ty = skin_tiles[i].y * size[0].height;
        float const x0 = MAX(sx, tx), x1 = MIN(sx + sw, tx + size[i].width);
        float const y0 = MAX(sy, ty), y1 = MIN(sy + sh, ty + size[i].height);
        if (x1 <= x0 || y1 <= y0) continue;
        re.DrawImageEx(&(drawImage_t){ .texture = skin.art[i], .shader = SHADER_UI,
                                       .screen = { r->x + (x0 - sx) * k, r->y + (y0 - sy) * k, (x1 - x0) * k,
                                                   (y1 - y0) * k },
                                       .uv = { (x0 - tx) / size[i].width, (y0 - ty) / size[i].height,
                                               (x1 - x0) / size[i].width, (y1 - y0) / size[i].height },
                                       .color = { 255, 255, 255, 255 } });
    }
    return true;
}

/* The game's own menu cursor at x, y (FDF units), in place of the system's; the system's stays when the renderer has
 * none or the pointer is outside the window. */
void CL_SkinCursor(float x, float y, bool inside) {
    bool const drawn = skin.wc3 && inside &&
                       re.DrawCursor(&(drawCursor_t){ .origin = { x, y }, .tint = { 255, 255, 255, 255 },
                                                      .time = SDL_GetTicks() });
    SDL_ShowCursor(drawn ? SDL_DISABLE : SDL_ENABLE);
}
