#ifdef BZ_TESTS
#include "t_utils.h"
#include "script/game_cache.h"

static cstring_t gamecache_disabled_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "wc3_gamecache_mode") ? "disabled" : fallback;
}

static cstring_t gamecache_memory_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "wc3_gamecache_mode") ? "memory" : fallback;
}

/* =========================================================================
 * Campaign game cache
 * ========================================================================= */

TEST(wc3_api, gamecache_scalar_values_round_trip_and_flush_by_type) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local gamecache c = InitGameCache(\"oww-test-memory-only.w3v\")\n"
        "  call FlushStoredMission(c, \"mission\")\n"
        "  call StoreInteger(c, \"mission\", \"value\", 42)\n"
        "  call StoreReal(c, \"mission\", \"real\", 3.5)\n"
        "  call StoreBoolean(c, \"mission\", \"flag\", true)\n"
        "  call StoreString(c, \"mission\", \"text\", \"arthas\")\n"
        "  call BJassAssert(HaveStoredInteger(c, \"mission\", \"value\"), \"missing stored integer\")\n"
        "  call BJassAssert(GetStoredInteger(c, \"mission\", \"value\") == 42, \"wrong stored integer\")\n"
        "  call BJassAssert(GetStoredReal(c, \"mission\", \"real\") == 3.5, \"wrong stored real\")\n"
        "  call BJassAssert(GetStoredBoolean(c, \"mission\", \"flag\"), \"wrong stored boolean\")\n"
        "  call BJassAssert(GetStoredString(c, \"mission\", \"text\") == \"arthas\", \"wrong stored string\")\n"
        "  call FlushStoredInteger(c, \"mission\", \"value\")\n"
        "  call BJassAssert(not HaveStoredInteger(c, \"mission\", \"value\"), \"integer flush failed\")\n"
        "  call BJassAssert(HaveStoredString(c, \"mission\", \"text\"), \"typed flush removed another value\")\n"
        "endfunction\n"));
}

TEST(wc3_api, gamecache_disabled_keeps_handle_local_and_does_not_commit) {
    cstring_t (*old_cvar)(cstring_t, cstring_t) = gi.CvarString;

    gi.CvarString = gamecache_disabled_cvar;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local gamecache source = InitGameCache(\"oww-test-disabled.w3v\")\n"
        "  local gamecache fresh\n"
        "  call StoreInteger(source, \"Human01\", \"Stage\", 2)\n"
        "  call BJassAssert(GetStoredInteger(source, \"Human01\", \"Stage\") == 2, \"disabled mode broke local handle state\")\n"
        "  call BJassAssert(SaveGameCache(source), \"disabled SaveGameCache should remain script-compatible\")\n"
        "  set fresh = InitGameCache(\"oww-test-disabled.w3v\")\n"
        "  call BJassAssert(not HaveStoredInteger(fresh, \"Human01\", \"Stage\"), \"disabled mode committed cache state\")\n"
        "endfunction\n"));
    gi.CvarString = old_cvar;
}

TEST(wc3_api, gamecache_save_commits_to_process_memory) {
    cstring_t (*old_cvar)(cstring_t, cstring_t) = gi.CvarString;

    gi.CvarString = gamecache_memory_cvar;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local gamecache source = InitGameCache(\"oww-test-memory-save.w3v\")\n"
        "  local gamecache unsaved\n"
        "  local gamecache saved\n"
        "  call FlushStoredMission(source, \"Human01\")\n"
        "  call BJassAssert(SaveGameCache(source), \"initial memory save failed\")\n"
        "  call StoreInteger(source, \"Human01\", \"Stage\", 2)\n"
        "  set unsaved = InitGameCache(\"oww-test-memory-save.w3v\")\n"
        "  call BJassAssert(not HaveStoredInteger(unsaved, \"Human01\", \"Stage\"), \"unsaved value leaked into committed cache\")\n"
        "  call BJassAssert(SaveGameCache(source), \"memory save failed\")\n"
        "  set saved = InitGameCache(\"oww-test-memory-save.w3v\")\n"
        "  call BJassAssert(GetStoredInteger(saved, \"Human01\", \"Stage\") == 2, \"saved value did not survive new cache handle\")\n"
        "endfunction\n"));
    gi.CvarString = old_cvar;
}

static char test_gamecache_scope[33] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
static cstring_t test_gamecache_scope_identity(void) { return test_gamecache_scope; }

static int test_gamecache_read_resolutions, test_gamecache_write_resolutions;
static int gamecache_fixture_read_count;
static char gamecache_disk_fixture_path[1024];
static cstring_t gamecache_disk_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "wc3_gamecache_mode") ? "disk" : fallback;
}
static bool gamecache_fixture_read_path(cstring_t name, string_t out, uint32_t size) {
    gamecache_fixture_read_count++;
    if (!name || !strstr(name, "gamecache-")) return false;
    if (!out || !size || strlen(gamecache_disk_fixture_path) >= size) return false;
    strlcpy(out, gamecache_disk_fixture_path, size);
    return true;
}
static bool gamecache_test_read_path(cstring_t name, string_t out, uint32_t size) {
    (void)name;
    if (out && size) out[0] = '\0';
    test_gamecache_read_resolutions++;
    return false; /* Absent cache is a normal first-load condition. */
}
static bool gamecache_test_write_path(cstring_t name, string_t out, uint32_t size) {
    (void)name;
    if (out && size) out[0] = '\0';
    test_gamecache_write_resolutions++;
    return false;
}

/* A campaign map's cache lives in the user folder, any other map's in the script sandbox (#625): these hosts serve
 * both, so a test does not depend on the map an earlier test left in level.map_path. */
static bool gamecache_storage_kind(gameStorageKind_t kind) {
    return kind == GAME_STORAGE_SCRIPT_CACHE || kind == GAME_STORAGE_USER;
}

static bool gamecache_missing_storage(gameStorageKind_t kind, gameStorageAccess_t access,
                                     cstring_t name, string_t out, uint32_t size) {
    if (!gamecache_storage_kind(kind)) return false;
    if (access == GAME_STORAGE_READ) return gamecache_test_read_path(name, out, size);
    return access == GAME_STORAGE_WRITE && gamecache_test_write_path(name, out, size);
}

static bool gamecache_fixture_storage(gameStorageKind_t kind, gameStorageAccess_t access,
                                     cstring_t name, string_t out, uint32_t size) {
    return gamecache_storage_kind(kind) && access == GAME_STORAGE_READ && gamecache_fixture_read_path(name, out, size);
}

TEST(wc3_api, init_game_cache_never_uses_creating_cache_resolver) {
    cstring_t (*old_cvar)(cstring_t, cstring_t) = gi.CvarString;
    cstring_t (*old_scope)(void) = gi.ScriptScopeIdentity;
    __typeof__(gi.StoragePath) old_storage = gi.StoragePath;
    gameCache_t *cache = calloc(1, sizeof(*cache));
    T_NOT_NULL(cache);
    if (!cache) return;
    gi.CvarString = gamecache_disk_cvar;
    gi.ScriptScopeIdentity = test_gamecache_scope_identity;
    gi.StoragePath = gamecache_missing_storage;
    test_gamecache_read_resolutions = 0;
    test_gamecache_write_resolutions = 0;
    G_GameCacheInit(cache, "Unused.w3v");
    T_EQ(test_gamecache_read_resolutions, 1);
    T_EQ(test_gamecache_write_resolutions, 0);
    free(cache);
    gi.CvarString = old_cvar;
    gi.ScriptScopeIdentity = old_scope;
    gi.StoragePath = old_storage;
}

/* Version 1 stored four Hero ability slots, version 2 no permanent (tome) attribute gains: both are rejected. */
TEST(wc3_api, gamecache_rejects_prior_hero_ability_layout) {
    static uint8_t const prior_versions[] = { 1, 2 };
    uint8_t prior_cache[] = {
        'O','R','G','C','A','C','H','E', 1,0,0,0, 1,0,0,0,
        1, 7,0, 'm','i','s','s','i','o','n', 5,0, 'v','a','l','u','e', 42,0,0,0
    };
    cstring_t (*old_cvar)(cstring_t, cstring_t) = gi.CvarString;
    cstring_t (*old_scope)(void) = gi.ScriptScopeIdentity;
    __typeof__(gi.StoragePath) old_storage = gi.StoragePath;
    gameCache_t *cache = calloc(1, sizeof(*cache));
    FILE *file;

    T_NOT_NULL(cache);
    if (!cache) return;
    strlcpy(gamecache_disk_fixture_path, Test_TempPath("gamecache-prior.orcgc"),
            sizeof(gamecache_disk_fixture_path));
    gi.CvarString = gamecache_disk_cvar;
    gi.ScriptScopeIdentity = test_gamecache_scope_identity;
    gi.StoragePath = gamecache_fixture_storage;
    FOR_LOOP(i, sizeof(prior_versions)) {
        prior_cache[8] = prior_versions[i];
        file = fopen(gamecache_disk_fixture_path, "wb");
        T_NOT_NULL(file);
        if (!file) break;
        T_EQ(fwrite(prior_cache, 1, sizeof(prior_cache), file), sizeof(prior_cache));
        fclose(file);
        memset(cache, 0, sizeof(*cache));
        gamecache_fixture_read_count = 0;
        G_GameCacheInit(cache, "Fixture.w3v");
        T_EQ(gamecache_fixture_read_count, 1);
        T_EQ(cache->num_entries, 0);
    }

    gi.CvarString = old_cvar;
    gi.ScriptScopeIdentity = old_scope;
    gi.StoragePath = old_storage;
    remove(gamecache_disk_fixture_path);
    free(cache);
}

static bool gamecache_round_trip_storage(gameStorageKind_t kind, gameStorageAccess_t access,
                                         cstring_t name, string_t out, uint32_t size) {
    (void)access; (void)name;
    if (!gamecache_storage_kind(kind) || !out || strlen(gamecache_disk_fixture_path) >= size) return false;
    strlcpy(out, gamecache_disk_fixture_path, size);
    return true;
}

/* A tome's gain travels between campaign maps in the disk cache: StoreUnit, SaveGameCache, a fresh InitGameCache
 * from the file, RestoreUnit and the next level-up keep it. Compared with an untouched Hero of the same type; the
 * AIxm row is non-stock (2 agi, 4 int, 3 str). */
TEST(wc3_api, gamecache_disk_keeps_tome_gains_across_restore_and_level_up) {
    const char slk[] =
        "ID;PWXL;N;EBB;Y2;X5\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\n"
        "C;Y1;X4;K\"DataB1\"\nC;Y1;X5;K\"DataC1\"\n"
        "C;Y2;X1;K\"AIxm\"\nC;Y2;X2;K\"AIxm\"\nC;Y2;X3;K2\nC;Y2;X4;K4\nC;Y2;X5;K3\nE\n";
    cstring_t (*old_cvar)(cstring_t, cstring_t) = gi.CvarString;
    cstring_t (*old_scope)(void) = gi.ScriptScopeIdentity;
    __typeof__(gi.StoragePath) old_storage = gi.StoragePath;
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("AbilityData", rows);
    gameCache_t *cache = calloc(1, sizeof(*cache)), *loaded = calloc(1, sizeof(*loaded));
    abilityitem_t item = S_AbilityItem(MAKEFOURCC('A','I','x','m'));
    edict_t *hero, *plain;

    T_NOT_NULL(cache); T_NOT_NULL(loaded);
    if (!cache || !loaded) { free(cache); free(loaded); G_SetSLKRows("AbilityData", old); free_slk_rows(rows); return; }
    setup_test_world();
    hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    plain = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 64, 0);
    hero->s.player = plain->s.player = 0;
    T_ASSERT(S_AbilityMessage(hero, A_ITEM_USE, &(abilityCall_t){ .item = &item, .entity = hero }));
    strlcpy(gamecache_disk_fixture_path, Test_TempPath("gamecache-tome.orcgc"), sizeof(gamecache_disk_fixture_path));
    remove(gamecache_disk_fixture_path);
    gi.CvarString = gamecache_disk_cvar;
    gi.ScriptScopeIdentity = test_gamecache_scope_identity;
    gi.StoragePath = gamecache_round_trip_storage;
    G_GameCacheInit(cache, "Tome.w3v");
    T_ASSERT(G_GameCacheStoreUnit(cache, "Human01", "Tomed", hero));
    T_ASSERT(G_GameCacheStoreUnit(cache, "Human01", "Plain", plain));
    T_ASSERT(G_GameCacheSave(cache));
    G_GameCacheInit(loaded, "Tome.w3v");
    T_EQ(loaded->num_entries, 2);
    hero = G_GameCacheRestoreUnit(loaded, "Human01", "Tomed", 0, &(vec2_t){ 128, 0 }, 0);
    plain = G_GameCacheRestoreUnit(loaded, "Human01", "Plain", 0, &(vec2_t){ 192, 0 }, 0);
    T_NOT_NULL(hero); T_NOT_NULL(plain);
    if (hero && plain) {
        G_HeroSetXP(hero, G_HeroXPForLevel(2)); G_HeroSetXP(plain, G_HeroXPForLevel(2));
        T_EQ(hero->unit_state->hero.level, 2);
        T_EQ((int32_t)hero->unit_state->hero.str - (int32_t)plain->unit_state->hero.str, 3);
        T_EQ((int32_t)hero->unit_state->hero.agi - (int32_t)plain->unit_state->hero.agi, 2);
        T_EQ((int32_t)hero->unit_state->hero.intel - (int32_t)plain->unit_state->hero.intel, 4);
    }
    gi.CvarString = old_cvar;
    gi.ScriptScopeIdentity = old_scope;
    gi.StoragePath = old_storage;
    remove(gamecache_disk_fixture_path);
    free(cache); free(loaded);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

TEST(wc3_api, gamecache_memory_never_crosses_engine_session_scope) {
    cstring_t (*old_cvar)(cstring_t, cstring_t) = gi.CvarString;
    cstring_t (*old_identity)(void) = gi.ScriptScopeIdentity;
    gi.CvarString = gamecache_memory_cvar;
    gi.ScriptScopeIdentity = test_gamecache_scope_identity;
    strlcpy(test_gamecache_scope, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", sizeof(test_gamecache_scope));
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        " local gamecache c = InitGameCache(\"scope-test.w3v\")\n"
        " call StoreInteger(c, \"mission\", \"level\", 5)\n"
        " call BJassAssert(SaveGameCache(c), \"failed memory commit\")\n"
        "endfunction\n"));
    strlcpy(test_gamecache_scope, "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb", sizeof(test_gamecache_scope));
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        " local gamecache c = InitGameCache(\"scope-test.w3v\")\n"
        " call BJassAssert(not HaveStoredInteger(c, \"mission\", \"level\"), \"other session cache leaked\")\n"
        "endfunction\n"));
    gi.CvarString = old_cvar;
    gi.ScriptScopeIdentity = old_identity;
}

TEST(wc3_api, gamecache_restore_does_not_publish_pickup_events) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer pickupCount = 0\n"
        "  unit restored = null\n"
        "endglobals\n"
        "function onPickup takes nothing returns nothing\n"
        "  set pickupCount = pickupCount + 1\n"
        "endfunction\n"
        "function verifyPickup takes nothing returns nothing\n"
        "  call BJassAssert(pickupCount == 1, \"RestoreUnit published a pickup event\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local gamecache c = InitGameCache(\"oww-test-pickup-restore-memory-only.w3v\")\n"
        "  local unit source = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "  local item i = CreateItem('spro', 0.0, 0.0)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_PICKUP_ITEM, null)\n"
        "  call TriggerAddAction(t, function onPickup)\n"
        "  call UnitAddItem(source, i)\n"
        "  call FlushStoredMission(c, \"Human01\")\n"
        "  call BJassAssert(StoreUnit(c, \"Human01\", \"Arthas\", source), \"StoreUnit failed\")\n"
        "  set pickupCount = 0\n"
        "  set restored = RestoreUnit(c, \"Human01\", \"Arthas\", Player(0), 128.0, 64.0, 0.0)\n"
        "  call BJassAssert(restored != null, \"RestoreUnit returned null\")\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    jass_callbyname(level.vm, "verifyPickup", true);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* OrcX01 moves the stash's six items onto a hidden temporary hero, then
 * StoreUnit(Campaigns.w3v, OrcX02, Stash), SaveGameCache and RemoveUnit.
 * Hpal supplies a stock six-slot Hero fixture; the campaign's actual carrier
 * is Obla, which is not provided by the small headless fixture archive. */
TEST(wc3_api, rexxar_stash_cache_survives_hidden_carrier_removal) {
    cstring_t (*old_cvar)(cstring_t, cstring_t) = gi.CvarString;
    cstring_t (*old_scope)(void) = gi.ScriptScopeIdentity;
    edict_t *carrier = NULL;
    edict_t *held[MAX_INVENTORY] = {0};

    setup_test_world();
    gi.CvarString = gamecache_memory_cvar;
    /* The real engine owns this opaque identity. The headless fixture must
     * supply a stable one so memory-mode SaveGameCache can commit. */
    gi.ScriptScopeIdentity = test_gamecache_scope_identity;
    strlcpy(test_gamecache_scope, "cccccccccccccccccccccccccccccccc", sizeof(test_gamecache_scope));
    T_ASSERT(run_test_jass(
        "globals\n"
        " gamecache stashCache = null\n"
        " unit stashCarrier = null\n"
        "endglobals\n"
        "function verifyStash takes nothing returns nothing\n"
        " local unit restored = RestoreUnit(stashCache, \"OrcX02\", \"Stash\", Player(0), 256.0, 0.0, 0.0)\n"
        " local integer slot = 0\n"
        " call BJassAssert(restored != null, \"carrier snapshot not restored\")\n"
        " call BJassAssert(UnitInventorySize(restored) == 6, \"restored capacity incorrect\")\n"
        " loop\n"
        "  exitwhen slot >= 6\n"
        "  call BJassAssert(UnitItemInSlot(restored, slot) != null, \"missing cached stash item\")\n"
        "  call BJassAssert(GetItemTypeId(UnitItemInSlot(restored, slot)) == 'ratf', \"wrong item rawcode\")\n"
        "  call BJassAssert(GetItemCharges(UnitItemInSlot(restored, slot)) == slot + 2, \"cached charges changed\")\n"
        "  set slot = slot + 1\n"
        " endloop\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " local unit stash = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        " local item itemToMove = null\n"
        " local integer slot = 0\n"
        " set stashCarrier = CreateUnit(Player(0), 'Hpal', 128.0, 0.0, 0.0)\n"
        " call ShowUnit(stashCarrier, false)\n"
        " set stashCache = InitGameCache(\"Campaigns.w3v\")\n"
        " call FlushStoredMission(stashCache, \"OrcX02\")\n"
        " loop\n"
        "  exitwhen slot >= 6\n"
        "  set itemToMove = CreateItem('ratf', 16.0, 0.0)\n"
        "  call SetItemCharges(itemToMove, slot + 2)\n"
        "  call BJassAssert(UnitAddItem(stash, itemToMove), \"stash insertion failed\")\n"
        "  set slot = slot + 1\n"
        " endloop\n"
        " set slot = 0\n"
        " loop\n"
        "  exitwhen slot >= 6\n"
        "  call BJassAssert(UnitAddItem(stashCarrier, UnitItemInSlot(stash, slot)), \"stash transfer failed\")\n"
        "  set slot = slot + 1\n"
        " endloop\n"
        " call BJassAssert(StoreUnit(stashCache, \"OrcX02\", \"Stash\", stashCarrier), \"StoreUnit failed\")\n"
        " call RemoveUnit(stashCarrier)\n"
        " call BJassAssert(SaveGameCache(stashCache), \"SaveGameCache failed\")\n"
        "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = globals.edicts + i;
        if (!ent->inuse || ent->class_id != MAKEFOURCC('H','p','a','l') ||
            fabsf(ent->s.origin2.x - 128.0f) >= 0.01f) continue;
        carrier = ent;
        FOR_LOOP(slot, MAX_INVENTORY) held[slot] = G_InventoryItem(ent, slot);
        break;
    }
    T_NOT_NULL(carrier);
    if (carrier) {
        T_ASSERT(G_IsDeferredFree(carrier));
        FOR_LOOP(slot, CLASSIC_INVENTORY) T_NOT_NULL(held[slot]);
        G_RunDeferredFrees();
        T_ASSERT(!carrier->inuse);
        FOR_LOOP(slot, CLASSIC_INVENTORY) {
            T_NOT_NULL(held[slot]);
            if (held[slot]) T_ASSERT(!held[slot]->inuse);
        }
        jass_callbyname(level.vm, "verifyStash", true);
        jass_runevents(level.vm);
        T_ASSERT(!jass_rterror_pending(level.vm));
    }
    gi.CvarString = old_cvar;
    gi.ScriptScopeIdentity = old_scope;
}

/* Sparse stash inventories must preserve empty slot positions as well as
 * item IDs and charges when the temporary carrier is retired. */
TEST(wc3_api, rexxar_stash_cache_sparse_slots_survive_carrier_removal) {
    cstring_t (*old_cvar)(cstring_t, cstring_t) = gi.CvarString;
    cstring_t (*old_scope)(void) = gi.ScriptScopeIdentity;
    edict_t *carrier = NULL;

    setup_test_world();
    gi.CvarString = gamecache_memory_cvar;
    gi.ScriptScopeIdentity = test_gamecache_scope_identity;
    strlcpy(test_gamecache_scope, "dddddddddddddddddddddddddddddddd", sizeof(test_gamecache_scope));
    T_ASSERT(run_test_jass(
        "globals\n"
        " gamecache stashCache = null\n"
        " unit stashCarrier = null\n"
        "endglobals\n"
        "function verifySparseStash takes nothing returns nothing\n"
        " local unit restored = RestoreUnit(stashCache, \"OrcX02\", \"Stash\", Player(0), 256.0, 0.0, 0.0)\n"
        " local item first\n"
        " local item last\n"
        " local integer n = 1\n"
        " call BJassAssert(restored != null, \"sparse carrier snapshot missing\")\n"
        " call BJassAssert(UnitInventorySize(restored) == 6, \"inventory capacity lost\")\n"
        " set first = UnitItemInSlot(restored, 0)\n"
        " set last = UnitItemInSlot(restored, 5)\n"
        " call BJassAssert(first != null and last != null, \"edge slots missing\")\n"
        " call BJassAssert(GetItemTypeId(first) == 'ratf', \"first item changed\")\n"
        " call BJassAssert(GetItemTypeId(last) == 'spro', \"last item changed\")\n"
        " call BJassAssert(GetItemCharges(first) == 3, \"first charges changed\")\n"
        " call BJassAssert(GetItemCharges(last) == 7, \"last charges changed\")\n"
        " loop\n"
        "  exitwhen n >= 5\n"
        "  call BJassAssert(UnitItemInSlot(restored, n) == null, \"empty slot filled\")\n"
        "  set n = n + 1\n"
        " endloop\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " local item first\n"
        " local item last\n"
        " set stashCarrier = CreateUnit(Player(0), 'Hpal', 128.0, 0.0, 0.0)\n"
        " call ShowUnit(stashCarrier, false)\n"
        " set stashCache = InitGameCache(\"Campaigns.w3v\")\n"
        " call FlushStoredMission(stashCache, \"OrcX02\")\n"
        " call BJassAssert(UnitAddItemToSlotById(stashCarrier, 'ratf', 0), \"first insert failed\")\n"
        " call BJassAssert(UnitAddItemToSlotById(stashCarrier, 'spro', 5), \"last insert failed\")\n"
        " set first = UnitItemInSlot(stashCarrier, 0)\n"
        " set last = UnitItemInSlot(stashCarrier, 5)\n"
        " call SetItemCharges(first, 3)\n"
        " call SetItemCharges(last, 7)\n"
        " call BJassAssert(StoreUnit(stashCache, \"OrcX02\", \"Stash\", stashCarrier), \"StoreUnit failed\")\n"
        " call RemoveUnit(stashCarrier)\n"
        " call BJassAssert(SaveGameCache(stashCache), \"SaveGameCache failed\")\n"
        "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = globals.edicts + i;
        if (ent->inuse && ent->class_id == MAKEFOURCC('H','p','a','l') &&
            fabsf(ent->s.origin2.x - 128.0f) < 0.01f) {
            carrier = ent;
            break;
        }
    }
    T_NOT_NULL(carrier);
    if (carrier) {
        T_ASSERT(G_IsDeferredFree(carrier));
        G_RunDeferredFrees();
        T_ASSERT(!carrier->inuse);
        jass_callbyname(level.vm, "verifySparseStash", true);
        jass_runevents(level.vm);
        T_ASSERT(!jass_rterror_pending(level.vm));
    }
    gi.CvarString = old_cvar;
    gi.ScriptScopeIdentity = old_scope;
}

TEST(wc3_api, gamecache_restore_preserves_hero_progression) {
    edict_t *restored = NULL;

    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit restoredHero = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  local gamecache c = InitGameCache(\"oww-test-hero-memory-only.w3v\")\n"
        "  local unit h = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "  call FlushStoredMission(c, \"Human01\")\n"
        "  call SetHeroLevel(h, 2, false)\n"
        "  call SelectHeroSkill(h, 'AHhb')\n"
        "  call BJassAssert(StoreUnit(c, \"Human01\", \"Arthas\", h), \"StoreUnit failed\")\n"
        "  set restoredHero = RestoreUnit(c, \"Human01\", \"Arthas\", Player(0), 128.0, 64.0, 90.0)\n"
        "  call BJassAssert(restoredHero != null, \"RestoreUnit returned null\")\n"
        "  call BJassAssert(GetHeroLevel(restoredHero) == 2, \"hero level was not restored\")\n"
        "  call BJassAssert(GetUnitAbilityLevel(restoredHero, 'AHhb') == 1, \"learned rank was not restored\")\n"
        "endfunction\n"));

    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = globals.edicts + i;
        if (ent->inuse && ent->class_id == MAKEFOURCC('H','p','a','l') &&
            fabsf(ent->s.origin2.x - 128.0f) < 0.01f &&
            fabsf(ent->s.origin2.y - 64.0f) < 0.01f) {
            restored = ent;
            break;
        }
    }
    T_NOT_NULL(restored);
    T_EQ((int)restored->unit_state->hero.level, 2);
    T_EQ((int)restored->unit_state->hero.skillpoints, 1);
    T_EQ((int)restored->unit_state->ranks[0].code, (int)MAKEFOURCC('A','H','h','b'));
    T_EQ((int)restored->unit_state->ranks[0].level, 1);
}

TEST(wc3_api, gamecache_restore_dead_hero_at_quarter_health) {
    edict_t *restored = NULL;

    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit restoredDeadHero = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  local gamecache c = InitGameCache(\"oww-test-dead-hero-memory-only.w3v\")\n"
        "  local unit h = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "  call FlushStoredMission(c, \"Human01\")\n"
        "  call SetHeroLevel(h, 2, false)\n"
        "  call KillUnit(h)\n"
        "  call BJassAssert(StoreUnit(c, \"Human01\", \"Arthas\", h), \"StoreUnit failed for dead hero\")\n"
        "  set restoredDeadHero = RestoreUnit(c, \"Human01\", \"Arthas\", Player(0), 256.0, 64.0, 90.0)\n"
        "  call BJassAssert(restoredDeadHero != null, \"RestoreUnit returned null for dead hero\")\n"
        "endfunction\n"));

    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = globals.edicts + i;
        if (ent->inuse && ent->class_id == MAKEFOURCC('H','p','a','l') &&
            fabsf(ent->s.origin2.x - 256.0f) < 0.01f &&
            fabsf(ent->s.origin2.y - 64.0f) < 0.01f) {
            restored = ent;
            break;
        }
    }
    T_NOT_NULL(restored);
    T_ASSERT(restored->health.max_value > 0.0f);
    T_FEQ(restored->health.value, restored->health.max_value * 0.25f, 0.01f);
    T_ASSERT(!M_IsDead(restored));
}

TEST(wc3_api, gamecache_restore_preserves_explicit_red_unit_color) {
    edict_t *restored = NULL;
    uint32_t color = 99;

    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit restoredUnit = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  local gamecache c = InitGameCache(\"oww-test-color-memory-only.w3v\")\n"
        "  local unit u = CreateUnit(Player(4), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call FlushStoredMission(c, \"Human01\")\n"
        "  call SetUnitColor(u, PLAYER_COLOR_RED)\n"
        "  call BJassAssert(StoreUnit(c, \"Human01\", \"Guard\", u), \"StoreUnit failed\")\n"
        "  set restoredUnit = RestoreUnit(c, \"Human01\", \"Guard\", Player(4), 192.0, 64.0, 0.0)\n"
        "  call BJassAssert(restoredUnit != null, \"RestoreUnit returned null\")\n"
        "endfunction\n"));

    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = globals.edicts + i;
        if (ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o') &&
            fabsf(ent->s.origin2.x - 192.0f) < 0.01f &&
            fabsf(ent->s.origin2.y - 64.0f) < 0.01f) {
            restored = ent;
            break;
        }
    }
    T_NOT_NULL(restored);
    T_EQ(unit_team_color(restored), 0);
    T_ASSERT(G_GetUnitColorOverride(restored, &color));
    T_EQ(color, 0);
}

#endif
