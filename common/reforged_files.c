/*
 * reforged_files.c - picks the files of a Reforged install that stand in for classic ones (fs_reforged).
 *
 * On a classic map only art is taken: a model by its classic name, the pictures that model names, and the ground's. The
 * tables of the rules, scripts and maps stay the classic ones, so a game plays by the same rules with either art. A map
 * of Reforged's own campaign was written for its tables and scripts, and gets those (Reforged_SetMap).
 */
#include "reforged_files.h"
#include "reforged_tables.h"
#include "casc.h"
#include "common.h"
#include "mpq.h"
#include "sys_lock.h"
#include <strings.h>
#include <ctype.h>
#include <stdlib.h>

#define REFORGED_ART "war3.w3mod:_hd.w3mod:"
#define REFORGED_BASE "war3.w3mod:"
#define REFORGED_SPEECH "war3.w3mod:_locales/enus.w3mod:" /* TODO: the language of the classic install */
#define REFORGED_MAPS "Campaign\\"
#define REFORGED_BARE_MAX 1024 // models; Reforged 3.0.1 has about 800 that stay classic
#define MDX_TEXTURE_BYTES 268 // bytes; an entry of TEXS: replaceable id, name, flags
#define MDX_TEXTURE_NAME 260 // bytes; the name in it, closed by a 0
#define DDS_HEADER_BYTES 128 // bytes; magic and header, the blocks follow
#define DDS_FOURCC_AT 84 // byte offset of the compression's name in the header
#define DXT5_BLOCK_BYTES 16 // bytes; 4x4 texels
#define DXT5_ALPHA_BYTES 8 // bytes; the first half of a block

static struct {
    sysMutex_t lock;
    casc_t *casc;
    bool on, tried;
    uint64_t bare[REFORGED_BARE_MAX]; /* models known to stay classic */
    uint32_t num_bare;
    bool data; /* a map of Reforged's runs and reads its tables */
    PATHSTR map; /* its name, and the archive it is, held in memory; both under the lock */
    handle_t archive;
    void *bytes;
} reforged;

static casc_t *Reforged_Storage(void) {
    casc_t *casc;
    Sys_MutexLock(&reforged.lock);
    if (!reforged.tried) {
        cstring_t const dir = Cvar_String("fs_reforged_dir", BZ_REFORGED_DIR);
        reforged.tried = true;
        reforged.casc = Casc_Open(dir);
        if (reforged.casc) fprintf(stderr, "Reforged art: %u files in '%s'\n", Casc_Count(reforged.casc), dir);
        else fprintf(stderr, "Reforged art: no readable install in '%s', classic art stays\n", dir);
    }
    casc = reforged.casc;
    Sys_MutexUnlock(&reforged.lock);
    return casc;
}

bool Reforged_Active(void) { return reforged.on && Reforged_Storage(); }

static bool Reforged_IsMap(cstring_t name) {
    cstring_t const ext = strrchr(name, '.');
    return !strncasecmp(name, REFORGED_MAPS, 8) || !strncasecmp(name, "Campaign/", 9) ?
        ext && !strncasecmp(ext, ".w3", 3) : false;
}

/* The groups to draw, a bit each, with REFORGED_ANY. */
static uint32_t Reforged_Groups(void) {
    static cstring_t const names[REFORGED_GROUPS] = {
        [REFORGED_ENVIRONMENT] = "r_reforged_environment", [REFORGED_UNITS] = "r_reforged_units",
        [REFORGED_HEROES] = "r_reforged_heroes", [REFORGED_BUILDINGS] = "r_reforged_buildings",
        [REFORGED_ICONS] = "r_reforged_icons", [REFORGED_EFFECTS] = "r_reforged_effects",
    };
    uint32_t groups = REFORGED_ANY;
    if (!Reforged_Active()) return 0;
    FOR_LOOP(i, REFORGED_GROUPS) if (Cvar_Integer(names[i], 1)) groups |= 1u << i;
    return groups;
}

static void Reforged_Tell(cstring_t cvar, uint32_t value) {
    char text[16];
    snprintf(text, sizeof(text), "%u", (unsigned)value);
    if (strcmp(Cvar_String(cvar, "0"), text)) Cvar_Set(cvar, text);
}

/* An install that did not open is asked for again once the setting is switched on anew: its folder may be another. */
void Reforged_Apply(cstring_t map) {
    bool const next = Reforged_IsMap(map) && reforged.on; /* a mission leads to one that only the install has */
    bool const on = next || Cvar_Integer("fs_reforged", 0);
    if (reforged.data && !next) Reforged_SetMap(""); /* the mission that ends must not lend its tables to what loads next */
    if (on != reforged.on) {
        Sys_MutexLock(&reforged.lock);
        if (!reforged.casc) reforged.tried = false;
        reforged.on = on;
        Sys_MutexUnlock(&reforged.lock);
    }
    uint32_t const groups = Reforged_Groups();
    Reforged_Tell("r_reforged_groups", groups);
    Reforged_Tell("cl_reforged_hud", groups >> REFORGED_ICONS & 1);
}

static bool Reforged_HasPrefix(cstring_t name) {
    return !strncasecmp(name, "_hd", 3) && (name[3] == '\\' || name[3] == '/');
}

static size_t Reforged_Stem(cstring_t name) {
    cstring_t const dot = strrchr(name, '.');
    return dot && !strpbrk(dot, "\\/") ? (size_t)(dot - name) : strlen(name);
}

/* Models name their pictures .tif, .tga or .blp; the files are all .dds. */
static bool Reforged_IsPicture(cstring_t name) {
    static cstring_t const ends[] = { ".tif", ".tga", ".blp", ".dds" };
    FOR_LOOP(i, sizeof(ends) / sizeof(*ends)) if (!strcasecmp(name + Reforged_Stem(name), ends[i])) return true;
    return false;
}

bool Reforged_ClassicName(cstring_t name, string_t out, uint32_t out_size) {
    if (!Reforged_HasPrefix(name)) return false;
    name += sizeof(BZ_REFORGED_PREFIX) - 1;
    if (Reforged_IsPicture(name)) snprintf(out, out_size, "%.*s.blp", (int)Reforged_Stem(name), name);
    else snprintf(out, out_size, "%s", name);
    return true;
}

static uint8_t const *Reforged_Chunk(uint8_t const *model, uint32_t size, cstring_t tag, uint32_t *bytes) {
    for (uint64_t at = 4; at + 8 <= size; at += 8ull + *bytes) {
        memcpy(bytes, model + at + 4, sizeof(*bytes));
        if (*bytes > size - at - 8) return NULL;
        if (!memcmp(model + at, tag, 4)) return model + at + 8;
    }
    return NULL;
}

/* A DXT5 block starts with its alpha: two ends and the choices between them, all 0 where nothing is drawn. */
bool Reforged_IsClearPicture(uint8_t const *dds, uint32_t size) {
    static uint8_t const clear[DXT5_ALPHA_BYTES];
    if (size < DDS_HEADER_BYTES + DXT5_BLOCK_BYTES || memcmp(dds + DDS_FOURCC_AT, "DXT5", 4)) return false;
    for (uint32_t at = DDS_HEADER_BYTES; at + DXT5_BLOCK_BYTES <= size; at += DXT5_BLOCK_BYTES)
        if (memcmp(dds + at, clear, sizeof(clear))) return false;
    return true;
}

/* The one colour picture of a model with PopcornFX emitters, or false when it has several, none or no emitters. */
bool Reforged_EffectPicture(uint8_t const *model, uint32_t size, string_t out, uint32_t out_size) {
    static char const mark[] = "_Diffuse";
    uint32_t bytes, found = 0;
    uint8_t const *list;
    if (!Reforged_Chunk(model, size, "CORN", &bytes)) return false;
    if (!(list = Reforged_Chunk(model, size, "TEXS", &bytes))) return false;
    FOR_LOOP(i, bytes / MDX_TEXTURE_BYTES) {
        cstring_t const name = (cstring_t)list + i * MDX_TEXTURE_BYTES + 4; /* after the id */
        size_t const len = memchr(name, 0, MDX_TEXTURE_NAME) ? Reforged_Stem(name) : 0;
        if (len < sizeof(mark) || strncasecmp(name + len - (sizeof(mark) - 1), mark, sizeof(mark) - 1)) continue;
        snprintf(out, out_size, "%s", name);
        found++;
    }
    return found == 1;
}

/* Scenery, missiles and items whose effect this renderer does not play stay classic: a campfire was its logs alone. A
 * unit or a building is more than its effect. */
bool Reforged_LosesEffect(cstring_t name, uint8_t const *model, uint32_t size) {
    static cstring_t const folders[] = { "Units", "Buildings" };
    uint32_t bytes;
    FOR_LOOP(i, sizeof(folders) / sizeof(*folders)) {
        size_t const len = strlen(folders[i]);
        if (!strncasecmp(name, folders[i], len) && (name[len] == '\\' || name[len] == '/')) return false;
    }
    return Reforged_Chunk(model, size, "CORN", &bytes) != NULL;
}

/* A model drawn by particles alone has only PopcornFX emitters, which this renderer does not play, so its classic
 * model keeps the effect. A Wisp is one too: its only mesh is a ball with a fully clear picture. */
static bool Reforged_IsDrawn(casc_t *casc, uint8_t const *model, uint32_t size) {
    PATHSTR name;
    char path[MAX_PATHLEN * 2];
    uint32_t bytes;
    if (!Reforged_Chunk(model, size, "GEOS", &bytes)) return false;
    if (!Reforged_EffectPicture(model, size, name, sizeof(name))) return true;
    snprintf(path, sizeof(path), REFORGED_ART "%.*s.dds", (int)Reforged_Stem(name), name);
    uint8_t *dds = Casc_Has(casc, path) ? Casc_Read(casc, path, &bytes) : NULL;
    bool const drawn = !dds || !Reforged_IsClearPicture(dds, bytes);
    free(dds);
    return drawn;
}

static uint64_t Reforged_Hash(cstring_t name) {
    uint64_t h = 14695981039346656037ull;
    for (; *name; name++) h = (h ^ (uint8_t)(*name == '/' ? '\\' : tolower((unsigned char)*name))) * 1099511628211ull;
    return h;
}

static bool Reforged_IsBare(uint64_t hash) {
    bool found = false;
    Sys_MutexLock(&reforged.lock);
    FOR_LOOP(i, reforged.num_bare) found |= reforged.bare[i] == hash;
    Sys_MutexUnlock(&reforged.lock);
    return found;
}

static void Reforged_AddBare(uint64_t hash) {
    Sys_MutexLock(&reforged.lock);
    if (reforged.num_bare < REFORGED_BARE_MAX) reforged.bare[reforged.num_bare++] = hash;
    Sys_MutexUnlock(&reforged.lock);
}

static handle_t Reforged_OpenModel(cstring_t name) {
    char path[MAX_PATHLEN * 2];
    uint64_t const hash = Reforged_Hash(name);
    handle_t file = NULL;
    uint32_t size;
    casc_t *casc;
    if (!Reforged_HasStandIn(name) || Reforged_IsBare(hash)) return NULL;
    casc = Reforged_Storage();
    snprintf(path, sizeof(path), REFORGED_ART "%s", name);
    if (!Casc_Has(casc, path)) return NULL;
    uint8_t *data = Casc_Read(casc, path, &size);
    if (data && !Reforged_LosesEffect(name, data, size) && Reforged_IsDrawn(casc, data, size) && SFileOpenMemory(data, size, &file)) return file;
    if (!data) fprintf(stderr, "Reforged art: cannot read %s\n", path);
    free(data);
    Reforged_AddBare(hash);
    return NULL;
}

void Reforged_SetMap(cstring_t name) {
    uint32_t size = 0;
    bool const data = Reforged_IsMap(name) && Reforged_Active();
    void *bytes = data ? FS_ReadFile(name, &size) : NULL;
    Sys_MutexLock(&reforged.lock);
    if (reforged.archive) SFileCloseArchive(reforged.archive);
    if (reforged.bytes) FS_FreeFile(reforged.bytes);
    reforged.archive = NULL, reforged.bytes = bytes, reforged.data = data;
    snprintf(reforged.map, sizeof(reforged.map), "%s", data ? name : "");
    if (bytes && !SFileOpenArchiveFromMemory(bytes, size, 0, &reforged.archive))
        fprintf(stderr, "Reforged files: cannot open %s for its own files\n", name);
    Sys_MutexUnlock(&reforged.lock);
}

/* A file inside the running map, copied out so that it outlives the map. */
static handle_t Reforged_OpenInner(cstring_t name) {
    handle_t inner = NULL, file = NULL;
    Sys_MutexLock(&reforged.lock);
    if (reforged.archive && SFileOpenFileEx(reforged.archive, name, SFILE_OPEN_FROM_MPQ, &inner)) {
        uint32_t const size = SFileGetFileSize(inner, NULL);
        uint32_t got = 0;
        void *bytes = malloc(size + 1);
        if (!bytes || !SFileReadFile(inner, bytes, size, &got, NULL) || got != size ||
            !SFileOpenMemory(bytes, size, &file)) {
            fprintf(stderr, "Reforged files: cannot read %s\n", name);
            free(bytes);
        }
        SFileCloseFile(inner);
    }
    Sys_MutexUnlock(&reforged.lock);
    return file;
}

static handle_t Reforged_OpenMember(cstring_t name) {
    size_t const len = strlen(reforged.map);
    bool const inside = len && !strncasecmp(name, reforged.map, len) && (name[len] == '\\' || name[len] == '/');
    return inside ? Reforged_OpenInner(name + len + 1) : NULL;
}

static handle_t Reforged_OpenAt(cstring_t place, cstring_t name, cstring_t ext) {
    char path[MAX_PATHLEN * 2];
    handle_t file = NULL;
    uint32_t size;
    snprintf(path, sizeof(path), "%s%.*s%s", place, (int)Reforged_Stem(name), name, ext);
    if (!Casc_Has(reforged.casc, path)) return NULL;
    void *data = Casc_Read(reforged.casc, path, &size);
    if (data && SFileOpenMemory(data, size, &file)) return file;
    fprintf(stderr, "Reforged files: cannot read %s\n", path);
    free(data);
    return NULL;
}

static string_t Reforged_ReadText(cstring_t place, cstring_t name) {
    char path[MAX_PATHLEN * 2];
    uint32_t size;
    snprintf(path, sizeof(path), "%s%s", place, name);
    return Casc_Has(reforged.casc, path) ? Casc_Read(reforged.casc, path, &size) : NULL;
}

/* The looks Reforged took out of its tables: in the table again, or for a text behind the text that is read anyway. */
static struct { cstring_t name, looks; } const reforged_looks[] = {
    { "Units\\UnitUI.slk", "Units\\UnitSkin.txt" },
    { "Units\\UnitWeapons.slk", "Units\\UnitWeaponsSkin.txt" },
    { "Units\\ItemData.slk", "Units\\ItemSkin.txt" },
    { "Units\\DestructableData.slk", "Units\\DestructableSkin.txt" },
    { "Doodads\\Doodads.slk", "Doodads\\DoodadSkins.txt" },
    { "Units\\CampaignAbilityFunc.txt", "Units\\AbilitySkin.txt" },
    { "Units\\CampaignUnitStrings.txt", "Units\\UnitSkinStrings.txt" },
};

/* The tables of spoken lines, one for each race and the creeps. */
static string_t Reforged_JoinSpeech(cstring_t slk) {
    static cstring_t const races[] = { "Creeps", "Demon", "Human", "Naga", "NightElf", "Orc", "Undead" };
    string_t lists[sizeof(races) / sizeof(*races)];
    uint32_t count = 0;
    FOR_LOOP(i, sizeof(races) / sizeof(*races)) {
        PATHSTR name;
        snprintf(name, sizeof(name), "UI\\SoundInfo\\Dialogue%sBase.slk", races[i]);
        if ((lists[count] = Reforged_ReadText(REFORGED_BASE, name))) count++;
        else fprintf(stderr, "Reforged files: no %s, its units give no replies\n", name);
    }
    string_t const out = Reforged_JoinPaths(slk, (cstring_t const *)lists, count);
    FOR_LOOP(i, count) free(lists[i]);
    return out;
}

static handle_t Reforged_OpenTable(cstring_t place, cstring_t name, cstring_t ext) {
    handle_t file = NULL;
    string_t text = Reforged_ReadText(place, name), looks = NULL, made = NULL;
    bool const table = !strcasecmp(ext, ".slk");
    if (!text) return NULL;
    FOR_LOOP(i, sizeof(reforged_looks) / sizeof(*reforged_looks)) {
        if (strcasecmp(name, reforged_looks[i].name)) continue;
        looks = Reforged_ReadText(REFORGED_BASE, reforged_looks[i].looks);
        if (!looks) looks = Reforged_ReadText(REFORGED_SPEECH, reforged_looks[i].looks);
        if (!looks) fprintf(stderr, "Reforged files: no %s for %s\n", reforged_looks[i].looks, name);
    }
    if (table && looks) made = Reforged_JoinTable(text, looks);
    else if (!strcasecmp(name, "UI\\SoundInfo\\UnitAckSounds.slk") || !strcasecmp(name, "UI\\SoundInfo\\AnimSounds.slk"))
        made = Reforged_JoinSpeech(text);
    else if (!strcasecmp(ext, ".txt")) {
        if (looks) {
            size_t const len = strlen(text), more = strlen(looks);
            cstring_t const start = strncmp(looks, "\xEF\xBB\xBF", 3) ? looks : looks + 3;
            text = realloc(text, len + more + 2);
            if (!text) abort();
            snprintf(text + len, more + 2, "\n%s", start);
        }
        made = Reforged_PlainText(text);
    }
    free(looks);
    if (made) free(text);
    else made = text;
    if (!SFileOpenMemory(made, (uint32_t)strlen(made), &file)) free(made);
    return file;
}

/* A map of Reforged's, or a table or script while one runs. The menu's and the interface's files stay the classic ones,
 * which the interface is built on, but not the tables of sounds. */
handle_t Reforged_OpenData(cstring_t name) {
    static struct { cstring_t folder, place; } const sets[] = {
        { "Custom_V0\\", "war3.w3mod:_balance/custom_v0.w3mod:" },
        { "Custom_V1\\", "war3.w3mod:_balance/custom_v1.w3mod:" },
        { "Melee_V0\\", "war3.w3mod:_balance/melee_v0.w3mod:" },
    };
    static cstring_t const ends[] = { ".slk", ".txt", ".j", ".ai" };
    static cstring_t const ui[] = { "SoundInfo", "WorldEdit" };
    cstring_t const ext = name + Reforged_Stem(name);
    bool table = false, shown = strncasecmp(name, "UI", 2) != 0;
    if (Reforged_IsMap(name)) { /* it is looked for before Reforged_Apply takes a new setting over */
        bool const on = reforged.on || Cvar_Integer("fs_reforged", 0);
        return on && Reforged_Storage() ? Reforged_OpenAt(REFORGED_BASE, name, ext) : NULL;
    }
    if (!reforged.data) return NULL;
    FOR_LOOP(i, sizeof(ends) / sizeof(*ends)) table |= !strcasecmp(ext, ends[i]);
    FOR_LOOP(i, sizeof(ui) / sizeof(*ui)) shown |= !shown && !strncasecmp(name + 3, ui[i], 9);
    if (!table || !shown) return NULL;
    FOR_LOOP(i, sizeof(sets) / sizeof(*sets))
        if (!strncasecmp(name, sets[i].folder, strlen(sets[i].folder)))
            return Reforged_OpenTable(sets[i].place, name + strlen(sets[i].folder), ext);
    handle_t const file = Reforged_OpenTable(REFORGED_SPEECH, name, ext);
    return file ? file : Reforged_OpenTable(REFORGED_BASE, name, ext);
}

/* A recording under whatever ending it has: the sound system goes by the content. A mission's script says
 * "war3mapImported/CS_BG_Camp.flac" for the "war3mapImported\CS_BG_Camp.ogg" inside its map. */
static handle_t Reforged_OpenSound(cstring_t name, cstring_t ext) {
    static cstring_t const ends[] = { ".flac", ".ogg", ".wav", ".mp3" };
    bool sound = false;
    PATHSTR inner;
    handle_t file;
    FOR_LOOP(i, sizeof(ends) / sizeof(*ends)) sound |= !strcasecmp(ext, ends[i]);
    if (sound) FOR_LOOP(i, sizeof(ends) / sizeof(*ends)) {
        if (snprintf(inner, sizeof(inner), "%.*s%s", (int)Reforged_Stem(name), name, ends[i]) < (int)sizeof(inner)) {
            for (string_t p = inner; (p = strchr(p, '/')); p++) *p = '\\';
            if ((file = Reforged_OpenInner(inner))) return file;
        }
        if ((file = Reforged_OpenAt(REFORGED_SPEECH, name, ends[i]))) return file;
        if ((file = Reforged_OpenAt(REFORGED_BASE, name, ends[i]))) return file;
    }
    return NULL;
}

handle_t Reforged_OpenMissing(cstring_t name) {
    cstring_t const ext = name + Reforged_Stem(name);
    handle_t file;
    if (!reforged.data || Reforged_HasPrefix(name)) return NULL;
    if ((file = Reforged_OpenMember(name))) return file;
    bool const model = !strcasecmp(ext, ".mdx");
    if (!model && !Reforged_IsPicture(name)) return Reforged_OpenSound(name, ext);
    /* The game reads a model's times, so the one in the classic format first. */
    file = Reforged_OpenAt(model ? REFORGED_BASE : REFORGED_ART, name, model ? ext : ".dds");
    return file ? file : Reforged_OpenAt(model ? REFORGED_ART : REFORGED_BASE, name, model ? ext : ".dds");
}

static bool Reforged_ExtractTo(cstring_t place, cstring_t name, size_t len, cstring_t end, cstring_t out) {
    char path[MAX_PATHLEN * 2];
    uint32_t size;
    snprintf(path, sizeof(path), "%s%.*s%s", place, (int)len, name, end);
    if (!Casc_Has(Reforged_Storage(), path)) return false;
    void *data = Casc_Read(Reforged_Storage(), path, &size);
    FILE *file = data ? fopen(out, "wb") : NULL;
    bool done = file && fwrite(data, 1, size, file) == size;
    if (file) done = !fclose(file) && done;
    if (!done) fprintf(stderr, "Reforged files: cannot %s %s\n", data ? "write" : "read", path);
    free(data);
    return done;
}

bool Reforged_ExtractMovie(cstring_t name, cstring_t video, cstring_t sound) {
    static char const folder[] = "Movies\\";
    if (strncasecmp(name, folder, sizeof(folder) - 1) || !Reforged_Active()) return false;
    name += sizeof(folder) - 1;
    size_t const len = Reforged_Stem(name);
    return Reforged_ExtractTo(REFORGED_BASE "movies/", name, len, "_1920.avi", video) &&
        (Reforged_ExtractTo(REFORGED_SPEECH "movies/audio/", name, len, ".ogg", sound) ||
         Reforged_ExtractTo(REFORGED_BASE "movies/audio/", name, len, ".ogg", sound));
}

/* The models of caves and other things in a cliff name the cliff's picture "...Cliff1_Diffuse.tif" in one of two
 * folders, and its file is the tileset's "ReplaceableTextures/Cliff/Cliff1Legacy_Diffuse.dds". `name` may start with the
 * tileset's folder, which stays. */
static cstring_t Reforged_CliffName(cstring_t name, string_t out, uint32_t out_size) {
    static cstring_t const folders[] = { "ReplaceableTextures/Cliff/", "Doodads/Terrain/#ignore_Cliffs/" };
    cstring_t const colon = strchr(name, ':'), path = colon ? colon + 1 : name;
    FOR_LOOP(i, sizeof(folders) / sizeof(*folders)) {
        size_t const len = strlen(folders[i]);
        size_t k = 0;
        while (k < len && (path[k] == '\\' ? '/' : tolower((unsigned char)path[k])) == tolower((unsigned char)folders[i][k])) k++;
        if (k < len || strncasecmp(path + len, "Cliff", 5) || !isdigit((unsigned char)path[len + 5]) || path[len + 6] != '_')
            continue;
        snprintf(out, out_size, "%.*s%sCliff%cLegacy%s", (int)(path - name), name, folders[0], path[len + 5], path + len + 6);
        return out;
    }
    return name;
}

handle_t Reforged_OpenFile(cstring_t name) {
    PATHSTR cliff;
    static cstring_t const places[] = { REFORGED_ART "%.*s%s", REFORGED_BASE "%.*s%s", REFORGED_SPEECH "%.*s%s" };
    handle_t file = NULL;
    if (!Reforged_HasPrefix(name) || !Reforged_Storage()) return NULL;
    name += sizeof(BZ_REFORGED_PREFIX) - 1;
    if (!strcasecmp(name + Reforged_Stem(name), ".mdx")) return Reforged_OpenModel(name);
    name = Reforged_CliffName(name, cliff, sizeof(cliff));
    cstring_t const ext = Reforged_IsPicture(name) ? ".dds" : name + Reforged_Stem(name);
    FOR_LOOP(i, sizeof(places) / sizeof(*places)) {
        char path[MAX_PATHLEN * 2];
        uint32_t size;
        snprintf(path, sizeof(path), places[i], (int)Reforged_Stem(name), name, ext);
        if (!Casc_Has(Reforged_Storage(), path)) continue;
        void *data = Casc_Read(Reforged_Storage(), path, &size);
        if (data && SFileOpenMemory(data, size, &file)) return file;
        fprintf(stderr, "Reforged art: cannot read %s\n", path);
        free(data);
    }
    return NULL;
}
