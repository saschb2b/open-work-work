/*
 * g_custom_keys.c — CustomKeys.txt: the player's own hotkeys, button positions and tips
 * (docs/games/warcraft-3/custom-keys.md).
 *
 * 1.29.2 reads Documents\Warcraft III\CustomKeyBindings\CustomKeys.txt when the Gameplay option Custom Keyboard
 * Shortcuts is on: [rawcode] sections of units, abilities, upgrades and the Cmd* commands set eleven profile keys,
 * and a map's own edit of a key still wins, field by field. Each map load reads <home>/CustomKeyBindings/
 * CustomKeys.txt, else CustomKeys.txt beside the data, when cl_custom_keys is on. FindConfigValue asks it after the
 * map's edits and before the profile files; a unit's button asks G_CustomKeyUnitText. The file is this machine's, so
 * it answers only while the HUD is written for a player who plays here (gi.ClientIsLocal).
 */
#include "g_local.h"
#include "hud/hud_local.h"

#define CUSTOM_KEYS_HOME "CustomKeyBindings/CustomKeys.txt" // under <home>, as retail's Documents\Warcraft III\...
#define CUSTOM_KEYS_DATA "CustomKeys.txt" // beside the Warcraft III data, where releases before 1.28 read it
#define CUSTOM_KEYS_ESCAPE "512" // CustomKeyInfo.txt's key code for Esc, which every Cancel button already answers

/* What a key's value is checked as before it is kept. */
typedef enum {
    CUSTOM_KEY_HOTKEY, /* one character, or a comma list of one per level; 512 is Esc */
    CUSTOM_KEY_POS,    /* x,y with x 0..3 and y 0..2 */
    CUSTOM_KEY_TIP,    /* any text */
} customKeyKind_t;

/* The keys CustomKeyInfo.txt lists; the profile files spell some with another case (UnButtonpos), and lookups ignore
 * case. */
typedef struct {
    cstring_t key;
    customKeyKind_t kind;
} customKeyField_t;

/* One read of a file: the kept lines as text for Stb_IniCacheLoadBuffer, the section being written and whether the
 * data knows it. */
typedef struct {
    char *out;
    size_t at, size;
    char section[64];
    bool known;
    uint32_t kept;
} customKeysRead_t;

static customKeyField_t const custom_key_fields[] = {
    { "Hotkey", CUSTOM_KEY_HOTKEY },
    { "Unhotkey", CUSTOM_KEY_HOTKEY },
    { "Researchhotkey", CUSTOM_KEY_HOTKEY },
    { "Buttonpos", CUSTOM_KEY_POS },
    { "Unbuttonpos", CUSTOM_KEY_POS },
    { "Researchbuttonpos", CUSTOM_KEY_POS },
    { "Tip", CUSTOM_KEY_TIP },
    { "Untip", CUSTOM_KEY_TIP },
    { "Researchtip", CUSTOM_KEY_TIP },
    { "Revivetip", CUSTOM_KEY_TIP },
    { "Awakentip", CUSTOM_KEY_TIP },
};

static stbIniCache_t custom_keys; /* the kept lines; empty when the option is off or there is no file */
static bool custom_keys_on; /* cl_custom_keys when the map loaded: the option takes effect at the next map */

static customKeyField_t const *CustomKeyField(cstring_t key) {
    FOR_LOOP(i, sizeof(custom_key_fields) / sizeof(*custom_key_fields))
        if (!strcasecmp(custom_key_fields[i].key, key)) return &custom_key_fields[i];
    return NULL;
}

/* Why a value cannot be kept, NULL when it can. A hotkey list's elements are each one character: a longer one is a
 * key code, and a command button carries a character; Esc (512) is already every Cancel button's. */
static cstring_t CustomKeyProblem(customKeyField_t const *field, cstring_t value) {
    int x, y, end = 0;
    if (field->kind == CUSTOM_KEY_POS)
        return sscanf(value, "%d,%d%n", &x, &y, &end) == 2 && !value[end] && x >= 0 && x < COMMAND_CARD_COLUMNS &&
               y >= 0 && y < COMMAND_CARD_ROWS ? NULL : "is no x,y on the 4 by 3 card";
    if (field->kind != CUSTOM_KEY_HOTKEY || !strcmp(value, CUSTOM_KEYS_ESCAPE)) return NULL;
    for (cstring_t p = value; *p; p++)
        if (*p != ',' && p[1] && p[1] != ',') return "is a key code a command button cannot carry";
    return NULL;
}

static void CustomKeysWrite(customKeysRead_t *read, cstring_t format, cstring_t a, cstring_t b) {
    int const wrote = snprintf(read->out + read->at, read->size - read->at, format, a, b);
    if (wrote > 0 && (size_t)wrote < read->size - read->at) read->at += (size_t)wrote;
}

/* One key = value line of the file: kept with its section, or logged and dropped. */
static void CustomKeysVisit(cstring_t section, cstring_t key, cstring_t value, void *context) {
    customKeysRead_t *read = context;
    customKeyField_t const *field = CustomKeyField(key);
    cstring_t problem;
    if (strcmp(read->section, section)) {
        snprintf(read->section, sizeof(read->section), "%s", section);
        if (!(read->known = G_ProfileKnows(section)))
            fprintf(stderr, "CustomKeys.txt: [%s] names no unit, ability, upgrade or command; its keys are ignored\n", section);
        else CustomKeysWrite(read, "[%s]%s\n", section, "");
    }
    if (!read->known) return;
    problem = field ? CustomKeyProblem(field, value) : "is no key CustomKeys.txt sets";
    if (problem) {
        fprintf(stderr, "CustomKeys.txt: [%s] %s=%s %s; ignored\n", section, key, value, problem);
        return;
    }
    CustomKeysWrite(read, "%s=%s\n", key, field->kind == CUSTOM_KEY_HOTKEY && !strcmp(value, CUSTOM_KEYS_ESCAPE) ? "" : value);
    read->kept++;
}

/* The file's text in place of the last one's (NULL forgets it): the lines naming a known object and key with a
 * value the card can use are kept, the rest logged. Returns how many lines are kept. */
uint32_t G_SetCustomKeys(cstring_t text) {
    stbIniCache_t raw = { 0 };
    customKeysRead_t read = { .size = text ? 2 * strlen(text) + 64 : 0 };
    Stb_IniCacheFree(&custom_keys);
    if (!text || !Stb_IniCacheLoadBuffer(&raw, text)) return 0;
    if (!(read.out = malloc(read.size))) {
        fprintf(stderr, "CustomKeys.txt: out of memory for %u bytes\n", (unsigned)read.size);
        Stb_IniCacheFree(&raw);
        return 0;
    }
    read.out[0] = '\0';
    Stb_IniCacheVisit(&raw, CustomKeysVisit, &read);
    Stb_IniCacheFree(&raw);
    if (read.kept) Stb_IniCacheLoadBuffer(&custom_keys, read.out);
    free(read.out);
    return read.kept;
}

/* A file in the player's home, NULL when it is not there. */
static char *CustomKeysReadHome(cstring_t name) {
    PATHSTR path;
    FILE *f;
    long size;
    char *text = NULL;
    if (!Game_StoragePath(&gi, GAME_STORAGE_USER, GAME_STORAGE_READ, name, path, sizeof(path)) || !(f = fopen(path, "rb")))
        return NULL;
    if (!fseek(f, 0, SEEK_END) && (size = ftell(f)) >= 0 && !fseek(f, 0, SEEK_SET) && (text = malloc((size_t)size + 1))) {
        text[fread(text, 1, (size_t)size, f)] = '\0';
        fprintf(stderr, "CustomKeys.txt: reading %s\n", path);
    } else fprintf(stderr, "CustomKeys.txt: cannot read %s\n", path);
    fclose(f);
    return text;
}

/* At each map load: the file when Custom Keyboard Shortcuts is on, after the map's objects are known. */
void G_LoadCustomKeys(void) {
    uint32_t size = 0;
    char *home, *data, *text;
    if (!(custom_keys_on = atoi(gi.CvarString("cl_custom_keys", "0")) != 0)) {
        G_SetCustomKeys(NULL);
        return;
    }
    home = CustomKeysReadHome(CUSTOM_KEYS_HOME);
    data = home ? NULL : Game_ReadAsset(&gi, CUSTOM_KEYS_DATA, GAME_ASSET_READ, &size);
    if (data && (text = malloc(size + 1))) memcpy(text, data, size), text[size] = '\0';
    else text = home;
    if (data) gi.MemFree(data);
    if (!text) {
        fprintf(stderr, "CustomKeys.txt: Custom Keyboard Shortcuts is on but neither <home>/%s nor %s beside the data "
                        "is there\n", CUSTOM_KEYS_HOME, CUSTOM_KEYS_DATA);
        G_SetCustomKeys(NULL);
        return;
    }
    fprintf(stderr, "CustomKeys.txt: %u keys\n", G_SetCustomKeys(text));
    free(text);
}

/* The file's value of a key, whoever asks. */
cstring_t G_CustomKeyValue(cstring_t section, cstring_t key) {
    return custom_keys.source && CustomKeyField(key) ? Stb_IniCacheFind(&custom_keys, section, key) : NULL;
}

/* Whether the option was on at this map's load for a client's player: only one who plays on this machine, whose option
 * and file these are (the in-game Options' read-only row shows it). */
bool G_CustomKeysOn(gameClient_t const *client) {
    if (!custom_keys_on || !client) return false;
    FOR_LOOP(i, MAX_PLAYERS) if (g_edicts[i].client == client) return gi.ClientIsLocal(g_edicts + i);
    return false;
}

/* The file's value for the player the HUD is written for; NULL for anyone else, and outside HUD writing. */
cstring_t G_CustomKeyText(cstring_t section, cstring_t key) {
    return CustomKeyField(key) && G_CustomKeysOn(ui_current_client) ? G_CustomKeyValue(section, key) : NULL;
}

/* Whether the map edits a unit's field: its own record, else a custom unit's base's (whose edits it inherits). */
static bool CustomKeysMapEditsUnit(uint32_t id, uint32_t field) {
    mapInfo_t const *info = level.mapinfo;
    FOR_LOOP(depth, 2) {
        unitData_t const *record = NULL;
        FOR_LOOP(i, info ? info->num_userCreatedUnits : 0)
            if (info->userCreatedUnits[i].newUnitID == id) record = info->userCreatedUnits + i;
        FOR_LOOP(i, info && !record ? info->num_originalUnits : 0)
            if (info->originalUnits[i].originalUnitID == id) record = info->originalUnits + i;
        if (!record) return false;
        if (G_MapObjectMod(record, field, -1)) return true;
        if (!record->newUnitID) return false;
        id = record->originalUnitID;
    }
    return false;
}

/* A unit button's key (Hotkey, Tip, Revivetip, Awakentip; Buttonpos one coordinate at a time) from the file, unless
 * the map edits map_field: the unit's profile already holds the map's edits over the data, and measured in 1.29.2 a
 * map's ubpx with the file's Buttonpos puts the button at the map's x and the file's y. */
cstring_t G_CustomKeyUnitText(uint32_t unit, cstring_t key, uint32_t map_field) {
    char section[5] = { 0 };
    memcpy(section, &unit, 4);
    return !CustomKeysMapEditsUnit(unit, map_field) ? G_CustomKeyText(section, key) : NULL;
}
