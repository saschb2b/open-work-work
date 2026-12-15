#ifdef BZ_TESTS
#include "t_utils.h"
#include "../g_save.h"
#include "script/handle_ids.h"

TEST(wc3_jass_handle_ids, creation_order_precedes_reverse_queries) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local timer first = CreateTimer()\n"
        "  local timer second = CreateTimer()\n"
        "  local group g = CreateGroup()\n"
        "  local location unread = Location(1.0, 2.0)\n"
        "  local trigger tr = CreateTrigger()\n"
        "  local force f = CreateForce()\n"
        "  local rect r = Rect(0.0, 0.0, 10.0, 10.0)\n"
        "  local integer lastId = GetHandleId(r)\n"
        "  local integer forceId = GetHandleId(f)\n"
        "  local integer triggerId = GetHandleId(tr)\n"
        "  local integer groupId = GetHandleId(g)\n"
        "  local integer secondId = GetHandleId(second)\n"
        "  local integer firstId = GetHandleId(first)\n"
        "  call BJassAssert(firstId >= 1048576, \"allocated handles start in the object range\")\n"
        "  call BJassAssert(secondId == firstId + 1 and groupId == firstId + 2, \"timer and group creation order\")\n"
        "  call BJassAssert(triggerId == firstId + 4, \"the unread location consumed an id\")\n"
        "  call BJassAssert(forceId == firstId + 5 and lastId == firstId + 6, \"force and rect complete the sequence\")\n"
        "  call BJassAssert(GetHandleId(first) == firstId, \"repeat reads keep the same id\")\n"
        "  call BJassAssert(GetHandleId(null) == 0 and GetHandleId(RACE_ORC) == 2, \"null and enum controls\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_handle_ids, reused_group_slot_keeps_distinct_hashtable_keys) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local hashtable ht = InitHashtable()\n"
        "  local group dead = CreateGroup()\n"
        "  local group fresh = null\n"
        "  local integer oldId = GetHandleId(dead)\n"
        "  call SaveInteger(ht, oldId, 0, 117)\n"
        "  call DestroyGroup(dead)\n"
        "  set fresh = CreateGroup()\n"
        "  call SaveInteger(ht, GetHandleId(fresh), 0, 218)\n"
        "  call BJassAssert(dead != fresh and GetHandleId(dead) == oldId, \"the dead group keeps its identity\")\n"
        "  call BJassAssert(LoadInteger(ht, oldId, 0) == 117, \"the fresh group did not overwrite the old key\")\n"
        "  call BJassAssert(LoadInteger(ht, GetHandleId(fresh), 0) == 218, \"the fresh group's key works\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_handle_ids, save_keeps_old_keys_live_ids_and_retired_ids) {
    cstring_t const path = Test_TempPath("wc3-jass-handle-ids.sav");
    bool const prepared = run_test_jass(
        "globals\n"
        "  hashtable ht = null\n"
        "  group prior = null\n"
        "  group live = null\n"
        "  group unread = null\n"
        "  handle priorAlias = null\n"
        "  handle liveAlias = null\n"
        "  location point = null\n"
        "  integer oldId = 0\n"
        "  integer liveId = 0\n"
        "  integer pointId = 0\n"
        "endglobals\n"
        "function H2I takes handle h returns integer\n"
        "  return h\n"
        "  return 0\n"
        "endfunction\n"
        "function I2G takes integer id returns group\n"
        "  return id\n"
        "  return null\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set ht = InitHashtable()\n"
        "  set prior = CreateGroup()\n"
        "  set priorAlias = prior\n"
        "  set oldId = GetHandleId(prior)\n"
        "  call SaveInteger(ht, oldId, 0, 117)\n"
        "  call SaveGroupHandle(ht, oldId, 1, prior)\n"
        "  call DestroyGroup(prior)\n"
        "  set live = CreateGroup()\n"
        "  set liveAlias = live\n"
        "  set liveId = GetHandleId(live)\n"
        "  call SaveInteger(ht, liveId, 0, 218)\n"
        "  call SaveGroupHandle(ht, liveId, 1, live)\n"
        "  set point = Location(1.0, 2.0)\n"
        "  set pointId = GetHandleId(point)\n"
        "  call RemoveLocation(point)\n"
        "  call BJassAssert(H2I(live) == liveId, \"legacy handle conversion shares the same id\")\n"
        "  set unread = CreateGroup()\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  local timer t = CreateTimer()\n"
        "  local group g = CreateGroup()\n"
        "  local integer gId = GetHandleId(g)\n"
        "  local integer tId = GetHandleId(t)\n"
        "  call BJassAssert(prior != null and prior != live, \"the retired variable keeps a distinct identity\")\n"
        "  call BJassAssert(priorAlias == prior and liveAlias == live, \"aliases of both lifetimes survive\")\n"
        "  call BJassAssert(GetHandleId(priorAlias) == oldId and GetHandleId(liveAlias) == liveId, \"generic handles retain their concrete ids\")\n"
        "  call BJassAssert(GetHandleId(prior) == oldId and GetHandleId(live) == liveId, \"group ids survive\")\n"
        "  call BJassAssert(GetHandleId(point) == pointId and GetLocationX(point) == 0.0, \"retired location id survives\")\n"
        "  call BJassAssert(LoadInteger(ht, oldId, 0) == 117 and LoadInteger(ht, liveId, 0) == 218, \"numeric keys survive\")\n"
        "  call BJassAssert(LoadGroupHandle(ht, oldId, 1) == null, \"a stale table handle still loads as null\")\n"
        "  call BJassAssert(LoadGroupHandle(ht, liveId, 1) == live and I2G(liveId) == live, \"live aliases agree\")\n"
        "  call BJassAssert(GetHandleId(LoadGroupHandle(ht, liveId, 1)) == liveId, \"the table alias captures the restored id\")\n"
        "  call BJassAssert(GetHandleId(unread) == pointId + 1 and tId == pointId + 2 and gId == pointId + 3, \"sequence continues after restore\")\n"
        "endfunction\n");
    T_ASSERT(prepared);
    if (!prepared) return;

    bool const saved = WriteGame(path);
    T_ASSERT(saved);
    if (saved) {
        bool const loaded = ReadGame(path);
        T_ASSERT(loaded);
        if (loaded) {
            jass_callbyname(level.vm, "Verify", false);
            T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
        }
    }
    remove(path);
}

TEST(wc3_jass_handle_ids, cursor_skips_the_hashtable_and_event_ranges_and_stops_before_regions) {
    bool const prepared = run_test_jass(
        "function Next takes nothing returns nothing\n"
        "  call CreateGroup()\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "endfunction\n");
    T_ASSERT(prepared);
    if (!prepared) return;
    level.last_jass_object_id = JASS_HASHTABLE_ID_FIRST - 2;
    jass_callbyname(level.vm, "Next", false);
    T_EQ(level.last_jass_object_id, JASS_HASHTABLE_ID_FIRST - 1);
    jass_callbyname(level.vm, "Next", false);
    T_EQ(level.last_jass_object_id, JASS_HASHTABLE_ID_FIRST + MAX_HASHTABLES);
    level.last_jass_object_id = JASS_EVENT_ID_FIRST - 2;
    jass_callbyname(level.vm, "Next", false);
    T_EQ(level.last_jass_object_id, JASS_EVENT_ID_FIRST - 1);
    jass_callbyname(level.vm, "Next", false);
    T_EQ(level.last_jass_object_id, JASS_EVENT_ID_FIRST + MAX_EVENTS);
    T_ASSERT(!jass_rterror_pending(level.vm));
    uint32_t const groups = level.num_groups;
    level.last_jass_object_id = REGION_HANDLE_ID_BASE - 1;
    jass_callbyname(level.vm, "Next", false);
    T_STREQ(jass_rterror_message(level.vm), "JASS object id range exhausted");
    T_EQ(level.last_jass_object_id, REGION_HANDLE_ID_BASE - 1);
    T_EQ(level.num_groups, groups);
}

TEST(wc3_jass_handle_ids, a_reused_timer_slot_rejects_mutation_through_the_old_lifetime) {
    bool const prepared = run_test_jass(
        "globals\n"
        "  timer old = null\n"
        "  integer oldId = 0\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set old = CreateTimer()\n"
        "  set oldId = GetHandleId(old)\n"
        "  call TimerStart(old, 2.0, false, null)\n"
        "  call PauseTimer(old)\n"
        "  call TimerStart(old, 3.0, false, null)\n"
        "  call BJassAssert(GetHandleId(old) == oldId, \"scheduling leaves identity alone\")\n"
        "  call DestroyTimer(old)\n"
        "endfunction\n"
        "function Reuse takes nothing returns nothing\n"
        "  local timer fresh = CreateTimer()\n"
        "  call BJassAssert(fresh != old and GetHandleId(fresh) == oldId + 1, \"the new lifetime has its own id\")\n"
        "  call BJassAssert(GetHandleId(old) == oldId and old != null, \"the old handle keeps its identity\")\n"
        "  call TimerStart(fresh, 5.0, false, null)\n"
        "  call TimerStart(old, 1.0, false, null)\n"
        "  call DestroyTimer(old)\n"
        "  call BJassAssert(TimerGetTimeout(fresh) == 5.0, \"the old handle cannot mutate the replacement\")\n"
        "endfunction\n");
    T_ASSERT(prepared);
    if (!prepared) return;
    uint32_t const timers = level.num_timers;
    level.time += 11000;
    jass_callbyname(level.vm, "Reuse", false);
    T_EQ(level.num_timers, timers);
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
}

static void handle_ids_map_yield(void) {}

TEST(wc3_jass_handle_ids, map_replacement_restarts_the_cursor) {
    cstring_t const script =
        "function main takes nothing returns nothing\n"
        "  call CreateGroup()\n"
        "  call CreateTimer()\n"
        "endfunction\n";
    T_ASSERT(run_test_jass(script));
    T_EQ(level.last_jass_object_id, JASS_OBJECT_ID_FIRST + 1);
    G_SpawnEntities("Maps/TestHandleIds.w3x", handle_ids_map_yield);
    T_EQ(level.last_jass_object_id, 0u);
    T_ASSERT(run_test_jass(script));
    T_EQ(level.last_jass_object_id, JASS_OBJECT_ID_FIRST + 1);
}

static int32_t handle_ids_fallback_player_collision(handle_t value) {
    return value ? (int32_t)G_JassFallbackId(JASS_OBJECT_ID_FIRST - 1) : 0;
}

extern jassModule_t jass_funcs[];
extern jassRawcode_t jass_rawcodes[];

TEST(wc3_jass_handle_ids, reserved_pointer_hashes_use_signed_legacy_keys_through_reload) {
    T_EQ(G_JassFallbackId(0), 0x80000000u);
    T_EQ(G_JassFallbackId(JASS_OBJECT_ID_FIRST - 1), (JASS_OBJECT_ID_FIRST - 1) | 0x80000000u);
    T_EQ(G_JassFallbackId(JASS_OBJECT_ID_FIRST), JASS_OBJECT_ID_FIRST | 0x80000000u);
    T_EQ(G_JassFallbackId(REGION_HANDLE_ID_BASE - 1), (REGION_HANDLE_ID_BASE - 1) | 0x80000000u);
    T_EQ(G_JassFallbackId(REGION_HANDLE_ID_BASE), REGION_HANDLE_ID_BASE);
    /* Supply a fixed hash at the player boundary without relying on process pointer addresses. */
    jass_sethost(&(jassHost_t){ .MemAlloc = gi.MemAlloc, .MemFree = gi.MemFree, .natives = jass_funcs,
        .rawcodes = jass_rawcodes, .HandleId = handle_ids_fallback_player_collision });
    level.vm = jass_newstate();
    char source[] =
        "type location extends handle\n"
        "native Location takes real x, real y returns location\n"
        "native GetHandleId takes handle h returns integer\n"
        "native BJassAssert takes boolean passed, string message returns nothing\n"
        "globals\n"
        "  location point = null\n"
        "  integer key = 0\n"
        "endglobals\n"
        "function H2I takes handle h returns integer\n"
        "  return h\n"
        "  return 0\n"
        "endfunction\n"
        "function I2L takes integer i returns location\n"
        "  return i\n"
        "  return null\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(key < 0 and key == GetHandleId(point), \"a reserved hash is a signed legacy key\")\n"
        "  call BJassAssert(I2L(key) == point, \"the signed key names its saved alias\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set point = Location(1.0, 0.0)\n"
        "  set key = H2I(point)\n"
        "  call Verify()\n"
        "endfunction\n";
    bool const parsed = jass_dobuffer(level.vm, source);
    T_ASSERT(parsed);
    if (!parsed) return;
    jass_callbyname(level.vm, "main", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    cstring_t const path = Test_TempPath("wc3-jass-signed-handle-key.sav");
    bool const saved = WriteGame(path);
    T_ASSERT(saved);
    if (saved) {
        bool const loaded = ReadGame(path);
        T_ASSERT(loaded);
        if (loaded) {
            jass_callbyname(level.vm, "Verify", false);
            T_ASSERT(!jass_rterror_pending(level.vm));
        }
    }
    remove(path);
}
#endif
