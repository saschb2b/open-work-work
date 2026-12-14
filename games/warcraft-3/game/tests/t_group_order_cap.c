#ifdef BZ_TESTS
/*
 * t_group_order_cap.c — a group's point or target order reaches at most 12 units, as in 1.29.2 (issue #751).
 *
 * Measured in 1.29.2 on a flat map (docs/games/warcraft-3/group-order-spread.md, the group-cap probe): GroupPointOrder
 * "move" or "attack" and GroupTargetOrder "move" on a group of 24 Footmen issue the order to the group's first 12 in
 * its own order, the order ForGroup walks, and to no other; the same order again reaches the same 12; a group of 13
 * leaves its 13th. GroupImmediateOrder "holdposition" reaches all 24. Open Work Work ordered every unit of the group.
 *
 * Covered through the JASS natives and their issued-order events: 24 and 13 Footmen given point and target orders,
 * twice, and 24 given an immediate order. Open Work Work's group order is the order units were added; 1.29.2's is
 * its own (neither the add order nor the handle ids), so a test of which 12 holds the add order.
 */

#include <string.h>
#include "t_utils.h"
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define CG_CELLS 128 // pathmap cells per side; 4096 world units, room for the block and the point

static uint8_t cg_cells[CG_CELLS * CG_CELLS];

/* An empty 4096-unit world and a group of count Footmen of Player 0, each tagged with its add order as user data, a
 * target Footman outside the group, and triggers counting every issued order per unit. */
static void cg_reset(int count) {
    char script[4096];

    reset_entities();
    setup_test_world();
    memset(cg_cells, 0, sizeof(cg_cells));
    CM_SetupTestPathmap(CG_CELLS, CG_CELLS, cg_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-CG_CELLS * 16.0f, -CG_CELLS * 16.0f},
                                          .max = {CG_CELLS * 16.0f, CG_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
    snprintf(script, sizeof(script),
             "globals\n"
             "  group cgGroup = null\n"
             "  unit array cgUnits\n"
             "  integer array cgIssued\n"
             "  integer cgCount = %d\n"
             "  unit cgTarget = null\n"
             "endglobals\n"
             "function cgClear takes nothing returns nothing\n"
             "  local integer i = 0\n"
             "  loop\n"
             "    exitwhen i > 30\n"
             "    set cgIssued[i] = 0\n"
             "    set i = i + 1\n"
             "  endloop\n"
             "endfunction\n"
             "function cgOnOrder takes nothing returns nothing\n"
             "  local integer i = GetUnitUserData(GetTriggerUnit())\n"
             "  set cgIssued[i] = cgIssued[i] + 1\n"
             "endfunction\n"
             "function cgPoint takes nothing returns nothing\n"
             "  call BJassAssert(GroupPointOrder(cgGroup, \"move\", 1000.0, 0.0), \"point order taken\")\n"
             "endfunction\n"
             "function cgAttack takes nothing returns nothing\n"
             "  call BJassAssert(GroupPointOrder(cgGroup, \"attack\", 1000.0, 0.0), \"attack-move taken\")\n"
             "endfunction\n"
             "function cgTargetMove takes nothing returns nothing\n"
             "  call BJassAssert(GroupTargetOrder(cgGroup, \"move\", cgTarget), \"target order taken\")\n"
             "endfunction\n"
             "function cgHold takes nothing returns nothing\n"
             "  call BJassAssert(GroupImmediateOrder(cgGroup, \"holdposition\"), \"immediate order taken\")\n"
             "endfunction\n"
             "function cgCheck takes integer reach, integer times returns nothing\n"
             "  local integer i = 0\n"
             "  loop\n"
             "    exitwhen i >= cgCount\n"
             "    if i < reach then\n"
             "      call BJassAssert(cgIssued[i] == times, \"a unit of the first 12 took the order\")\n"
             "    else\n"
             "      call BJassAssert(cgIssued[i] == 0, \"a unit past the first 12 took no order\")\n"
             "      call BJassAssert(GetUnitCurrentOrder(cgUnits[i]) == 0, \"a unit past the first 12 stands idle\")\n"
             "    endif\n"
             "    set i = i + 1\n"
             "  endloop\n"
             "  call BJassAssert(cgIssued[30] == 0, \"the target took no order\")\n"
             "endfunction\n"
             "function cgCheckFirst12 takes nothing returns nothing\n"
             "  call cgCheck(12, 1)\n"
             "endfunction\n"
             "function cgCheckFirst12Twice takes nothing returns nothing\n"
             "  call cgCheck(12, 2)\n"
             "endfunction\n"
             "function cgCheckAll takes nothing returns nothing\n"
             "  call cgCheck(cgCount, 1)\n"
             "endfunction\n"
             "function main takes nothing returns nothing\n"
             "  local integer i = 0\n"
             "  local trigger t = CreateTrigger()\n"
             "  set cgGroup = CreateGroup()\n"
             "  loop\n"
             "    exitwhen i >= cgCount\n"
             "    set cgUnits[i] = CreateUnit(Player(0), 'hfoo', -1500.0 + (i / 4) * 72.0, (i - (i / 4) * 4) * 72.0, 0.0)\n"
             "    call SetUnitUserData(cgUnits[i], i)\n"
             "    call GroupAddUnit(cgGroup, cgUnits[i])\n"
             "    set i = i + 1\n"
             "  endloop\n"
             "  set cgTarget = CreateUnit(Player(0), 'hfoo', 1000.0, 0.0, 0.0)\n"
             "  call SetUnitUserData(cgTarget, 30)\n"
             "  call cgClear()\n"
             "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
             "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
             "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
             "  call TriggerAddAction(t, function cgOnOrder)\n"
             "endfunction\n",
             count);
    T_ASSERT(run_test_jass(script));
}

static void cg_call(cstring_t function) {
    jass_callbyname(level.vm, function, true);
    jass_runevents(level.vm);
    G_RunEvents(); /* the orders' events, published while the script ran */
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* The issue's case: of 24 Footmen a group's move reaches the first 12, and the same order again the same 12. */
TEST(wc3_group_order_cap, a_group_move_reaches_its_first_twelve) {
    cg_reset(24);
    cg_call("cgPoint");
    cg_call("cgCheckFirst12");
    cg_call("cgPoint");
    cg_call("cgCheckFirst12Twice");
}

/* An attack-move is capped the same way. */
TEST(wc3_group_order_cap, an_attack_move_reaches_twelve) {
    cg_reset(24);
    cg_call("cgAttack");
    cg_call("cgCheckFirst12");
}

/* So is a target order; a group of 13 leaves its 13th. */
TEST(wc3_group_order_cap, a_target_order_of_thirteen_leaves_the_last) {
    cg_reset(13);
    cg_call("cgTargetMove");
    cg_call("cgCheckFirst12");
}

/* An immediate order is not capped: holdposition reaches all 24. */
TEST(wc3_group_order_cap, an_immediate_order_reaches_every_unit) {
    cg_reset(24);
    cg_call("cgHold");
    cg_call("cgCheckAll");
}
#endif
