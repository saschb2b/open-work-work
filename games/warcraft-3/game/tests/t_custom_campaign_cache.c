#ifdef BZ_TESTS
#include "test.h"
#include "script/game_cache.h"

/* A custom campaign's maps (Campaigns\X.w3n\Map.w3x, #575) carry their Heroes and stashes from one to the next through a
 * game cache, as the retail campaigns do, and the player starts each from the campaign screen, a new script scope: so
 * their cache lasts in the user folder too, under the campaign's name, apart from the retail campaigns' Campaigns.w3v
 * and from every other custom campaign's. docs/games/warcraft-3/file-docs/w3n.md. */

static char ccc_scope[16];
static cstring_t ccc_scope_identity(void) { return ccc_scope; }
static cstring_t ccc_cvar(cstring_t name, cstring_t fallback) { return !strcmp(name, "wc3_gamecache_mode") ? "disk" : fallback; }

/* The host's storage: the user folder lasts, the script sandbox is one folder per scope (FS_ScriptCachePath). */
static bool ccc_storage(gameStorageKind_t kind, gameStorageAccess_t access, cstring_t name, string_t out, uint32_t size) {
    char rel[MAX_PATHLEN];
    (void)access;
    if (kind == GAME_STORAGE_USER) snprintf(rel, sizeof(rel), "ccc-user-%s", name);
    else if (kind == GAME_STORAGE_SCRIPT_CACHE) snprintf(rel, sizeof(rel), "ccc-%s-%s", ccc_scope, name);
    else return false;
    return snprintf(out, size, "%s", Test_TempPath(rel)) < (int)size;
}

/* One map's life: it opens Campaigns.w3v, as InitGameCacheBJ does, in the scope its start gave it. */
static void ccc_open(gameCache_t *cache, cstring_t scope, cstring_t map) {
    strlcpy(ccc_scope, scope, sizeof(ccc_scope));
    strlcpy(level.map_path, map, sizeof(level.map_path));
    G_GameCacheInit(cache, "Campaigns.w3v");
}

static void ccc_store(gameCache_t *cache, int32_t gold) {
    T_ASSERT(G_GameCacheStoreInteger(cache, "Chapter", "Gold", gold));
    T_ASSERT(G_GameCacheSave(cache));
}

TEST(wc3_custom_campaign_cache, lasts_across_menu_starts_apart_from_every_other_campaign) {
    __typeof__(gi.CvarString) cvar = gi.CvarString;
    __typeof__(gi.ScriptScopeIdentity) scope = gi.ScriptScopeIdentity;
    __typeof__(gi.StoragePath) storage = gi.StoragePath;
    gameCache_t *cache = calloc(1, sizeof(*cache));
    PATHSTR map;

    strlcpy(map, level.map_path, sizeof(map));
    gi.CvarString = ccc_cvar, gi.ScriptScopeIdentity = ccc_scope_identity, gi.StoragePath = ccc_storage;
    T_NOT_NULL(cache);
    if (cache) {
        ccc_open(cache, "s0", "Maps\\FrozenThrone\\Campaign\\OrcX01.w3x");
        ccc_store(cache, 750);
        ccc_open(cache, "s1", "Campaigns\\Duo.w3n\\One.w3m");
        T_ASSERT(!G_GameCacheHave(cache, "Chapter", "Gold", GAMECACHE_INTEGER)); /* not the retail campaign's file */
        ccc_store(cache, 5);
        ccc_open(cache, "s2", "Campaigns\\Duo.w3n\\Two.w3m"); /* the next mission, started from the campaign screen */
        T_ASSERT(G_GameCacheHave(cache, "Chapter", "Gold", GAMECACHE_INTEGER));
        T_EQ(G_GameCacheGetInteger(cache, "Chapter", "Gold"), 5);
        ccc_open(cache, "s3", "Campaigns\\Other.w3n\\One.w3m"); /* another custom campaign has its own */
        T_ASSERT(!G_GameCacheHave(cache, "Chapter", "Gold", GAMECACHE_INTEGER));
        ccc_open(cache, "s4", "Maps\\FrozenThrone\\Campaign\\OrcX02.w3x"); /* and the retail campaign's is untouched */
        T_EQ(G_GameCacheGetInteger(cache, "Chapter", "Gold"), 750);
    }
    free(cache);
    gi.CvarString = cvar, gi.ScriptScopeIdentity = scope, gi.StoragePath = storage;
    strlcpy(level.map_path, map, sizeof(level.map_path));
}
#endif
