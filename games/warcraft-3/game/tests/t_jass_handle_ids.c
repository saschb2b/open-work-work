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

TEST(wc3_jass_handle_ids, cursor_is_continuous_and_stops_before_regions) {
    bool const prepared = run_test_jass(
        "function Next takes nothing returns nothing\n"
        "  call CreateGroup()\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "endfunction\n");
    T_ASSERT(prepared);
    if (!prepared) return;
    /* Hashtables and events now draw from the unified counter, leaving no artificial gaps at +0x3000 or +0x5000. */
    level.last_jass_object_id = HASHTABLE_HANDLE_ID_BASE + 0x2FFFu;
    jass_callbyname(level.vm, "Next", false);
    T_EQ(level.last_jass_object_id, HASHTABLE_HANDLE_ID_BASE + 0x3000u);
    level.last_jass_object_id = HASHTABLE_HANDLE_ID_BASE + 0x4FFFu;
    jass_callbyname(level.vm, "Next", false);
    T_EQ(level.last_jass_object_id, HASHTABLE_HANDLE_ID_BASE + 0x5000u);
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

static char const handle_ids_dest_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"ID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"targType\"\nC;Y1;X4;K\"HP\"\nC;Y1;X5;K\"radius\"\n"
    "C;Y2;X1;K\"B0SH\"\nC;Y2;X2;K\"Doodads\\Test\\Test\"\nC;Y2;X3;K\"debris\"\nC;Y2;X4;K100\nC;Y2;X5;K16\n"
    "E\n";

static char const handle_ids_all_families_jass[] =
    "globals\n"
    "  integer array udg_data\n"
    "endglobals\n"
    "function H2I takes handle h returns integer\n"
    "  return h\n"
    "  return 0\n"
    "endfunction\n"
    "function I2U takes integer id returns unit\n"
    "  return id\n"
    "  return null\n"
    "endfunction\n"
    "function I2E takes integer id returns effect\n"
    "  return id\n"
    "  return null\n"
    "endfunction\n"
    "function Cond takes nothing returns boolean\n"
    "  return true\n"
    "endfunction\n"
    "function Act takes nothing returns nothing\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local player numbered = Player(0)\n"
    "  local timer t1 = CreateTimer()\n"
    "  local unit u1 = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
    "  local item it1 = CreateItem('spro', 64.0, 0.0)\n"
    "  local destructable d1 = CreateDestructable('B0SH', 128.0, 0.0, 0.0, 1.0, 0)\n"
    "  local group g1 = CreateGroup()\n"
    "  local location l1 = Location(1.0, 2.0)\n"
    "  local trigger tr1 = CreateTrigger()\n"
    "  local force f1 = CreateForce()\n"
    "  local rect r1 = Rect(0.0, 0.0, 10.0, 10.0)\n"
    "  local effect ef1 = AddSpecialEffect(\"Abilities\\\\Spells\\\\Human\\\\Heal\\\\HealTarget.mdl\", 0.0, 0.0)\n"
    "  local weathereffect we1 = AddWeatherEffect(r1, 'RAhr')\n"
    "  local dialog dlg1 = DialogCreate()\n"
    "  local button btn1 = DialogAddButton(dlg1, \"OK\", 0)\n"
    "  local multiboard mb1 = CreateMultiboard()\n"
    "  local multiboarditem mbi1\n"
    "  local leaderboard lb1\n"
    "  local quest q1\n"
    "  local questitem qi1\n"
    "  local region reg1\n"
    "  local fogmodifier fm1\n"
    "  local hashtable ht1\n"
    "  local gamecache gc1\n"
    "  local sound snd1\n"
    "  local camerasetup cs1\n"
    "  local timerdialog td1\n"
    "  local itempool ip1\n"
    "  local conditionfunc cf1\n"
    "  local triggercondition tc1\n"
    "  local triggeraction ta1\n"
    "  local event ev1\n"
    "  local lightning lt1\n"
    "  local image im1\n"
    "  local ubersplat ub1\n"
    "  local terraindeformation tdef1\n"
    "  local texttag tt1\n"
    "  local location ul1\n"
    "  local location csloc\n"
    "  local location rcloc\n"
    "  local rect wb\n"
    "  local timer t_end\n"
    "  local integer id_end\n"
    "  local integer id_wb\n"
    "  local integer id_rcloc\n"
    "  local integer id_csloc\n"
    "  local integer id_ul1\n"
    "  local integer id_ev1\n"
    "  local integer id_ta1\n"
    "  local integer id_tc1\n"
    "  local integer id_cf1\n"
    "  local integer id_ip1\n"
    "  local integer id_td1\n"
    "  local integer id_cs1\n"
    "  local integer id_snd1\n"
    "  local integer id_gc1\n"
    "  local integer id_ht1\n"
    "  local integer id_fm1\n"
    "  local integer id_reg1\n"
    "  local integer id_qi1\n"
    "  local integer id_q1\n"
    "  local integer id_lb1\n"
    "  local integer id_mbi1\n"
    "  local integer id_mb1\n"
    "  local integer id_btn1\n"
    "  local integer id_dlg1\n"
    "  local integer id_ef1\n"
    "  local integer id_r1\n"
    "  local integer id_f1\n"
    "  local integer id_tr1\n"
    "  local integer id_l1\n"
    "  local integer id_g1\n"
    "  local integer id_d1\n"
    "  local integer id_it1\n"
    "  local integer id_u1\n"
    "  local integer b\n"
    "  call MultiboardSetRowCount(mb1, 1)\n"
    "  call MultiboardSetColumnCount(mb1, 1)\n"
    "  set mbi1 = MultiboardGetItem(mb1, 0, 0)\n"
    "  set lb1 = CreateLeaderboard()\n"
    "  set q1 = CreateQuest()\n"
    "  set qi1 = QuestCreateItem(q1)\n"
    "  set reg1 = CreateRegion()\n"
    "  set fm1 = CreateFogModifierRect(Player(0), FOG_OF_WAR_VISIBLE, r1, true, false)\n"
    "  set ht1 = InitHashtable()\n"
    "  set gc1 = InitGameCache(\"hid_all.w3v\")\n"
    "  set snd1 = CreateSound(\"Sound\\\\Interface\\\\Hint.wav\", false, false, false, 10, 10, \"\")\n"
    "  set cs1 = CreateCameraSetup()\n"
    "  set td1 = CreateTimerDialog(t1)\n"
    "  set ip1 = CreateItemPool()\n"
    "  set cf1 = Condition(function Cond)\n"
    "  set tc1 = TriggerAddCondition(tr1, cf1)\n"
    "  set ta1 = TriggerAddAction(tr1, function Act)\n"
    "  set ev1 = TriggerRegisterTimerEvent(tr1, 1.0, false)\n"
    "  set lt1 = AddLightning(\"CLPB\", false, 0.0, 0.0, 100.0, 100.0)\n"
    "  set im1 = CreateImage(\"ReplaceableTextures\\\\Splats\\\\AuraRune9b.blp\", 128.0, 128.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1)\n"
    "  set ub1 = CreateUbersplat(0.0, 0.0, \"OLAR\", 255, 255, 255, 255, false, false)\n"
    "  set tdef1 = TerrainDeformCrater(0.0, 0.0, 64.0, 16.0, 1000, false)\n"
    "  set tt1 = CreateTextTag()\n"
    "  set ul1 = GetUnitLoc(u1)\n"
    "  set csloc = CameraSetupGetDestPositionLoc(cs1)\n"
    "  set rcloc = GetStartLocationLoc(0)\n"
    "  set wb = GetWorldBounds()\n"
    "  set t_end = CreateTimer()\n"
    "  set id_end = GetHandleId(t_end)\n"
    "  set id_wb = GetHandleId(wb)\n"
    "  set id_rcloc = GetHandleId(rcloc)\n"
    "  set id_csloc = GetHandleId(csloc)\n"
    "  set id_ul1 = GetHandleId(ul1)\n"
    "  set id_ev1 = GetHandleId(ev1)\n"
    "  set id_ta1 = GetHandleId(ta1)\n"
    "  set id_tc1 = GetHandleId(tc1)\n"
    "  set id_cf1 = GetHandleId(cf1)\n"
    "  set id_ip1 = GetHandleId(ip1)\n"
    "  set id_td1 = GetHandleId(td1)\n"
    "  set id_cs1 = GetHandleId(cs1)\n"
    "  set id_snd1 = GetHandleId(snd1)\n"
    "  set id_gc1 = GetHandleId(gc1)\n"
    "  set id_ht1 = GetHandleId(ht1)\n"
    "  set id_fm1 = GetHandleId(fm1)\n"
    "  set id_reg1 = GetHandleId(reg1)\n"
    "  set id_qi1 = GetHandleId(qi1)\n"
    "  set id_q1 = GetHandleId(q1)\n"
    "  set id_lb1 = GetHandleId(lb1)\n"
    "  set id_mbi1 = GetHandleId(mbi1)\n"
    "  set id_mb1 = GetHandleId(mb1)\n"
    "  set id_btn1 = GetHandleId(btn1)\n"
    "  set id_dlg1 = GetHandleId(dlg1)\n"
    "  set id_ef1 = GetHandleId(ef1)\n"
    "  set id_r1 = GetHandleId(r1)\n"
    "  set id_f1 = GetHandleId(f1)\n"
    "  set id_tr1 = GetHandleId(tr1)\n"
    "  set id_l1 = GetHandleId(l1)\n"
    "  set id_g1 = GetHandleId(g1)\n"
    "  set id_d1 = GetHandleId(d1)\n"
    "  set id_it1 = GetHandleId(it1)\n"
    "  set id_u1 = GetHandleId(u1)\n"
    "  set b = GetHandleId(t1)\n"
    "  call BJassAssert(b >= 0x100000 and b < 0x104000, \"base starts in 0x100000+ range\")\n"
    "  call BJassAssert(id_u1 == b + 1 and id_it1 == b + 2 and id_d1 == b + 3, \"unit, item, destructable\")\n"
    "  call BJassAssert(id_g1 == b + 4 and id_l1 == b + 5 and id_tr1 == b + 6, \"group, loc, trigger\")\n"
    "  call BJassAssert(id_f1 == b + 7 and id_r1 == b + 8 and id_ef1 == b + 9, \"force, rect, effect\")\n"
    "  call BJassAssert(id_dlg1 == b + 10 and id_btn1 == b + 11 and id_mb1 == b + 12, \"dialog, button, multiboard\")\n"
    "  call BJassAssert(id_mbi1 == b + 13 and id_lb1 == b + 14 and id_q1 == b + 15, \"mbitem, leaderboard, quest\")\n"
    "  call BJassAssert(id_qi1 == b + 16 and id_reg1 == b + 17 and id_fm1 == b + 18, \"questitem, region, fogmod\")\n"
    "  call BJassAssert(id_ht1 == b + 19 and id_gc1 == b + 20 and id_snd1 == b + 21, \"hashtable, gamecache, sound\")\n"
    "  call BJassAssert(id_cs1 == b + 22 and id_td1 == b + 23 and id_ip1 == b + 24, \"camera, timerdialog, itempool\")\n"
    "  call BJassAssert(id_cf1 == b + 25 and id_tc1 == b + 26 and id_ta1 == b + 27, \"condfunc, trigcond, trigact\")\n"
    "  call BJassAssert(id_ev1 == b + 28, \"event shares the unified counter\")\n"
    "  call BJassAssert(id_ul1 == b + 29 and id_csloc == b + 30 and id_rcloc == b + 31, \"location getters allocate\")\n"
    "  call BJassAssert(id_wb == b + 32 and id_end == b + 33, \"world bounds and final timer\")\n"
    "  call BJassAssert(GetHandleId(tt1) == 99 and GetHandleId(lt1) == 1, \"texttag and lightning pools\")\n"
    "  call BJassAssert(GetHandleId(we1) > 0 and GetHandleId(we1) < 0x100000, \"weather pool outside 0x100000+\")\n"
    "  call BJassAssert(GetHandleId(im1) > 0 and GetHandleId(im1) < 0x100000, \"image pool outside 0x100000+\")\n"
    "  call BJassAssert(GetHandleId(ub1) > 0 and GetHandleId(ub1) < 0x100000, \"ubersplat pool outside 0x100000+\")\n"
    "  call BJassAssert(GetHandleId(tdef1) > 0 and GetHandleId(tdef1) < 0x100000, \"deform pool outside 0x100000+\")\n"
    "  set udg_data[id_u1 - 0x100000] = 101\n"
    "  set udg_data[id_it1 - 0x100000] = 102\n"
    "  set udg_data[id_d1 - 0x100000] = 103\n"
    "  set udg_data[id_ef1 - 0x100000] = 104\n"
    "  set udg_data[id_reg1 - 0x100000] = 105\n"
    "  set udg_data[id_ht1 - 0x100000] = 106\n"
    "  set udg_data[b - 0x100000] = 107\n"
    "  call BJassAssert(udg_data[GetHandleId(u1) - 0x100000] == 101 and udg_data[GetHandleId(ef1) - 0x100000] == 104, \"0x100000 array indexing works\")\n"
    "  call BJassAssert(udg_data[GetHandleId(reg1) - 0x100000] == 105 and udg_data[GetHandleId(ht1) - 0x100000] == 106, \"region and hashtable indexing works\")\n"
    "  call BJassAssert(H2I(u1) == id_u1 and I2U(id_u1) == u1, \"H2I/I2U round-trips consecutive unit id\")\n"
    "  call BJassAssert(H2I(ef1) == id_ef1 and I2E(id_ef1) == ef1, \"H2I/I2E round-trips consecutive effect id\")\n"
    "  call BJassAssert(GetHandleId(null) == 0 and GetHandleId(RACE_HUMAN) == 1 and GetHandleId(PLAYER_COLOR_RED) == 0, \"null and enums\")\n"
    "  call BJassAssert(GetHandleId(ConvertAttackType(0)) == 0 and GetHandleId(ConvertDamageType(4)) == 4, \"combat enums\")\n"
    "  call BJassAssert(GetHandleId(Player(0)) >= 0x100000 and GetHandleId(Player(0)) == GetHandleId(numbered) and GetHandleId(Player(1)) > id_ef1, \"player ids\")\n"
    "endfunction\n";

/* All measured 1.29.2 agent families share one consecutive 0x100000+ sequence in creation order, while non-agent
 * graphical pools (texttag, lightning, weathereffect, image, ubersplat, terraindeformation) stay outside it (#1917). */
TEST(wc3_jass_handle_ids, all_agent_families_share_one_consecutive_sequence_and_array_indexing) {
    slkTestData_t *rows = parse_slk_string(handle_ids_dest_slk), *old_rows;
    reset_entities();
    setup_test_world();
    old_rows = G_SetSLKRows("DestructableData", rows);
    bool const ok = run_test_jass(handle_ids_all_families_jass);
    G_SetSLKRows("DestructableData", old_rows);
    free_slk_rows(rows);
    T_ASSERT(ok);
}

/* Reused slots for units, effects, multiboards and regions must never recycle the previous occupant's GetHandleId. */
TEST(wc3_jass_handle_ids, destroyed_units_effects_multiboards_and_regions_keep_distinct_ids) {
    reset_entities();
    setup_test_world();
    bool const prepared = run_test_jass(
        "globals\n"
        "  hashtable ht = null\n"
        "  unit deadUnit = null\n"
        "  effect deadEffect = null\n"
        "  multiboard deadBoard = null\n"
        "  region deadRegion = null\n"
        "  integer uId = 0\n"
        "  integer efId = 0\n"
        "  integer mbId = 0\n"
        "  integer regId = 0\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set ht = InitHashtable()\n"
        "  set deadUnit = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set deadEffect = AddSpecialEffect(\"Abilities\\\\Spells\\\\Human\\\\Heal\\\\HealTarget.mdl\", 0.0, 0.0)\n"
        "  set deadBoard = CreateMultiboard()\n"
        "  set deadRegion = CreateRegion()\n"
        "  set uId = GetHandleId(deadUnit)\n"
        "  set efId = GetHandleId(deadEffect)\n"
        "  set mbId = GetHandleId(deadBoard)\n"
        "  set regId = GetHandleId(deadRegion)\n"
        "  call SaveUnitHandle(ht, 1, 0, deadUnit)\n"
        "  call RemoveUnit(deadUnit)\n"
        "  call DestroyEffect(deadEffect)\n"
        "  call DestroyMultiboard(deadBoard)\n"
        "  call RemoveRegion(deadRegion)\n"
        "endfunction\n"
        "function Reuse takes nothing returns nothing\n"
        "  local unit newUnit = CreateUnit(Player(0), 'hfoo', 64.0, 0.0, 0.0)\n"
        "  local effect newEffect = AddSpecialEffect(\"Abilities\\\\Spells\\\\Human\\\\Heal\\\\HealTarget.mdl\", 64.0, 0.0)\n"
        "  local multiboard newBoard = CreateMultiboard()\n"
        "  local region newRegion = CreateRegion()\n"
        "  local unit staleLoaded = LoadUnitHandle(ht, 1, 0)\n"
        "  call BJassAssert(deadUnit != null and deadUnit != newUnit and GetHandleId(deadUnit) == uId, \"dead unit keeps id\")\n"
        "  call BJassAssert(GetHandleId(newUnit) == regId + 1, \"replacement unit takes next consecutive id\")\n"
        "  call BJassAssert(staleLoaded == deadUnit and GetHandleId(staleLoaded) == uId, \"hashtable stale unit keeps old id\")\n"
        "  call BJassAssert(deadEffect != newEffect and GetHandleId(deadEffect) == efId and GetHandleId(newEffect) == regId + 2, \"effect reuse\")\n"
        "  call BJassAssert(deadBoard != newBoard and GetHandleId(deadBoard) == mbId and GetHandleId(newBoard) == regId + 3, \"multiboard reuse\")\n"
        "  call BJassAssert(deadRegion != newRegion and GetHandleId(deadRegion) == regId and GetHandleId(newRegion) == regId + 4, \"region reuse\")\n"
        "endfunction\n");
    T_ASSERT(prepared);
    if (!prepared) return;
    G_RunDeferredFrees();
    level.time += 6000; /* past edict and effect reuse windows */
    jass_callbyname(level.vm, "Reuse", false);
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
}

static char const handle_ids_save_all_jass[] =
    "globals\n"
    "  hashtable ht = null\n"
    "  unit liveU = null\n"
    "  unit deadU = null\n"
    "  item it = null\n"
    "  destructable dest = null\n"
    "  effect ef = null\n"
    "  region reg = null\n"
    "  dialog dlg = null\n"
    "  button btn = null\n"
    "  multiboard mb = null\n"
    "  multiboarditem mbi = null\n"
    "  leaderboard lb = null\n"
    "  quest q = null\n"
    "  questitem qi = null\n"
    "  timer tmr = null\n"
    "  timerdialog td = null\n"
    "  gamecache gc = null\n"
    "  sound snd = null\n"
    "  camerasetup cs = null\n"
    "  itempool ip = null\n"
    "  conditionfunc cf = null\n"
    "  trigger tr = null\n"
    "  event ev = null\n"
    "  integer array savedIds\n"
    "  integer lastBefore = 0\n"
    "endglobals\n"
    "function Cond takes nothing returns boolean\n"
    "  return true\n"
    "endfunction\n"
    "function H2I takes handle h returns integer\n"
    "  return h\n"
    "  return 0\n"
    "endfunction\n"
    "function I2U takes integer id returns unit\n"
    "  return id\n"
    "  return null\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set ht = InitHashtable()\n"
    "  set liveU = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
    "  set deadU = CreateUnit(Player(0), 'hfoo', 64.0, 0.0, 0.0)\n"
    "  set it = CreateItem('spro', 128.0, 0.0)\n"
    "  set dest = CreateDestructable('B0SH', 192.0, 0.0, 0.0, 1.0, 0)\n"
    "  set ef = AddSpecialEffect(\"Abilities\\\\Spells\\\\Human\\\\Heal\\\\HealTarget.mdl\", 0.0, 0.0)\n"
    "  set reg = CreateRegion()\n"
    "  set dlg = DialogCreate()\n"
    "  set btn = DialogAddButton(dlg, \"Go\", 0)\n"
    "  set mb = CreateMultiboard()\n"
    "  call MultiboardSetRowCount(mb, 1)\n"
    "  call MultiboardSetColumnCount(mb, 1)\n"
    "  set mbi = MultiboardGetItem(mb, 0, 0)\n"
    "  set lb = CreateLeaderboard()\n"
    "  set q = CreateQuest()\n"
    "  set qi = QuestCreateItem(q)\n"
    "  set tmr = CreateTimer()\n"
    "  set td = CreateTimerDialog(tmr)\n"
    "  set gc = InitGameCache(\"hid_save.w3v\")\n"
    "  set snd = CreateSound(\"Sound\\\\Interface\\\\Hint.wav\", false, false, false, 10, 10, \"\")\n"
    "  set cs = CreateCameraSetup()\n"
    "  set ip = CreateItemPool()\n"
    "  set cf = Condition(function Cond)\n"
    "  set tr = CreateTrigger()\n"
    "  set ev = TriggerRegisterTimerEvent(tr, 5.0, false)\n"
    "  set savedIds[0] = GetHandleId(ht)\n"
    "  set savedIds[1] = GetHandleId(liveU)\n"
    "  set savedIds[2] = GetHandleId(deadU)\n"
    "  set savedIds[3] = GetHandleId(it)\n"
    "  set savedIds[4] = GetHandleId(dest)\n"
    "  set savedIds[5] = GetHandleId(ef)\n"
    "  set savedIds[6] = GetHandleId(reg)\n"
    "  set savedIds[7] = GetHandleId(dlg)\n"
    "  set savedIds[8] = GetHandleId(btn)\n"
    "  set savedIds[9] = GetHandleId(mb)\n"
    "  set savedIds[10] = GetHandleId(mbi)\n"
    "  set savedIds[11] = GetHandleId(lb)\n"
    "  set savedIds[12] = GetHandleId(q)\n"
    "  set savedIds[13] = GetHandleId(qi)\n"
    "  set savedIds[14] = GetHandleId(tmr)\n"
    "  set savedIds[15] = GetHandleId(td)\n"
    "  set savedIds[16] = GetHandleId(gc)\n"
    "  set savedIds[17] = GetHandleId(snd)\n"
    "  set savedIds[18] = GetHandleId(cs)\n"
    "  set savedIds[19] = GetHandleId(ip)\n"
    "  set savedIds[20] = GetHandleId(cf)\n"
    "  set savedIds[21] = GetHandleId(tr)\n"
    "  set savedIds[22] = GetHandleId(ev)\n"
    "  set lastBefore = savedIds[22]\n"
    "  call SaveInteger(ht, savedIds[1], 0, 777)\n"
    "  call SaveUnitHandle(ht, savedIds[1], 1, liveU)\n"
    "  call BJassAssert(H2I(liveU) == savedIds[1], \"H2I records live unit\")\n"
    "  call RemoveUnit(deadU)\n"
    "endfunction\n"
    "function Verify takes nothing returns nothing\n"
    "  local unit afterU = CreateUnit(Player(0), 'hfoo', 256.0, 0.0, 0.0)\n"
    "  local effect afterE = AddSpecialEffect(\"Abilities\\\\Spells\\\\Human\\\\Heal\\\\HealTarget.mdl\", 0.0, 0.0)\n"
    "  call BJassAssert(GetHandleId(ht) == savedIds[0] and GetHandleId(liveU) == savedIds[1], \"ht and liveU\")\n"
    "  call BJassAssert(deadU != null and deadU != liveU and GetHandleId(deadU) == savedIds[2], \"retired unit id\")\n"
    "  call BJassAssert(GetHandleId(it) == savedIds[3] and GetHandleId(dest) == savedIds[4], \"item and destructable\")\n"
    "  call BJassAssert(GetHandleId(ef) == savedIds[5] and GetHandleId(reg) == savedIds[6], \"effect and region\")\n"
    "  call BJassAssert(GetHandleId(dlg) == savedIds[7] and GetHandleId(btn) == savedIds[8], \"dialog and button\")\n"
    "  call BJassAssert(GetHandleId(mb) == savedIds[9] and GetHandleId(mbi) == savedIds[10], \"multiboard and item\")\n"
    "  call BJassAssert(GetHandleId(lb) == savedIds[11] and GetHandleId(q) == savedIds[12], \"leaderboard and quest\")\n"
    "  call BJassAssert(GetHandleId(qi) == savedIds[13] and GetHandleId(tmr) == savedIds[14], \"questitem and timer\")\n"
    "  call BJassAssert(GetHandleId(td) == savedIds[15] and GetHandleId(gc) == savedIds[16], \"timerdialog and gc\")\n"
    "  call BJassAssert(GetHandleId(snd) == savedIds[17] and GetHandleId(cs) == savedIds[18], \"sound and camera\")\n"
    "  call BJassAssert(GetHandleId(ip) == savedIds[19] and GetHandleId(cf) == savedIds[20], \"itempool and condfunc\")\n"
    "  call BJassAssert(GetHandleId(tr) == savedIds[21] and GetHandleId(ev) == savedIds[22], \"trigger and event\")\n"
    "  call BJassAssert(LoadInteger(ht, GetHandleId(liveU), 0) == 777, \"integer key lookup survives\")\n"
    "  call BJassAssert(GetHandleId(LoadUnitHandle(ht, savedIds[1], 1)) == savedIds[1], \"hashtable handle survives\")\n"
    "  call BJassAssert(I2U(savedIds[1]) == liveU, \"I2U survives reload\")\n"
    "  call BJassAssert(GetHandleId(afterU) == lastBefore + 1 and GetHandleId(afterE) == lastBefore + 2, \"sequence continues\")\n"
    "endfunction\n";

/* Save/load preserves consecutive IDs across units, items, destructables, effects, regions, hashtables, UI handles,
 * sounds, gamecaches, camera setups, itempools, boolexprs, events and retired units, and continues monotonically. */
TEST(wc3_jass_handle_ids, save_preserves_all_agent_handle_ids_and_continues_sequence) {
    cstring_t const path = Test_TempPath("wc3-jass-all-handle-ids.sav");
    slkTestData_t *rows = parse_slk_string(handle_ids_dest_slk), *old_rows;
    reset_entities();
    setup_test_world();
    old_rows = G_SetSLKRows("DestructableData", rows);
    bool const prepared = run_test_jass(handle_ids_save_all_jass);
    T_ASSERT(prepared);
    if (prepared) {
        G_RunDeferredFrees();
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
    }
    G_SetSLKRows("DestructableData", old_rows);
    free_slk_rows(rows);
    remove(path);
}
#endif
