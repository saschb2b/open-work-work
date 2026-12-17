#ifdef BZ_TESTS
#include "test.h"
#include "script/game_cache.h"

/* Retail keeps Campaigns.w3v in the player's profile: The Founding of Durotar's Act One stores Rexxar's stash, the
 * player returns to the campaign menu and starts Act Two, which restores it. A menu start opens a new script scope,
 * so a campaign map's cache must outlive the session sandbox, while any other map's must stay in it (#625). */

#define GCC_FILE "gamecache-Campaigns.w3v.orcgc" // the name G_GameCachePath gives Campaigns.w3v

static char gcc_scope[16];
static cstring_t gcc_scope_identity(void) { return gcc_scope; }
static cstring_t gcc_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "wc3_gamecache_mode") ? "disk" : fallback;
}

/* The host's storage: the user folder lasts, the script sandbox is one folder per scope (FS_ScriptCachePath). */
static bool gcc_storage(gameStorageKind_t kind, gameStorageAccess_t access, cstring_t name, string_t out,
                        uint32_t size) {
    char rel[MAX_PATHLEN];
    (void)access;
    if (kind == GAME_STORAGE_USER) snprintf(rel, sizeof(rel), "gcc-user-%s", name);
    else if (kind == GAME_STORAGE_SCRIPT_CACHE) snprintf(rel, sizeof(rel), "gcc-%s-%s", gcc_scope, name);
    else return false;
    return snprintf(out, size, "%s", Test_TempPath(rel)) < (int)size;
}

typedef struct {
    cstring_t (*cvar)(cstring_t, cstring_t);
    cstring_t (*scope)(void);
    __typeof__(gi.StoragePath) storage;
    PATHSTR map;
} gccSaved_t;

/* Points the cache at the test's storage and removes what an earlier run left there. */
static gccSaved_t gcc_begin(void) {
    gccSaved_t saved = { gi.CvarString, gi.ScriptScopeIdentity, gi.StoragePath, "" };
    PATHSTR path;
    strlcpy(saved.map, level.map_path, sizeof(saved.map));
    gi.CvarString = gcc_cvar, gi.ScriptScopeIdentity = gcc_scope_identity, gi.StoragePath = gcc_storage;
    FOR_LOOP(i, 3) {
        snprintf(gcc_scope, sizeof(gcc_scope), "s%u", (unsigned)i);
        if (gcc_storage(GAME_STORAGE_SCRIPT_CACHE, GAME_STORAGE_WRITE, GCC_FILE, path, sizeof(path))) remove(path);
    }
    if (gcc_storage(GAME_STORAGE_USER, GAME_STORAGE_WRITE, GCC_FILE, path, sizeof(path))) remove(path);
    return saved;
}

static void gcc_end(gccSaved_t const *saved) {
    gi.CvarString = saved->cvar, gi.ScriptScopeIdentity = saved->scope, gi.StoragePath = saved->storage;
    strlcpy(level.map_path, saved->map, sizeof(level.map_path));
}

/* One map's life: it opens Campaigns.w3v, as InitGameCacheBJ does, in the scope its start gave it. */
static void gcc_open(gameCache_t *cache, cstring_t scope, cstring_t map) {
    strlcpy(gcc_scope, scope, sizeof(gcc_scope));
    strlcpy(level.map_path, map, sizeof(level.map_path));
    G_GameCacheInit(cache, "Campaigns.w3v");
}

TEST(wc3_gamecache_campaign, act_two_started_from_the_menu_restores_what_act_one_stored) {
    gccSaved_t saved = gcc_begin();
    gameCache_t *cache = calloc(1, sizeof(*cache));
    T_NOT_NULL(cache);
    if (cache) {
        gcc_open(cache, "s0", "Maps\\FrozenThrone\\Campaign\\OrcX01.w3x");
        T_ASSERT(G_GameCacheStoreInteger(cache, "OrcX02", "CurrentGold", 750));
        T_ASSERT(G_GameCacheSave(cache));
        gcc_open(cache, "s1", "Maps\\FrozenThrone\\Campaign\\OrcX02.w3x"); /* the menu start: a new scope */
        T_ASSERT(G_GameCacheHave(cache, "OrcX02", "CurrentGold", GAMECACHE_INTEGER));
        T_EQ(G_GameCacheGetInteger(cache, "OrcX02", "CurrentGold"), 750);
    }
    free(cache);
    gcc_end(&saved);
}

TEST(wc3_gamecache_campaign, a_custom_map_keeps_its_cache_to_its_session_and_never_sees_a_campaigns) {
    gccSaved_t saved = gcc_begin();
    gameCache_t *cache = calloc(1, sizeof(*cache));
    T_NOT_NULL(cache);
    if (cache) {
        gcc_open(cache, "s0", "Maps\\FrozenThrone\\Campaign\\OrcX01.w3x");
        T_ASSERT(G_GameCacheStoreInteger(cache, "OrcX02", "CurrentGold", 750));
        T_ASSERT(G_GameCacheSave(cache));
        gcc_open(cache, "s1", "Maps\\Download\\Chapter1.w3x"); /* a custom map opens the same file */
        T_ASSERT(!G_GameCacheHave(cache, "OrcX02", "CurrentGold", GAMECACHE_INTEGER));
        T_ASSERT(G_GameCacheStoreInteger(cache, "OrcX02", "CurrentGold", 1));
        T_ASSERT(G_GameCacheSave(cache));
        gcc_open(cache, "s1", "Maps\\Download\\Chapter2.w3x"); /* the next map of its session sees what it stored */
        T_EQ(G_GameCacheGetInteger(cache, "OrcX02", "CurrentGold"), 1);
        gcc_open(cache, "s2", "Maps\\Download\\Chapter2.w3x"); /* a new session does not */
        T_ASSERT(!G_GameCacheHave(cache, "OrcX02", "CurrentGold", GAMECACHE_INTEGER));
        gcc_open(cache, "s2", "Maps\\FrozenThrone\\Campaign\\OrcX02.w3x"); /* and the campaign's value is untouched */
        T_EQ(G_GameCacheGetInteger(cache, "OrcX02", "CurrentGold"), 750);
    }
    free(cache);
    gcc_end(&saved);
}
#endif
