#ifdef BZ_TESTS
/*
 * t_stale_handle.c — a JASS handle to a removed unit, item or destructable keeps naming that removed object.
 *
 * In 1.29.2 a handle to a removed unit refers to the removed unit for as long as the script holds it: natives given it
 * do nothing, GetHandleId keeps its id and two handles to it stay equal. The VM kept the raw edict pointer, so once
 * G_Spawn gave the slot to something else the old handle named the newcomer. Footmen Frenzy 9.0 removes a defeated
 * team's preplaced shops every 5 seconds (`call RemoveUnit(gg_unit_n00R_0071)` in "Players 1 to 3"); each call after
 * the first removed whatever had taken the shop's slot: another player's units, then a queued research, whose freed
 * slot the producer still named. The next research there was linked after itself and the server thread spun in
 * G_ClearTrainingQueueFood.
 *
 * Covered: a unit global removed twice, its slot reused by a unit and by a queued research in between; the natives a
 * script calls on the removed unit; items and destructables; a save holding the stale handle; and the queue's own
 * defenses: a queue entry freed by any path leaves its producer's queue, and a corrupt queue ends every walk.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

#define SH_REUSE_MS 2000 // ms; past G_Spawn's 1000 ms wait after freetime, so the freed slot is the next one given out
#define SH_FRAMES 40 // frames; R000 takes one second, so it completes well inside these
#define SH_R000 MAKEFOURCC('R', '0', '0', '0')

/* R000: a non-stock upgrade of one level that costs 40 gold and takes one second; hbla researches it. */
static char const sh_upgrade_slk[] =
    "ID;PWXL;N;E\nB;X9;Y2;D0\n"
    "C;X1;Y1;K\"upgradeid\"\nC;X2;K\"class\"\nC;X3;K\"maxlevel\"\nC;X4;K\"goldbase\"\nC;X5;K\"goldmod\"\n"
    "C;X6;K\"lumberbase\"\nC;X7;K\"timebase\"\nC;X8;K\"timemod\"\nC;X9;K\"used\"\n"
    "C;X1;Y2;K\"R000\"\nC;X2;K\"melee\"\nC;X3;K1\nC;X4;K40\nC;X5;K0\nC;X6;K0\nC;X7;K1\nC;X8;K0\nC;X9;K1\n"
    "E\n";
static char const sh_profile_slk[] =
    "ID;PWXL;N;E\nB;X2;Y2;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Researches\"\n"
    "C;X1;Y2;K\"hbla\"\nC;X2;K\"R000\"\nE\n";
static char const sh_config[] = "[R000]\nArt=BTNR0001.blp\nButtonpos=0,0\nTip=Drill\n";

/* Footmen Frenzy's shape: a preplaced unit in a generated gg_unit_ global, removed by a periodic trigger action. */
static char const sh_script[] =
    "globals\n"
    "  unit gg_unit_shop = null\n"
    "  unit copy = null\n"
    "  unit newcomer = null\n"
    "  integer shop_id = 0\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "  set gg_unit_shop = CreateUnit(Player(1), 'hfoo', 512.0, 0.0, 0.0)\n"
    "  set copy = gg_unit_shop\n"
    "  set shop_id = GetHandleId(gg_unit_shop)\n"
    "endfunction\n"
    "function remove_shop takes nothing returns nothing\n"
    "  call RemoveUnit(gg_unit_shop)\n"
    "endfunction\n"
    "function spawn_newcomer takes nothing returns nothing\n"
    "  set newcomer = CreateUnit(Player(2), 'hfoo', 128.0, 0.0, 0.0)\n"
    "endfunction\n"
    "function touch_shop takes nothing returns nothing\n"
    "  call BJassAssert(gg_unit_shop != null, \"a removed unit's handle is no null handle\")\n"
    "  call BJassAssert(gg_unit_shop == copy, \"two handles to one removed unit are equal\")\n"
    "  call BJassAssert(gg_unit_shop != newcomer, \"a removed unit is not the unit that took its slot\")\n"
    "  call BJassAssert(GetHandleId(gg_unit_shop) == shop_id, \"a removed unit keeps its handle id\")\n"
    "  call BJassAssert(GetUnitTypeId(gg_unit_shop) == 0, \"a removed unit has no type\")\n"
    "  call BJassAssert(not IsUnitType(gg_unit_shop, UNIT_TYPE_GROUND), \"a removed unit is of no type\")\n"
    "  call BJassAssert(GetOwningPlayer(gg_unit_shop) == null, \"a removed unit has no owner\")\n"
    "  call BJassAssert(GetUnitTypeId(newcomer) == 'hfoo', \"the newcomer is a footman\")\n"
    "  call SetUnitPosition(gg_unit_shop, 900.0, 900.0)\n"
    "  call SetUnitOwner(gg_unit_shop, Player(3), true)\n"
    "  call KillUnit(gg_unit_shop)\n"
    "  call RemoveUnit(gg_unit_shop)\n"
    "endfunction\n"
    "function check_after_load takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitTypeId(gg_unit_shop) == 0, \"the removed unit stays removed\")\n"
    "  call BJassAssert(gg_unit_shop != newcomer, \"the removed unit is not the newcomer\")\n"
    "  call BJassAssert(GetUnitTypeId(newcomer) == 'hfoo', \"the newcomer's handle still names it\")\n"
    "  call BJassAssert(GetOwningPlayer(newcomer) == Player(2), \"the newcomer is still player 2's\")\n"
    "endfunction\n";

typedef struct { slkTestData_t *upgrades, *profiles, *old_upgrades, *old_profiles; edict_t *producer; } shFixture_t;

/* The unit main() created for player 1: the shop. */
static edict_t *sh_unit_of(uint32_t player) {
    edict_t *found = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o') && ent->s.player == player)
        found = ent;
    return found;
}

/* Calls a script function the way a trigger action runs it, then retires the removals it queued as the tick's end. */
static bool sh_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    G_RunDeferredFrees();
    if (!jass_rterror_pending(level.vm)) return true;
    fprintf(stderr, "t_stale_handle %s: %s\n", function, jass_rterror_message(level.vm));
    return false;
}

static void sh_setup(shFixture_t *fix) {
    gameClient_t *client = &game.clients[0];
    reset_entities();
    setup_test_world();
    client->ps.number = 0;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    fix->upgrades = parse_slk_string(sh_upgrade_slk);
    fix->profiles = parse_slk_string(sh_profile_slk);
    fix->old_upgrades = G_SetSLKRows("UpgradeData", fix->upgrades);
    fix->old_profiles = G_SetProfileRows(fix->profiles);
    G_TestPushAbilityConfig(sh_config);
    fix->producer = alloc_test_unit(MAKEFOURCC('h','b','l','a'), -512.0f, 0.0f);
    fix->producer->s.player = 0;
    fix->producer->think = monster_think; /* SP_SpawnUnit's per-frame entry, which runs the production queue */
}

static void sh_done(shFixture_t *fix) {
    G_TestPopAbilityConfig();
    G_SetProfileRows(fix->old_profiles);
    free_slk_rows(fix->profiles);
    G_SetSLKRows("UpgradeData", fix->old_upgrades);
    free_slk_rows(fix->upgrades);
}

/* Runs the scheduler until the producer's queue is empty; false if it never empties. */
static bool sh_run_queue(edict_t *producer) {
    FOR_LOOP(i, SH_FRAMES) {
        if (!producer->build) return true;
        level.time += FRAMETIME;
        G_RunEntities();
    }
    return !producer->build;
}

/* The shop is removed, a footman of player 2 takes its slot, and the script removes the shop again and calls the
 * natives Footmen Frenzy's triggers and other maps call on a unit they hold: the footman is untouched by all of them,
 * and the shop's handle answers as a removed unit's does. */
TEST(wc3_stale_handle, removed_unit_handle_leaves_the_unit_that_took_its_slot) {
    shFixture_t fix;
    edict_t *shop, *newcomer;

    sh_setup(&fix);
    T_ASSERT(run_test_jass(sh_script));
    shop = sh_unit_of(1);
    T_NOT_NULL(shop);
    T_ASSERT(sh_call("remove_shop"));
    T_ASSERT(shop && !shop->inuse);
    level.time += SH_REUSE_MS;
    T_ASSERT(sh_call("spawn_newcomer"));
    newcomer = sh_unit_of(2);
    T_ASSERT(newcomer == shop); /* the premise: the newcomer took the removed shop's slot */
    T_ASSERT(sh_call("remove_shop"));
    T_ASSERT(sh_call("touch_shop"));
    T_ASSERT(newcomer && newcomer->inuse);
    if (newcomer && newcomer->inuse) {
        T_ASSERT(!(newcomer->s.renderfx & RF_HIDDEN));
        T_ASSERT(!(newcomer->svflags & SVF_DEADMONSTER));
        T_EQ(newcomer->s.player, 2u);
        T_EQ(newcomer->s.origin2.x, 128.0f);
    }
    sh_done(&fix);
}

/* The freeze: the shop's slot becomes player 0's queued research, and the next RemoveUnit of the shop must leave the
 * research queued; it still completes. */
TEST(wc3_stale_handle, removed_unit_handle_leaves_a_queued_research_in_its_slot) {
    shFixture_t fix;
    edict_t *shop;

    sh_setup(&fix);
    T_ASSERT(run_test_jass(sh_script));
    shop = sh_unit_of(1);
    T_NOT_NULL(shop);
    T_ASSERT(sh_call("remove_shop"));
    level.time += SH_REUSE_MS;
    T_ASSERT(G_QueueResearch(fix.producer, SH_R000));
    T_ASSERT(fix.producer->build == shop); /* the premise: the research took the removed shop's slot */
    T_ASSERT(sh_call("remove_shop"));
    T_ASSERT(fix.producer->build == shop);
    T_ASSERT(shop && shop->inuse && G_UnitIsResearching(shop));
    T_EQ(G_GetPlayerTechInProgress(&game.clients[0], SH_R000), 1);
    T_ASSERT(sh_run_queue(fix.producer));
    T_EQ(G_GetPlayerTechResearchedLevel(&game.clients[0], SH_R000), 1);
    T_EQ(G_GetPlayerTechInProgress(&game.clients[0], SH_R000), 0);
    sh_done(&fix);
}

/* An item and a destructable removed, their slots taken by units: removing them again through the old handles leaves
 * the units, and the handles read as removed objects. */
TEST(wc3_stale_handle, removed_item_and_destructable_handles_leave_their_slots_next_units) {
    static char const dest_slk[] =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"targType\"\nC;Y1;X4;K\"HP\"\nC;Y1;X5;K\"radius\"\n"
        "C;Y2;X1;K\"B0SH\"\nC;Y2;X2;K\"Doodads\\Test\\Test\"\nC;Y2;X3;K\"debris\"\nC;Y2;X4;K100\nC;Y2;X5;K16\n"
        "E\n";
    slkTestData_t *rows = parse_slk_string(dest_slk), *old_rows;
    shFixture_t fix;
    edict_t *item = NULL, *dest = NULL, *first, *second;

    sh_setup(&fix);
    old_rows = G_SetSLKRows("DestructableData", rows);
    T_ASSERT(run_test_jass(
        "globals\n"
        "  item it = null\n"
        "  destructable dest = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set it = CreateItem('spro', 256.0, 256.0)\n"
        "  set dest = CreateDestructable('B0SH', -256.0, 256.0, 0.0, 1.0, 0)\n"
        "  call BJassAssert(it != null and dest != null, \"the fixture's item and destructable exist\")\n"
        "endfunction\n"
        "function remove_both takes nothing returns nothing\n"
        "  call RemoveItem(it)\n"
        "  call RemoveDestructable(dest)\n"
        "endfunction\n"
        "function touch_both takes nothing returns nothing\n"
        "  call BJassAssert(GetItemTypeId(it) == 0, \"a removed item has no type\")\n"
        "  call BJassAssert(GetDestructableTypeId(dest) == 0, \"a removed destructable has no type\")\n"
        "  call SetItemPosition(it, 900.0, 900.0)\n"
        "  call KillDestructable(dest)\n"
        "  call RemoveItem(it)\n"
        "  call RemoveDestructable(dest)\n"
        "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('s','p','r','o')) item = ent;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('B','0','S','H')) dest = ent;
    T_NOT_NULL(item);
    T_NOT_NULL(dest);
    T_ASSERT(sh_call("remove_both"));
    level.time += SH_REUSE_MS;
    first = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0.0f, 0.0f);
    second = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 64.0f, 0.0f);
    T_ASSERT((first == item && second == dest) || (first == dest && second == item)); /* the premise */
    T_ASSERT(sh_call("touch_both"));
    T_ASSERT(first->inuse && second->inuse);
    T_EQ(first->s.origin2.x, 0.0f);
    T_EQ(second->s.origin2.x, 64.0f);
    G_SetSLKRows("DestructableData", old_rows);
    free_slk_rows(rows);
    sh_done(&fix);
}

/* A save holding a removed unit's handle whose slot another unit took: the handle is saved as a removed unit's (null,
 * as one whose slot was still free already was), so after the load it still leaves that unit, and a live unit's
 * handle still works. */
TEST(wc3_stale_handle, removed_unit_handle_survives_a_save_as_a_removed_unit) {
    cstring_t filename = Test_TempPath("wc3-stale-handle.sav");
    shFixture_t fix;
    edict_t *shop, *newcomer;

    sh_setup(&fix);
    T_ASSERT(run_test_jass(sh_script));
    shop = sh_unit_of(1);
    T_ASSERT(sh_call("remove_shop"));
    level.time += SH_REUSE_MS;
    T_ASSERT(sh_call("spawn_newcomer"));
    newcomer = sh_unit_of(2);
    T_ASSERT(shop && newcomer == shop);
    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    T_ASSERT(sh_call("remove_shop"));
    T_ASSERT(newcomer && newcomer->inuse && !(newcomer->s.renderfx & RF_HIDDEN));
    T_ASSERT(sh_call("check_after_load"));
    T_ASSERT(newcomer && newcomer->inuse);
    remove(filename);
    sh_done(&fix);
}

/* A queued research freed outside the queue's own paths (what the stale RemoveUnit did) leaves the producer's queue:
 * the producer names no freed slot, the research no longer counts as in progress, and the next research spawned in
 * that slot queues and completes normally. */
TEST(wc3_stale_handle, freeing_a_queued_research_takes_it_out_of_the_queue) {
    shFixture_t fix;
    edict_t *item, *again;

    sh_setup(&fix);
    T_ASSERT(G_QueueResearch(fix.producer, SH_R000));
    item = fix.producer->build;
    T_NOT_NULL(item);
    G_FreeEdict(item);
    T_NULL(fix.producer->build);
    T_EQ(G_GetPlayerTechInProgress(&game.clients[0], SH_R000), 0);
    level.time += SH_REUSE_MS;
    T_ASSERT(G_QueueResearch(fix.producer, SH_R000));
    again = fix.producer->build;
    T_ASSERT(again == item); /* the premise: the new research took the freed one's slot */
    T_ASSERT(again && again->build != again);
    T_ASSERT(sh_run_queue(fix.producer));
    T_EQ(G_GetPlayerTechResearchedLevel(&game.clients[0], SH_R000), 1);
    sh_done(&fix);
}

/* The chain the freeze left: a research linked after itself. Every walk of it ends, freeing it leaves the producer's
 * queue empty, and a new entry queues behind no cycle. */
TEST(wc3_stale_handle, research_linked_after_itself_ends_every_queue_walk) {
    shFixture_t fix;
    edict_t *item;

    sh_setup(&fix);
    T_ASSERT(G_QueueResearch(fix.producer, SH_R000));
    item = fix.producer->build;
    T_NOT_NULL(item);
    item->build = item;
    G_ClearTrainingQueueFood(item);
    T_ASSERT(G_ProductionQueueCount(fix.producer) <= MAX_BUILD_QUEUE);
    G_FreeEdict(item);
    T_NULL(fix.producer->build);
    T_EQ(G_GetPlayerTechInProgress(&game.clients[0], SH_R000), 0);
    sh_done(&fix);
}

#endif
