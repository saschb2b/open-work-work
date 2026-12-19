#ifdef BZ_TESTS
/*
 * t_script_item_drop.c - UnitDropItemPoint sends the carrier to the point (#3000). Measured in 1.29.2
 * (tools/parity/probes/drop-item-point.j): the native answers true and the Paladin still holds the item, his current
 * order is 852001 (dropitem) with no issued-order event, and he drops the item from DropItemRange (100). An item that
 * may not be dropped, a paused and a dead carrier answer false. Ours put the item at the point at once, from any
 * distance, also for those three.
 */
#include "t_utils.h"
#include "../skills/s_skills.h"

bool check_jass(cstring_t func);

static cstring_t const sid_jass =
    "globals\n"
    " unit array u\n"
    " item array it\n"
    " string log = \"\"\n"
    "endglobals\n"
    "function Ordered takes nothing returns nothing\n"
    " set log = log + \"order \"\n"
    "endfunction\n"
    "function Dropped takes nothing returns nothing\n"
    " set log = log + \"drop\" + I2S(GetUnitUserData(GetTriggerUnit())) + \":\" + I2S(GetUnitCurrentOrder(GetTriggerUnit())) + \" \"\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " local integer i = 0\n"
    " loop\n"
    "  exitwhen i > 6\n"
    "  set u[i] = CreateUnit(Player(0), 'Hpal', -900.0 + 300.0 * I2R(i), -400.0, 90.0)\n"
    "  call SetUnitUserData(u[i], i)\n"
    "  set it[i] = CreateItem('spro', -900.0 + 300.0 * I2R(i), -400.0)\n"
    "  call UnitAddItem(u[i], it[i])\n"
    "  set i = i + 1\n"
    " endloop\n"
    " call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
    " call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    " call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
    " call TriggerAddAction(t, function Ordered)\n"
    " set t = CreateTrigger()\n"
    " call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DROP_ITEM, null)\n"
    " call TriggerAddAction(t, function Dropped)\n"
    "endfunction\n"
    "function Drop takes nothing returns nothing\n"
    " local integer i = 0\n"
    " set log = \"\"\n"
    /* 0 far, 1 at its feet, 2 given to 3: accepted, the item in hand and the order current */
    " call BJassAssert(UnitDropItemPoint(u[0], it[0], -900.0, 200.0), \"a far drop is accepted\")\n"
    " call BJassAssert(UnitDropItemPoint(u[1], it[1], GetUnitX(u[1]), GetUnitY(u[1])), \"a near drop is accepted\")\n"
    " call BJassAssert(UnitDropItemTarget(u[2], it[2], u[3]), \"giving is accepted\")\n"
    " loop\n"
    "  exitwhen i > 2\n"
    "  call BJassAssert(UnitHasItem(u[i], it[i]), I2S(i) + \" still holds its item\")\n"
    "  call BJassAssert(GetUnitCurrentOrder(u[i]) == 852001, I2S(i) + \" is on its way to drop: \" + I2S(GetUnitCurrentOrder(u[i])))\n"
    "  set i = i + 1\n"
    " endloop\n"
    " call BJassAssert(log == \"\", \"no event yet: \" + log)\n"
    "endfunction\n"
    "function Refuse takes nothing returns nothing\n"
    " local integer i = 4\n"
    " call SetItemDroppable(it[4], false)\n"
    " call PauseUnit(u[5], true)\n"
    " call KillUnit(u[6])\n"
    " loop\n"
    "  exitwhen i > 6\n"
    "  call BJassAssert(not UnitDropItemPoint(u[i], it[i], GetUnitX(u[i]), GetUnitY(u[i]) + 64.0), I2S(i) + \" may not drop\")\n"
    "  set i = i + 1\n"
    " endloop\n"
    " call BJassAssert(UnitHasItem(u[4], it[4]) and UnitHasItem(u[5], it[5]), \"both keep their items\")\n"
    "endfunction\n"
    "function Near takes nothing returns nothing\n"
    " call BJassAssert(not UnitHasItem(u[1], it[1]) and UnitHasItem(u[0], it[0]), \"only the near one has dropped\")\n"
    " call BJassAssert(log == \"drop1:852001 \", \"its event reads the order: \" + log)\n"
    " call BJassAssert(GetUnitCurrentOrder(u[1]) == 0, \"the order is over\")\n"
    "endfunction\n"
    "function Far takes nothing returns nothing\n"
    " local real d = 200.0 - GetUnitY(u[0])\n"
    " call BJassAssert(not UnitHasItem(u[0], it[0]) and UnitHasItem(u[3], it[2]), \"the far drop and the gift are done\")\n"
    " call BJassAssert(R2I(GetItemX(it[0])) == -900 and R2I(GetItemY(it[0])) == 200, \"the item lies at the point\")\n"
    " call BJassAssert(d > 60.0 and d <= 100.0, \"dropped from 100: \" + R2S(d))\n"
    " call BJassAssert(GetUnitCurrentOrder(u[0]) == 0, \"the order is over\")\n"
    "endfunction\n"
    "function Fixed takes nothing returns nothing\n"
    " set log = \"\"\n"
    " call UnitDropItemPoint(u[0], it[0], GetUnitX(u[0]), GetUnitY(u[0]) + 400.0)\n"
    " call BJassAssert(UnitHasItem(u[0], it[0]) and GetUnitCurrentOrder(u[0]) == 0, \"out of reach\")\n"
    " call BJassAssert(UnitDropItemPoint(u[1], it[1], GetUnitX(u[1]), GetUnitY(u[1]) - 90.0), \"in reach\")\n"
    " call BJassAssert(not UnitHasItem(u[1], it[1]) and log == \"drop1:852001 \", \"dropped inside the call: \" + log)\n"
    " call BJassAssert(GetUnitCurrentOrder(u[1]) == 0, \"and done\")\n"
    "endfunction\n"
    "function FarStop takes nothing returns nothing\n"
    " call BJassAssert(UnitDropItemPoint(u[0], it[0], -900.0, 800.0), \"accepted\")\n"
    "endfunction\n"
    "function Stop takes nothing returns nothing\n"
    " call IssueImmediateOrder(u[0], \"stop\")\n"
    "endfunction\n"
    "function Kept takes nothing returns nothing\n"
    " call BJassAssert(UnitHasItem(u[0], it[0]), \"a stop on the way keeps the item\")\n"
    "endfunction\n";

static void sid_run(uint32_t frames) {
    FOR_LOOP(frame, frames) {
        level.time += FRAMETIME;
        globals.RunFrame();
        CM_ProcessPathJobs(65536);
    }
}

static void sid_start(void) {
    setup_test_world();
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass_reforged(sid_jass)); /* it declares the drop event */
    sid_run(2);
}

TEST(wc3_script_item_drop, the_carrier_walks_to_the_point_and_drops_there) {
    sid_start();
    T_ASSERT(check_jass("Drop"));
    sid_run(2);
    T_ASSERT(check_jass("Near"));
    sid_run(60);
    T_ASSERT(check_jass("Far"));
}

TEST(wc3_script_item_drop, an_undroppable_item_and_a_paused_or_dead_carrier_are_refused) {
    sid_start();
    T_ASSERT(check_jass("Refuse"));
}

/* A building with an inventory: it drops inside the call when the point is in reach and keeps the item otherwise. */
TEST(wc3_script_item_drop, a_carrier_that_cannot_walk_drops_within_reach_only) {
    sid_start();
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('H','p','a','l')) ent->aiflags |= AI_IMMOBILE;
    T_ASSERT(check_jass("Fixed"));
}

TEST(wc3_script_item_drop, a_stop_on_the_way_keeps_the_item) {
    sid_start();
    T_ASSERT(check_jass("FarStop"));
    sid_run(5);
    T_ASSERT(check_jass("Stop"));
    sid_run(40);
    T_ASSERT(check_jass("Kept"));
}
#endif
