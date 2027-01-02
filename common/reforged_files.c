/*
 * reforged_files.c - picks the files of a Reforged install that stand in for classic ones (fs_reforged).
 *
 * Only art is taken: a model by its classic name, the pictures that model names, and the ground's. The tables of the rules,
 * scripts and maps stay the classic ones, so a game plays by the same rules with either art.
 */
#include "reforged_files.h"
#include "casc.h"
#include "common.h"
#include "mpq.h"
#include "sys_lock.h"
#include <strings.h>
#include <ctype.h>
#include <stdlib.h>

#define REFORGED_ART "war3.w3mod:_hd.w3mod:"
#define REFORGED_BASE "war3.w3mod:"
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
    bool tried;
    uint64_t bare[REFORGED_BARE_MAX]; /* models known to stay classic */
    uint32_t num_bare;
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

/* Loaded art stays loaded, so a change of the setting waits for the next start of the game. */
bool Reforged_Active(void) {
    static int asked = -1;
    if (asked < 0) asked = Cvar_Integer("fs_reforged", 0) != 0;
    return asked && Reforged_Storage();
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
    static cstring_t const places[] = { REFORGED_ART "%.*s%s", REFORGED_BASE "%.*s%s" };
    handle_t file = NULL;
    if (!Reforged_HasPrefix(name) || !Reforged_Active()) return NULL;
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
