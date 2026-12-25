/* All that a map can bring is named for the clients while the map loads (#2207). A model, a picture, a sound and a name
 * used to reach every client with its first use. A client that read them learned of the first Hero an opponent trained,
 * of a tree that Blight reached and of the race a random opponent got. A first use now sends nothing.
 *
 * Every name here but the fonts is later (gameMediaRequest_t): a client loads the file when it first shows it. Nothing
 * here depends on the players' races or on random units, so every client of every game on a map gets one list in one
 * order.
 *
 * TODO: a path or a text that a script puts together is not known ahead. Its name still comes with its first use.
 * docs/architecture/named-media.md has the sources, their sizes and what is left out. */
#include "core/map_media.h"
#include "core/g_strings.h"
#include "common/asset_names.h"
#include "games/warcraft-3/common/attach_words.h"
#include "games/warcraft-3/common/w3_models.h"
#include "hud/hover_label.h"
#include "hud/hud_utils.h"
#include "hud/upkeep_notice.h"
#include "script/jass_item_text.h"
#include "script/texttag.h"
#include "units/effect_draw.h"
#include "units/hero_names.h"
#include "units/unit_model.h"

/* What is named, each kind in a pool of its own. */
typedef enum {
    NAME_MODEL,
    NAME_PICTURE,
    NAME_SOUND,
    NAME_TEXT,
    NAME_KINDS,
} nameKind_t;

static uint32_t const name_pools[NAME_KINDS] = { MAX_MODELS, MAX_IMAGES, MAX_SOUNDS, CS_MAX_NAMES };
static bool name_full[NAME_KINDS];

/* Art that the code names itself and no table holds, and the keys the HUD writes where others name a file: the server
 * looks a key up in the skin for each client. */
static cstring_t const code_art[] = {
    "Abilities\\Weapons\\SearingArrow\\Missile.mdl",
    "Doodads\\Northrend\\Props\\NorthrendTombstone\\NorthrendTombStone0.mdx",
    "ReplaceableTextures\\CommandButtons\\BTNFeedback.blp",
    "ReplaceableTextures\\CommandButtons\\BTNTrueshotAura.blp",
    "Textures\\Black32.blp",
    "Textures\\white.blp",
    "UI\\Feedback\\HPBarConsoleSmall\\human-statbar-edge.blp",
    "UI\\Widgets\\Console\\Human\\CommandButton\\human-multipleselection-border.blp",
};
static cstring_t const hud_keys[] = {
    "ToolTipGoldIcon", "ToolTipLumberIcon", "ToolTipManaIcon", "ToolTipSupplyIcon", "ToolTipBackground", "ToolTipBorder",
    "SimpleBuildTimeIndicator", "SimpleBuildTimeIndicatorBorder", "SimpleHpBarConsole", "SimpleHpBarConsoleSmall",
    "SimpleManaBarConsole", "SimpleManaBarConsoleSmall",
};

/* An eighth of each pool stays free for the names that only play brings. */
static void name_one(nameKind_t kind, cstring_t name) {
    uint32_t number;
    if (name_full[kind] || !name || (kind != NAME_TEXT && !W3_AssetPath(name))) return;
    switch (kind) {
    case NAME_MODEL: number = (uint32_t)G_RegisterModel(name); break;
    case NAME_PICTURE: number = (uint32_t)G_LaterImage(UI_ResolveTextureAlias(name)); break;
    case NAME_SOUND: number = (uint32_t)G_LaterSound(name); break;
    default: number = G_NameConfigstring(name);
    }
    if (number < name_pools[kind] / 8 * 7) return;
    name_full[kind] = true;
    fprintf(stderr, "WC3 map: %u %s are named. Its others are named in play, from \"%s\" on.\n", number,
            ((cstring_t[NAME_KINDS]){ "models", "pictures", "sounds", "texts" })[kind], name);
}

/* A picture, and the dark one that a command button shows while it cannot be used (UI_SetDisabledIcon). */
static void name_picture(cstring_t path) {
    cstring_t const dark = Theme_String("CommandButtonDisabledArtPath", NULL), base = strrchr(path, '\\');
    PATHSTR twin;
    name_one(NAME_PICTURE, path);
    if (dark && snprintf(twin, sizeof(twin), "%sDIS%s", dark, base ? base + 1 : path) < (int)sizeof(twin) &&
        Game_FileExists(twin))
        name_one(NAME_PICTURE, twin);
}

/* A name of the data or of a script that is a file by its ending. A model may come without one. */
static void name_file(cstring_t name, size_t len) {
    static struct { cstring_t ending; nameKind_t kind; } const endings[] = {
        { ".mdl", NAME_MODEL },
        { ".mdx", NAME_MODEL },
        { ".blp", NAME_PICTURE },
        { ".tga", NAME_PICTURE },
        { ".wav", NAME_SOUND },
        { ".mp3", NAME_SOUND },
    };
    PATHSTR path, model;
    while (len && strchr(" \"", *name)) name++, len--;
    while (len && strchr(" \"", name[len - 1])) len--;
    if (!len || len >= sizeof(path)) return;
    memcpy(path, name, len), path[len] = '\0';
    cstring_t const ending = strrchr(path, '.');
    if (!ending) {
        if (strchr(path, '\\') && snprintf(model, sizeof(model), "%s.mdx", path) < (int)sizeof(model) && Game_FileExists(model))
            name_one(NAME_MODEL, model);
        return;
    }
    FOR_LOOP(i, sizeof(endings) / sizeof(*endings)) {
        if (strcasecmp(ending, endings[i].ending)) continue;
        if (endings[i].kind == NAME_PICTURE) name_picture(path);
        else name_one(endings[i].kind, path);
    }
}

/* Whether a text is the name of a point on a unit's model: "overhead", the data's "hand,left", a script's "hand left". */
static bool names_point(cstring_t text) {
    size_t len;
    if (!*text) return false;
    for (; *text; text += len, text += strspn(text, " ,")) {
        len = strcspn(text, " ,");
        if (len < WC3_ATTACH_KEY || WC3_AttachWord(text, false) < 0) return false;
    }
    return true;
}

/* One value of the data, which may be a list, or one text of a script. */
static void name_value(cstring_t text, bool script) {
    if (!text) return;
    if (names_point(text)) {
        G_NameSocket(text, script ? SOCKET_SCRIPT : SOCKET_DATA);
        if (!script) G_NameSocket(text, SOCKET_DATA_ONE);
        return;
    }
    for (size_t len; *text; text += len, text += *text == ',') {
        len = strcspn(text, ",");
        name_file(text, len);
    }
}

static void visit_value(cstring_t section, cstring_t key, cstring_t value, void *context) { name_value(value, false); }

/* The game's constants hold the height of each text that rises over a unit, too. A font is not left for later: the first
 * "+10" or "miss" would wait for its letters. */
static void visit_misc(cstring_t section, cstring_t key, cstring_t value, void *context) {
    static char const height[] = "TextHeight";
    size_t const len = strlen(key), end = sizeof(height) - 1;
    if (len > end && !strcmp(key + len - end, height)) G_RisingTextFont((float)atof(value));
    name_value(value, false);
}

/* The texts among the values that a map's Object Editor changed. */
static void name_edits(unitData_t const *types, uint32_t count) {
    FOR_LOOP(i, count)
        FOR_LOOP(j, types[i].numbeOfModifications)
            if (UnitModificationString(types[i].modifications + j)) name_value(types[i].modifications[j].data, false);
}

static void name_unit(uint32_t type) {
    UnitUI_t const *ui = G_UnitUI(type);
    G_UnitModel(ui);
    G_LoadShadowTexture(ui->unitShadowTexture, true);
    G_LoadShadowTexture(ui->buildingShadowTexture, false);
    M_LoadUberSplat(ui->groundTexture);
    G_UnitDeathSound(ui);
    name_one(NAME_TEXT, G_UnitName(type));
    G_NameHeroes(type);
}

static void name_item(uint32_t type) {
    name_one(NAME_MODEL, G_ItemData(type)->file);
    name_one(NAME_TEXT, G_ItemScriptText(type, ITEM_TEXT_NAME));
}

/* The map's own trees and gates are among them. They are asked for as they are placed, before the game begins. */
static void name_destructable(uint32_t type) {
    static edict_t sample; /* G_DestructableName reads an entity's row */
    DestructableData_t const *row = sample.data.DestructableData = G_DestructableData(type);
    PATHSTR path;
    FOR_LOOP(i, MAX(1, row->numVar))
        if (W3_ObjectModel(&(w3ObjectModel_t){ row->dir, row->file, row->numVar, i }, NULL, path, sizeof(path)))
            name_one(NAME_MODEL, path);
    name_one(NAME_MODEL, row->portraitmodel);
    name_one(NAME_PICTURE, row->textureFile);
    if (W3_AssetPath(row->textureFile) && snprintf(path, sizeof(path), "%sBlight.blp", row->textureFile) < (int)sizeof(path) &&
        Game_FileExists(path))
        name_one(NAME_PICTURE, path);
    G_LoadShadowTexture(row->shadow, false);
    name_one(NAME_TEXT, G_DestructableName(&sample, path, sizeof(path)));
}

/* The next string of a JASS text without its escapes, which end after it; NULL after the last one. A comment or a rawcode
 * may hold a quote of its own. */
static cstring_t next_string(cstring_t at, string_t out, size_t size) {
    size_t len = 0;
    while (*at && *at != '"') {
        if (at[0] == '/' && at[1] == '/') at += strcspn(at, "\r\n");
        else if (*at != '\'') at++;
        else at += 1 + strcspn(at + 1, "'\r\n"), at += *at == '\'';
    }
    if (!*at) return NULL;
    for (at++; *at && *at != '"'; at++) {
        if (*at == '\\' && at[1]) at++;
        if (len + 1 < size) out[len++] = *at;
    }
    out[len] = '\0';
    return *at ? at + 1 : at;
}

static void name_script(cstring_t source) {
    PATHSTR text;
    while (source && (source = next_string(source, text, sizeof(text)))) name_value(text, true);
}

void G_NameMapMedia(void) {
    mapInfo_t const *info = level.mapinfo;
    uint32_t size, count;
    ItemData_t const *items = G_ItemDataRows(&count);

    memset(name_full, 0, sizeof(name_full));
    G_NameSocket("", SOCKET_DATA);
    G_VisitProfiles(visit_value, NULL);
    Stb_IniCacheVisit(&game.config.theme, visit_value, NULL);
    Stb_IniCacheVisit(&game.config.map_skin, visit_value, NULL);
    Stb_IniCacheVisit(&game.config.misc, visit_misc, NULL);
    FOR_LOOP(i, sizeof(code_art) / sizeof(*code_art)) name_file(code_art[i], strlen(code_art[i]));
    FOR_LOOP(i, sizeof(hud_keys) / sizeof(*hud_keys)) name_one(NAME_PICTURE, hud_keys[i]);
    UI_UpkeepNoticeFont();

    FOR_LOOP(i, g_UnitUICount) name_unit(g_UnitUI[i].id);
    FOR_LOOP(i, info->num_userCreatedUnits) name_unit(info->userCreatedUnits[i].newUnitID);
    FOR_LOOP(i, count) name_item(items[i].id);
    FOR_LOOP(i, info->num_userCreatedItems) name_item(info->userCreatedItems[i].newUnitID);
    G_LoadShadowTexture(Stb_IniCacheFind(&game.config.misc, "Misc", "ItemShadowFile"), false);
    FOR_LOOP(i, g_DestructableDataCount) name_destructable(g_DestructableData[i].id);
    FOR_LOOP(i, info->num_userCreatedDestructables) name_destructable(info->userCreatedDestructables[i].newUnitID);
    FOR_LOOP(i, g_UberSplatDataCount) M_LoadUberSplat(GetClassName(g_UberSplatData[i].id));

    name_edits(info->originalUnits, info->num_originalUnits);
    name_edits(info->userCreatedUnits, info->num_userCreatedUnits);
    name_edits(info->originalItems, info->num_originalItems);
    name_edits(info->userCreatedItems, info->num_userCreatedItems);
    name_edits(info->originalAbilities, info->num_originalAbilities);
    name_edits(info->userCreatedAbilities, info->num_userCreatedAbilities);
    name_edits(info->originalDestructables, info->num_originalDestructables);
    name_edits(info->userCreatedDestructables, info->num_userCreatedDestructables);
    name_edits(info->originalDoodads, info->num_originalDoodads);
    name_edits(info->userCreatedDoodads, info->num_userCreatedDoodads);
    name_edits(info->originalBuffs, info->num_originalBuffs);
    name_edits(info->userCreatedBuffs, info->num_userCreatedBuffs);
    name_edits(info->originalUpgrades, info->num_originalUpgrades);
    name_edits(info->userCreatedUpgrades, info->num_userCreatedUpgrades);

    string_t const library = Game_ReadFile("Scripts\\Blizzard.j", &size);
    name_script(library);
    if (library) gi.MemFree(library);
    name_script(info->mapscript);

    G_NameSounds();
    FOR_LOOP(i, PLAYER_NEUTRAL_AGGRESSIVE) UI_NameHoverOwner(i); /* last: a player's name may be in more than one of them */
}
