/*
 * ed_props_data.c - what World Editor's data gives the Map Properties dialog (ed_props.c,
 * docs/editor/map-properties.md): its parts from UI\WorldEditLayout.txt's [MapPropsDialog], [MP_Description],
 * [MP_Options], [FogControls], [MP_Size], [MP_LoadScreen] and [MP_Prologue], its texts from UI\WorldEditStrings.txt,
 * its choices from UI\WorldEditData.txt ([LoadingScreens], [PrologueScreens], [MapSizes], [SoundEnvironment],
 * [WorldEditColors]), TerrainArt\Weather.slk and UI\SoundInfo\EnvironmentSounds.slk. Read once with the strings
 * (ed_we.c).
 */
#include "ed_props.h"

/* Where a part's position counts from: the dialog's client area, the page ([MapPropsDialog] Pane_Pos), the bottom of
 * the map flags' checkboxes ([MP_Options]: "Relative to bottom of last flag checkbox", Checks_Pos and ChecksTotalH), or
 * [FogControls]' origin there (FogBase_Pos). Each counts from the one before it. */
typedef enum { ORG_DIALOG, ORG_PAGE, ORG_FLAGS, ORG_FOG } edOrigin_t;

/* TerrainArt\Weather.slk's and UI\SoundInfo\EnvironmentSounds.slk's rows as the menus show them. */
typedef struct {
    uint32_t id;
    char *name;
} edWeatherRow_t;

typedef struct {
    char *id, *name;
} edSoundRow_t;

static slkField_t const ed_weather_schema[] = {
    { "", offsetof(edWeatherRow_t, id), STB_SLK_FOURCC },
    { "name", offsetof(edWeatherRow_t, name), STB_SLK_STR },
    { NULL, 0, 0 },
};

static slkField_t const ed_sound_schema[] = {
    { "", offsetof(edSoundRow_t, id), STB_SLK_STR },
    { "DisplayText", offsetof(edSoundRow_t, name), STB_SLK_STR },
    { NULL, 0, 0 },
};

static struct {
    cstring_t section, key;
    edOrigin_t org;
} const ed_mp_parts[MP_COUNT] = {
    [MP_DLG] = { "MapPropsDialog", "Dlg", ORG_DIALOG },
    [MP_TABS] = { "MapPropsDialog", "Tabs", ORG_DIALOG },
    [MP_RESET] = { "MapPropsDialog", "Reset", ORG_DIALOG },
    [MP_PANE] = { "MapPropsDialog", "Pane", ORG_DIALOG },
    [MP_NAME_LABEL] = { "MP_Description", "NameLabel", ORG_PAGE },
    [MP_NAME] = { "MP_Description", "NameEdit", ORG_PAGE },
    [MP_SUGG_LABEL] = { "MP_Description", "SuggLabel", ORG_PAGE },
    [MP_SUGG] = { "MP_Description", "SuggEdit", ORG_PAGE },
    [MP_DESC_LABEL] = { "MP_Description", "DescLabel", ORG_PAGE },
    [MP_DESC] = { "MP_Description", "DescEdit", ORG_PAGE },
    [MP_AUTHOR_LABEL] = { "MP_Description", "AuthorLabel", ORG_PAGE },
    [MP_AUTHOR] = { "MP_Description", "AuthorEdit", ORG_PAGE },
    [MP_EXP_LABEL] = { "MP_Description", "ExpansionLabel", ORG_PAGE },
    [MP_EXP_YESNO] = { "MP_Description", "ExpansionYesNo", ORG_PAGE },
    [MP_VER_LABEL] = { "MP_Description", "MapVersionLabel", ORG_PAGE },
    [MP_VER] = { "MP_Description", "MapVersion", ORG_PAGE },
    [MP_EDVER_LABEL] = { "MP_Description", "EditorVersionLabel", ORG_PAGE },
    [MP_EDVER] = { "MP_Description", "EditorVersion", ORG_PAGE },
    [MP_OPT_LABEL] = { "MP_Options", "OptionsLabel", ORG_PAGE },
    [MP_CHECKS] = { "MP_Options", "Checks", ORG_PAGE },
    [MP_FOG_CHECK] = { "MP_Options", "FogCheck", ORG_FLAGS },
    [MP_FOG_BASE] = { "MP_Options", "FogBase", ORG_FLAGS },
    [MP_WEATHER_CHECK] = { "MP_Options", "WeatherCheck", ORG_FLAGS },
    [MP_WEATHER_MENU] = { "MP_Options", "WeatherMenu", ORG_FLAGS },
    [MP_SOUND_CHECK] = { "MP_Options", "SoundEnvCheck", ORG_FLAGS },
    [MP_SOUND_MENU] = { "MP_Options", "SoundEnvMenu", ORG_FLAGS },
    [MP_LIGHT_CHECK] = { "MP_Options", "LightEnvCheck", ORG_FLAGS },
    [MP_LIGHT_MENU] = { "MP_Options", "LightEnvMenu", ORG_FLAGS },
    [MP_WATER_CHECK] = { "MP_Options", "WaterColorCheck", ORG_FLAGS },
    [MP_WATER_BUTTON] = { "MP_Options", "WaterColorButton", ORG_FLAGS },
    [MP_WATER_IMAGE] = { "MP_Options", "WaterColorImage", ORG_FLAGS },
    [MP_DATASET_LABEL] = { "MP_Options", "GameDataSetLabel", ORG_FLAGS },
    [MP_DATASET_MENU] = { "MP_Options", "GameDataSetMenu", ORG_FLAGS },
    [MP_FOG_STYLE_LABEL] = { "FogControls", "FogStyleLabel", ORG_FOG },
    [MP_FOG_STYLE_MENU] = { "FogControls", "FogStyleMenu", ORG_FOG },
    [MP_FOG_START_LABEL] = { "FogControls", "FogZStartLabel", ORG_FOG },
    [MP_FOG_START] = { "FogControls", "FogZStartEdit", ORG_FOG },
    [MP_FOG_END_LABEL] = { "FogControls", "FogZEndLabel", ORG_FOG },
    [MP_FOG_END] = { "FogControls", "FogZEndEdit", ORG_FOG },
    [MP_FOG_DENSE_LABEL] = { "FogControls", "FogDensityLabel", ORG_FOG },
    [MP_FOG_DENSE] = { "FogControls", "FogDensityEdit", ORG_FOG },
    [MP_FOG_COLOR_LABEL] = { "FogControls", "FogColorLabel", ORG_FOG },
    [MP_FOG_COLOR_BUTTON] = { "FogControls", "FogColorButton", ORG_FOG },
    [MP_FOG_COLOR_IMAGE] = { "FogControls", "FogColorImage", ORG_FOG },
    [MP_BORDER_LABEL] = { "MP_Size", "BorderLabel", ORG_PAGE },
    [MP_CENTER] = { "MP_Size", "Center", ORG_PAGE },
    [MP_CAMERA_CHECK] = { "MP_Size", "CameraCheck", ORG_PAGE },
    [MP_BOUNDS_CHECK] = { "MP_Size", "MapBoundsCheck", ORG_PAGE },
    [MP_SIZE_LABEL] = { "MP_Size", "MapSizeLabel", ORG_PAGE },
    [MP_SIZE_DESC] = { "MP_Size", "DescLabel", ORG_PAGE },
    [MP_PLAY_LABEL] = { "MP_Size", "PlaySizeLabel", ORG_PAGE },
    [MP_FULL_LABEL] = { "MP_Size", "FullSizeLabel", ORG_PAGE },
    [MP_SIZE_TEXT] = { "MP_Size", "DescText", ORG_PAGE },
    [MP_PLAY] = { "MP_Size", "PlaySizeText", ORG_PAGE },
    [MP_FULL] = { "MP_Size", "FullSizeText", ORG_PAGE },
    [MP_LS_LABEL] = { "MP_LoadScreen", "GraphicLabel", ORG_PAGE },
    [MP_LS_DEFAULT] = { "MP_LoadScreen", "DefaultRadio", ORG_PAGE },
    [MP_LS_CUSTOM] = { "MP_LoadScreen", "CustomRadio", ORG_PAGE },
    [MP_LS_CUSTOM_MENU] = { "MP_LoadScreen", "CustomMenu", ORG_PAGE },
    [MP_LS_IMPORT] = { "MP_LoadScreen", "ImportRadio", ORG_PAGE },
    [MP_LS_IMPORT_MENU] = { "MP_LoadScreen", "ImportMenu", ORG_PAGE },
    [MP_LS_TITLE_LABEL] = { "MP_LoadScreen", "TitleLabel", ORG_PAGE },
    [MP_LS_TITLE] = { "MP_LoadScreen", "TitleEdit", ORG_PAGE },
    [MP_LS_SUB_LABEL] = { "MP_LoadScreen", "SubtitleLabel", ORG_PAGE },
    [MP_LS_SUB] = { "MP_LoadScreen", "SubtitleEdit", ORG_PAGE },
    [MP_LS_TEXT_LABEL] = { "MP_LoadScreen", "TextLabel", ORG_PAGE },
    [MP_LS_TEXT] = { "MP_LoadScreen", "TextEdit", ORG_PAGE },
    [MP_PR_LABEL] = { "MP_Prologue", "GraphicLabel", ORG_PAGE },
    [MP_PR_DEFAULT] = { "MP_Prologue", "DefaultRadio", ORG_PAGE },
    [MP_PR_CUSTOM] = { "MP_Prologue", "CustomRadio", ORG_PAGE },
    [MP_PR_CUSTOM_MENU] = { "MP_Prologue", "CustomMenu", ORG_PAGE },
    [MP_PR_TITLE_LABEL] = { "MP_Prologue", "TitleLabel", ORG_PAGE },
    [MP_PR_TITLE] = { "MP_Prologue", "TitleEdit", ORG_PAGE },
    [MP_PR_SUB_LABEL] = { "MP_Prologue", "SubtitleLabel", ORG_PAGE },
    [MP_PR_SUB] = { "MP_Prologue", "SubtitleEdit", ORG_PAGE },
    [MP_PR_TEXT_LABEL] = { "MP_Prologue", "TextLabel", ORG_PAGE },
    [MP_PR_TEXT] = { "MP_Prologue", "TextEdit", ORG_PAGE },
};

static struct {
    cstring_t section, key;
} const ed_mp_values[MPV_COUNT] = {
    [MPV_CHECK_H] = { "MP_Options", "CheckH" },
    [MPV_CHECKS_H] = { "MP_Options", "ChecksTotalH" },
    [MPV_IMAGE] = { "MP_Size", "ImageSize" },
    [MPV_ARROW] = { "MP_Size", "ArrowSize" },
    [MPV_ARROW_GAP] = { "MP_Size", "ArrowSpace" },
};

static cstring_t const ed_mp_keys[P_COUNT] = {
    [P_TAB_DESC] = "WESTRING_MAPTAB_DESCRIPTION",
    [P_TAB_OPTIONS] = "WESTRING_MAPTAB_OPTIONS",
    [P_TAB_SIZE] = "WESTRING_MAPTAB_SIZE",
    [P_TAB_LOAD] = "WESTRING_MAPTAB_LOADSCREEN",
    [P_TAB_PROLOGUE] = "WESTRING_MAPTAB_PROLOGUE",
    [P_RESET_DESC] = "WESTRING_MAPTAB_DESCRIPTION_RESET",
    [P_RESET_OPTIONS] = "WESTRING_MAPTAB_OPTIONS_RESET",
    [P_RESET_SIZE] = "WESTRING_MAPTAB_SIZE_RESET",
    [P_RESET_LOAD] = "WESTRING_MAPTAB_LOADSCREEN_RESET",
    [P_RESET_PROLOGUE] = "WESTRING_MAPTAB_PROLOGUE_RESET",
    [P_NAME] = "WESTRING_NAME",
    [P_SUGGESTED] = "WESTRING_SUGGESTEDPLAYERS",
    [P_DESC] = "WESTRING_DESCRIPTION",
    [P_AUTHOR] = "WESTRING_AUTHOR",
    [P_EXPANSION] = "WESTRING_MAPDESC_EXPANSION",
    [P_MAPVERSION] = "WESTRING_MAPVERSION",
    [P_EDITORVERSION] = "WESTRING_MAPEDITORVERSION",
    [P_OPTIONS] = "WESTRING_MAPOPTIONS",
    [P_FLAG_HIDEMINIMAP] = "WESTRING_MAPFLAG_HIDEMINIMAP",
    [P_FLAG_DARKMASK] = "WESTRING_MAPFLAG_USEDARKMASK",
    [P_FLAG_CLIFFWAVES] = "WESTRING_MAPFLAG_CLIFFWAVES",
    [P_FLAG_ROLLINGWAVES] = "WESTRING_MAPFLAG_ROLLINGWAVES",
    [P_FLAG_ITEMCLASS] = "WESTRING_MAPFLAG_USEITEMCLASS",
    [P_USEFOG] = "WESTRING_MAPOPTIONS_USEFOG",
    [P_FOGSTYLE] = "WESTRING_MAPOPTIONS_FOGSTYLE",
    [P_FOGZSTART] = "WESTRING_MAPOPTIONS_FOGZSTART",
    [P_FOGZEND] = "WESTRING_MAPOPTIONS_FOGZEND",
    [P_FOGDENSITY] = "WESTRING_MAPOPTIONS_FOGDENSITY",
    [P_FOGCOLOR] = "WESTRING_MAPOPTIONS_FOGCOLOR",
    [P_SETFOGCOLOR] = "WESTRING_MAPOPTIONS_SETFOGCOLOR",
    [P_FOG_LINEAR] = "WESTRING_FOGSTYLE_LINEAR",
    [P_FOG_EXP1] = "WESTRING_FOGSTYLE_EXP1",
    [P_FOG_EXP2] = "WESTRING_FOGSTYLE_EXP2",
    [P_USEWEATHER] = "WESTRING_MAPOPTIONS_USEWEATHER",
    [P_SOUNDENV] = "WESTRING_MAPOPTIONS_SOUNDENV",
    [P_LIGHTENV] = "WESTRING_MAPOPTIONS_LIGHTENV",
    [P_WATERCOLOR] = "WESTRING_MAPOPTIONS_WATERCOLOR",
    [P_WATERCOLOR_SET] = "WESTRING_MAPOPTIONS_WATERCOLOR_SET",
    [P_GAMEDATASET] = "WESTRING_MAPOPTIONS_GAMEDATASET",
    [P_DATASET_DEFAULT] = "WESTRING_GAMEDATASET_DEFAULT",
    [P_DATASET_CUSTOM] = "WESTRING_GAMEDATASET_CUSTOM_V1",
    [P_DATASET_MELEE] = "WESTRING_GAMEDATASET_MELEE_V1",
    [P_MODIFYCAMERABOUNDS] = "WESTRING_MODIFYCAMERABOUNDS",
    [P_MODIFYMAPBOUNDS] = "WESTRING_MODIFYMAPBOUNDS",
    [P_MAPSIZE] = "WESTRING_MAPSIZE",
    [P_SIZE] = "WESTRING_SIZE",
    [P_PLAYABLE] = "WESTRING_PLAYABLE",
    [P_FULL] = "WESTRING_FULL",
    [P_ADJUST_ADD] = "WESTRING_CAMERABOUNDSADJUST_ADD",
    [P_ADJUST_SUB] = "WESTRING_CAMERABOUNDSADJUST_SUB",
    [P_LS_GRAPHIC] = "WESTRING_LOADSCREEN_GRAPHIC",
    [P_LS_DEFAULT] = "WESTRING_LOADSCREEN_USEDEFAULT",
    [P_LS_CAMPAIGN] = "WESTRING_LOADSCREEN_USECAMPAIGN",
    [P_LS_IMPORT] = "WESTRING_LOADSCREEN_USEIMPORT",
    [P_LS_TITLE] = "WESTRING_LOADSCREEN_TITLE",
    [P_LS_SUBTITLE] = "WESTRING_LOADSCREEN_SUBTITLE",
    [P_LS_TEXT] = "WESTRING_LOADSCREEN_TEXT",
    [P_PR_GRAPHIC] = "WESTRING_PROLOGUE_GRAPHIC",
    [P_PR_DEFAULT] = "WESTRING_PROLOGUE_USEDEFAULT",
    [P_PR_CAMPAIGN] = "WESTRING_PROLOGUE_USECAMPAIGN",
    [P_PR_TITLE] = "WESTRING_PROLOGUE_TITLE",
    [P_PR_SUBTITLE] = "WESTRING_PROLOGUE_SUBTITLE",
    [P_PR_TEXT] = "WESTRING_PROLOGUE_TEXT",
};

edPropsData_t edp;

/* A [LoadingScreens] or [PrologueScreens] row, "expansion,WESTRING_KEY,sequence,model"; false, logged, when it is
 * not. */
static bool Ed_ScreenRow(stbIniCache_t const *strings, cstring_t section, cstring_t key, cstring_t row, edScreen_t *s) {
    char name[ED_MAX_STRING];
    uint32_t seq;
    if (!row || sscanf(row, "%u , %159[^,] , %u , %255[^\r\n]", &s->tft, name, &seq, s->model) != 4)
        return fprintf(stderr, "editor: UI\\WorldEditData.txt's [%s] %s is not N,KEY,N,model\n", section, key), false;
    Ed_Resolve(strings, name, s->name);
    return true;
}

/* A section's NumScreens rows, "00" up; the count read. */
static uint32_t Ed_LoadScreens(stbIniCache_t const *ini, stbIniCache_t const *strings, cstring_t section,
                               edScreen_t *out, uint32_t max) {
    cstring_t const num = Stb_IniCacheFind(ini, section, "NumScreens");
    uint32_t const want = num ? (uint32_t)atoi(num) : 0, n = MIN(want, max);
    uint32_t count = 0;
    if (!num) fprintf(stderr, "editor: UI\\WorldEditData.txt has no NumScreens in [%s]\n", section);
    if (want > max) fprintf(stderr, "editor: [%s] has %u screens; the dialog lists %u\n", section, want, max);
    FOR_LOOP(i, n) {
        char key[ED_PROPS_KEY];
        snprintf(key, sizeof(key), "%02u", i);
        if (Ed_ScreenRow(strings, section, key, Stb_IniCacheFind(ini, section, key), &out[count])) count++;
    }
    return count;
}

/* [MapSizes]: NumSizes rows "SizeNN=area,WESTRING_KEY", the playable area each name goes up to. */
static void Ed_LoadSizes(stbIniCache_t const *ini, stbIniCache_t const *strings) {
    cstring_t const num = Stb_IniCacheFind(ini, "MapSizes", "NumSizes");
    uint32_t const n = MIN(num ? (uint32_t)atoi(num) : 0, ED_MAX_CHOICES);
    if (!num) fprintf(stderr, "editor: UI\\WorldEditData.txt has no NumSizes in [MapSizes]\n");
    FOR_LOOP(i, n) {
        char key[ED_PROPS_KEY], name[ED_MAX_STRING];
        edChoice_t *c = &edp.sizes[edp.num_sizes];
        snprintf(key, sizeof(key), "Size%02u", i);
        cstring_t const row = Stb_IniCacheFind(ini, "MapSizes", key);
        if (!row || sscanf(row, "%u , %159[^\r\n]", &c->value, name) != 2)
            fprintf(stderr, "editor: [MapSizes] %s is not area,KEY: %s\n", key, row ? row : "(missing)");
        else Ed_Resolve(strings, name, c->name), edp.num_sizes++;
    }
}

/* [SoundEnvironment]: the sound environment each tileset's letter starts with, in the file's order. */
static void Ed_LoadSoundDefaults(stbIniCache_t const *ini) {
    stbIniPair_t *rows;
    uint32_t const n = Stb_IniCacheKeys(ini, "SoundEnvironment", &rows);
    if (!n) fprintf(stderr, "editor: UI\\WorldEditData.txt has no rows in [SoundEnvironment]\n");
    FOR_LOOP(i, MIN(n, ED_MAX_CHOICES)) {
        edChoice_t *c = &edp.defaults[edp.num_defaults++];
        c->value = (uint8_t)rows[i].key[0];
        snprintf(c->id, sizeof(c->id), "%s", rows[i].value);
    }
    free(rows);
}

/* A [WorldEditColors] colour, "A,R,G,B"; clear, logged, when the file lacks it. */
static struct nk_color Ed_Color(stbIniCache_t const *ini, cstring_t key) {
    cstring_t const v = Stb_IniCacheFind(ini, "WorldEditColors", key);
    uint32_t c[4] = { 0 };
    if (!v || sscanf(v, "%u , %u , %u , %u", &c[0], &c[1], &c[2], &c[3]) != 4)
        fprintf(stderr, "editor: UI\\WorldEditData.txt has no %s A,R,G,B in [WorldEditColors]\n", key);
    return nk_rgba((int)c[1], (int)c[2], (int)c[3], (int)c[0]);
}

static void Ed_LoadPropsData(stbIniCache_t const *strings) {
    char *text = Ed_ReadText("UI\\WorldEditData.txt");
    stbIniCache_t ini = { 0 };
    if (!text || !Stb_IniCacheLoadBuffer(&ini, text)) return free(text);
    edp.num_screens = Ed_LoadScreens(&ini, strings, "LoadingScreens", edp.screens, ED_MAX_SCREENS);
    edp.num_prologues = Ed_LoadScreens(&ini, strings, "PrologueScreens", edp.prologues, ED_MAX_CHOICES);
    Ed_LoadSizes(&ini, strings);
    Ed_LoadSoundDefaults(&ini);
    edp.border = Ed_Color(&ini, "MapSizeDlg_BorderOverlay"), edp.camera = Ed_Color(&ini, "MapSizeDlg_CameraBounds");
    Stb_IniCacheFree(&ini);
    free(text);
}

/* The weather effects and the sound environments the Options page offers, named from the strings. */
static void Ed_LoadPropsTables(stbIniCache_t const *strings) {
    edWeatherRow_t *weather = NULL;
    edSoundRow_t *sounds = NULL;
    uint32_t const nw = Ed_LoadSlk("TerrainArt\\Weather.slk", ed_weather_schema, (void **)&weather, sizeof(*weather));
    uint32_t const ns = Ed_LoadSlk("UI\\SoundInfo\\EnvironmentSounds.slk", ed_sound_schema, (void **)&sounds,
                                   sizeof(*sounds));
    FOR_LOOP(i, MIN(nw, ED_MAX_CHOICES)) {
        edChoice_t *c = &edp.weather[edp.num_weather++];
        c->value = weather[i].id;
        if (weather[i].name) Ed_Resolve(strings, weather[i].name, c->name);
        else snprintf(c->name, sizeof(c->name), "%.4s", (char const *)&weather[i].id);
    }
    FOR_LOOP(i, MIN(ns, ED_MAX_CHOICES)) {
        edChoice_t *c = &edp.sounds[edp.num_sounds];
        if (!sounds[i].id) continue;
        snprintf(c->id, sizeof(c->id), "%s", sounds[i].id), edp.num_sounds++;
        if (sounds[i].name) Ed_Resolve(strings, sounds[i].name, c->name);
        else snprintf(c->name, sizeof(c->name), "%s", sounds[i].id);
    }
    if (nw > ED_MAX_CHOICES || ns > ED_MAX_CHOICES)
        fprintf(stderr, "editor: Weather.slk or EnvironmentSounds.slk has more than %d rows\n", ED_MAX_CHOICES);
    FS_SLKFreeRows(ed_weather_schema, weather, nw, sizeof(*weather));
    FS_SLKFreeRows(ed_sound_schema, sounds, ns, sizeof(*sounds));
}

/* The dialog's parts and numbers from UI\WorldEditLayout.txt, each part's origin added; one the file lacks is logged
 * and stays 0. */
static void Ed_LoadPropsLayout(void) {
    char *text = Ed_ReadText("UI\\WorldEditLayout.txt");
    stbIniCache_t ini = { 0 };
    if (!text || !Stb_IniCacheLoadBuffer(&ini, text)) return free(text);
    FOR_LOOP(p, MP_COUNT) {
        char key[ED_MAX_STRING];
        edRect_t *r = &edp.parts[p];
        snprintf(key, sizeof(key), "%s_Pos", ed_mp_parts[p].key);
        cstring_t const pos = Stb_IniCacheFind(&ini, ed_mp_parts[p].section, key);
        snprintf(key, sizeof(key), "%s_Size", ed_mp_parts[p].key);
        cstring_t const size = Stb_IniCacheFind(&ini, ed_mp_parts[p].section, key);
        if (pos) sscanf(pos, "%d , %d", &r->x, &r->y);
        if (size) sscanf(size, "%d , %d", &r->w, &r->h);
        if (!pos && !size)
            fprintf(stderr, "editor: UI\\WorldEditLayout.txt has no %s_Pos or _Size in [%s]\n", ed_mp_parts[p].key,
                    ed_mp_parts[p].section);
    }
    FOR_LOOP(v, MPV_COUNT) {
        cstring_t const value = Stb_IniCacheFind(&ini, ed_mp_values[v].section, ed_mp_values[v].key);
        edp.values[v] = value ? atoi(value) : 0;
        if (!value)
            fprintf(stderr, "editor: UI\\WorldEditLayout.txt has no %s in [%s]\n", ed_mp_values[v].key,
                    ed_mp_values[v].section);
    }
    edRect_t const pane = edp.parts[MP_PANE], checks = edp.parts[MP_CHECKS], fog = edp.parts[MP_FOG_BASE];
    FOR_LOOP(p, MP_COUNT) {
        edOrigin_t const org = ed_mp_parts[p].org;
        edRect_t *r = &edp.parts[p];
        if (org >= ORG_PAGE) r->x += pane.x, r->y += pane.y;
        if (org >= ORG_FLAGS) r->y += checks.y + edp.values[MPV_CHECKS_H];
        if (org >= ORG_FOG) r->x += fog.x, r->y += fog.y;
    }
    Stb_IniCacheFree(&ini);
    free(text);
}

/* Everything the dialog shows from World Editor's data; called with the strings open (ed_we.c's Ed_LoadStrings), after
 * [TileSets], whose names the light environments are. */
void Ed_LoadProps(stbIniCache_t const *strings) {
    memset(&edp, 0, sizeof(edp));
    FOR_LOOP(s, P_COUNT) Ed_Resolve(strings, ed_mp_keys[s], edp.text[s]);
    Ed_LoadPropsLayout();
    Ed_LoadPropsData(strings);
    Ed_LoadPropsTables(strings);
}

