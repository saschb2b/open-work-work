/*
 * t_gamecache_inventory.c — StoreUnit and RestoreUnit keep a custom map's inventory past six slots (#2214). A unit
 * OwwSetUnitInventorySize gave eight slots comes back from the cache file with eight slots and every item; a
 * retail-size unit comes back as before, and a cache written before the slots were stored (file version 3) still loads.
 */
#ifdef BZ_TESTS

#include "t_utils.h"
#include "script/game_cache.h"

#define GCINV_CACHE "OwwTestInventory.w3v" // the cache the scripts open; G_GameCachePath names its file after it

static PATHSTR gcinv_file; /* the one file every cache name resolves to while a test runs */

static cstring_t gcinv_scope(void) { return "gcinv"; }
static cstring_t gcinv_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "wc3_gamecache_mode") ? "disk" : fallback;
}
static bool gcinv_storage(gameStorageKind_t kind, gameStorageAccess_t access, cstring_t name, string_t out,
                          uint32_t size) {
    (void)kind, (void)access, (void)name;
    return snprintf(out, size, "%s", gcinv_file) < (int)size;
}

/* Runs `script` on a custom map with the game cache on disk, in a file of the test's own. */
static bool gcinv_run(cstring_t script) {
    cstring_t (*cvar)(cstring_t, cstring_t) = gi.CvarString;
    cstring_t (*scope)(void) = gi.ScriptScopeIdentity;
    __typeof__(gi.StoragePath) storage = gi.StoragePath;
    bool ok;

    gi.CvarString = gcinv_cvar, gi.ScriptScopeIdentity = gcinv_scope, gi.StoragePath = gcinv_storage;
    ok = run_test_jass_reforged(script);
    gi.CvarString = cvar, gi.ScriptScopeIdentity = scope, gi.StoragePath = storage;
    remove(gcinv_file);
    return ok;
}

static void gcinv_world(void) {
    setup_test_world();
    ((mapInfo_t *)level.mapinfo)->flags = 0;
    strlcpy(gcinv_file, Test_TempPath("gamecache-inventory.orcgc"), sizeof(gcinv_file));
    remove(gcinv_file);
}

static void gcinv_u32(FILE *f, uint32_t value) {
    uint8_t const bytes[4] = { value & 0xff, (value >> 8) & 0xff, (value >> 16) & 0xff, (value >> 24) & 0xff };
    fwrite(bytes, 1, sizeof(bytes), f);
}

static void gcinv_str(FILE *f, cstring_t value) {
    uint8_t const len[2] = { (uint8_t)strlen(value), 0 };
    fwrite(len, 1, sizeof(len), f), fwrite(value, 1, strlen(value), f);
}

/* An eight-slot Hero is stored, the cache saved and opened again, and RestoreUnit gives back eight slots with the
 * items of slots 1 and 8. */
TEST(wc3_gamecache_inventory, eight_slots_and_the_size_round_trip_through_the_file) {
    gcinv_world();
    T_ASSERT(gcinv_run(
        "function main takes nothing returns nothing\n"
        "  local gamecache c = InitGameCache(\"" GCINV_CACHE "\")\n"
        "  local unit u = CreateUnit(Player(0), 'Hpal', 0, 0, 0)\n"
        "  call OwwSetUnitInventorySize(u, 8)\n"
        "  call UnitAddItemToSlotById(u, 'ratf', 0)\n"
        "  call UnitAddItemToSlotById(u, 'rde2', 7)\n"
        "  call BJassAssert(StoreUnit(c, \"m\", \"k\", u), \"StoreUnit\")\n"
        "  call BJassAssert(SaveGameCache(c), \"SaveGameCache\")\n"
        "  call RemoveUnit(u)\n"
        "  set c = InitGameCache(\"" GCINV_CACHE "\")\n"
        "  set u = RestoreUnit(c, \"m\", \"k\", Player(0), 0, 0, 0)\n"
        "  call BJassAssert(UnitInventorySize(u) == 8, \"restored with eight\")\n"
        "  call BJassAssert(GetItemTypeId(UnitItemInSlot(u, 0)) == 'ratf', \"slot 1 restored\")\n"
        "  call BJassAssert(GetItemTypeId(UnitItemInSlot(u, 7)) == 'rde2', \"slot 8 restored\")\n"
        "endfunction\n"));
}

/* A Hero no script resized keeps its inventory ability's six slots through the cache, its sixth item included. */
TEST(wc3_gamecache_inventory, retail_size_hero_comes_back_with_six) {
    gcinv_world();
    T_ASSERT(gcinv_run(
        "function main takes nothing returns nothing\n"
        "  local gamecache c = InitGameCache(\"" GCINV_CACHE "\")\n"
        "  local unit u = CreateUnit(Player(0), 'Hpal', 0, 0, 0)\n"
        "  call UnitAddItemToSlotById(u, 'ratf', 5)\n"
        "  call BJassAssert(StoreUnit(c, \"m\", \"k\", u), \"StoreUnit\")\n"
        "  call BJassAssert(SaveGameCache(c), \"SaveGameCache\")\n"
        "  call RemoveUnit(u)\n"
        "  set c = InitGameCache(\"" GCINV_CACHE "\")\n"
        "  set u = RestoreUnit(c, \"m\", \"k\", Player(0), 0, 0, 0)\n"
        "  call BJassAssert(UnitInventorySize(u) == 6, \"restored with six\")\n"
        "  call BJassAssert(GetItemTypeId(UnitItemInSlot(u, 5)) == 'ratf', \"slot 6 restored\")\n"
        "endfunction\n"));
}

/* A version-3 file, the players' campaign progress before the slots were stored, still loads: its Hero comes back
 * with six slots and its items. */
TEST(wc3_gamecache_inventory, version_three_cache_still_loads) {
    FILE *f;

    gcinv_world();
    f = fopen(gcinv_file, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fwrite("ORGCACHE", 1, 8, f);
    gcinv_u32(f, 3), gcinv_u32(f, 1);
    fputc(GAMECACHE_UNIT, f), gcinv_str(f, "m"), gcinv_str(f, "k");
    gcinv_u32(f, MAKEFOURCC('H','p','a','l'));
    FOR_LOOP(i, 10) gcinv_u32(f, i ? 0 : 1); /* level 1, attributes, xp, suspend, skill points, tome gains */
    FOR_LOOP(i, GAMECACHE_ABILITIES * 2) gcinv_u32(f, 0);
    FOR_LOOP(i, 4) gcinv_u32(f, 0x42c80000u); /* health and mana, value and max: 100.0f */
    gcinv_u32(f, 0);
    FOR_LOOP(i, CLASSIC_INVENTORY) gcinv_u32(f, i ? 0 : MAKEFOURCC('r','a','t','f')), gcinv_u32(f, 0);
    fclose(f);
    T_ASSERT(gcinv_run(
        "function main takes nothing returns nothing\n"
        "  local gamecache c = InitGameCache(\"" GCINV_CACHE "\")\n"
        "  local unit u = RestoreUnit(c, \"m\", \"k\", Player(0), 0, 0, 0)\n"
        "  call BJassAssert(u != null, \"version 3 Hero restored\")\n"
        "  call BJassAssert(UnitInventorySize(u) == 6, \"restored with six\")\n"
        "  call BJassAssert(GetItemTypeId(UnitItemInSlot(u, 0)) == 'ratf', \"slot 1 restored\")\n"
        "endfunction\n"));
}

#endif
