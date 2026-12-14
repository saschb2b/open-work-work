#ifdef BZ_TESTS

/* The order ids of a patrol, #1553. 1.29.2, measured with tools/parity/probes/patrol-order-id.j (a Footman of
 * player 0 per case, the order at 1 s, GetUnitCurrentOrder sampled every 10 ms for 6 s):
 *   IssuePointOrder(u, "patrol", ...) and GroupPointOrder "patrol": true, the issued point event 851990, the current
 *     order 851991 from the call on;
 *   IssueTargetOrder(u, "patrol", own Footman): true, the issued target event 851990, the current order 851990;
 *   IssuePointOrderById(u, 851991, ...): false, but the issued point event 851991 fires; the current order stays 0.
 * The engine read 851990 for a point patrol, refused a patrol at a unit and fired no event for 851991. */

#include "../g_local.h"
#include "jass/jass.h"
#include "shared/test.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);
void G_RunEntities(void);
bool check_jass(cstring_t func);

/* The Footman `u` and its paused mate `mate` 400 south; each issued-order event of `u` records its kind and id. */
static cstring_t const poi_jass =
    "globals\n"
    "  unit u = null\n"
    "  unit mate = null\n"
    "  string kind = \"\"\n"
    "  integer id = 0\n"
    "  integer events = 0\n"
    "  boolean ok = false\n"
    "endglobals\n"
    "function seen takes string k returns nothing\n"
    "  if GetTriggerUnit() == u then\n"
    "    set kind = k\n"
    "    set id = GetIssuedOrderId()\n"
    "    set events = events + 1\n"
    "  endif\n"
    "endfunction\n"
    "function on_point takes nothing returns nothing\n"
    "  call seen(\"point\")\n"
    "endfunction\n"
    "function on_target takes nothing returns nothing\n"
    "  call seen(\"target\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger b = CreateTrigger()\n"
    "  local trigger c = CreateTrigger()\n"
    "  set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 270.0)\n"
    "  set mate = CreateUnit(Player(0), 'hfoo', 0.0, -400.0, 90.0)\n"
    "  call PauseUnit(mate, true)\n"
    "  call TriggerRegisterPlayerUnitEvent(b, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "  call TriggerAddAction(b, function on_point)\n"
    "  call TriggerRegisterPlayerUnitEvent(c, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
    "  call TriggerAddAction(c, function on_target)\n"
    "endfunction\n"
    "function point_patrol takes nothing returns nothing\n"
    "  set ok = IssuePointOrder(u, \"patrol\", 0.0, -400.0)\n"
    "endfunction\n"
    "function group_patrol takes nothing returns nothing\n"
    "  local group g = CreateGroup()\n"
    "  call GroupAddUnit(g, u)\n"
    "  set ok = GroupPointOrder(g, \"patrol\", 0.0, -400.0)\n"
    "  call DestroyGroup(g)\n"
    "endfunction\n"
    "function unit_patrol takes nothing returns nothing\n"
    "  set ok = IssueTargetOrder(u, \"patrol\", mate)\n"
    "endfunction\n"
    "function byid_patrol takes nothing returns nothing\n"
    "  set ok = IssuePointOrderById(u, 851991, 0.0, -400.0)\n"
    "endfunction\n"
    "function check_point takes nothing returns nothing\n"
    "  call BJassAssert(ok, \"the patrol was refused\")\n"
    "  call BJassAssert(events == 1 and kind == \"point\" and id == 851990, \"one point event 851990, got \" + kind + \" \" + I2S(id))\n"
    "endfunction\n"
    "function check_patrolling takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitCurrentOrder(u) == 851991, \"a point patrol reads 851991, got \" + I2S(GetUnitCurrentOrder(u)))\n"
    "endfunction\n"
    "function check_unit takes nothing returns nothing\n"
    "  call BJassAssert(ok, \"the patrol at a unit was refused\")\n"
    "  call BJassAssert(events == 1 and kind == \"target\" and id == 851990, \"one target event 851990, got \" + kind + \" \" + I2S(id))\n"
    "endfunction\n"
    "function check_unit_order takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitCurrentOrder(u) == 851990, \"a patrol at a unit reads 851990, got \" + I2S(GetUnitCurrentOrder(u)))\n"
    "endfunction\n"
    "function check_followed takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitY(u) < -10.0, \"the patrol at a unit walks toward it, y \" + R2S(GetUnitY(u)))\n"
    "endfunction\n"
    "function check_byid takes nothing returns nothing\n"
    "  call BJassAssert(not ok, \"851991 by id answers false\")\n"
    "  call BJassAssert(events == 1 and kind == \"point\" and id == 851991, \"one point event 851991, got \" + kind + \" \" + I2S(id))\n"
    "  call BJassAssert(GetUnitCurrentOrder(u) == 0, \"851991 by id gives no order, got \" + I2S(GetUnitCurrentOrder(u)))\n"
    "endfunction\n";

static bool poi_install(void) {
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    level.time = 5000;
    g_edicts[0].client->ps.number = 0;
    return run_test_jass(poi_jass);
}

/* Calls the script's `fn` and runs the events it published, as the frame's event pass would. */
static bool poi_call(cstring_t fn) {
    jass_callbyname(level.vm, fn, false);
    if (jass_rterror_pending(level.vm)) {
        fprintf(stderr, "JASS test error: %s\n", jass_rterror_message(level.vm));
        return false;
    }
    G_RunEventsNow();
    return true;
}

/* Runs `frames` frames of the world, checking `check` after each. */
static void poi_run(uint32_t frames, cstring_t check) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        G_RunEntities();
        G_RunEventsNow();
        T_ASSERT(check_jass(check));
    }
}

/* A point patrol issues 851990 and reads 851991 while it walks. */
TEST(wc3_patrol_order_id, a_point_patrol_reads_851991) {
    T_ASSERT(poi_install());
    T_ASSERT(poi_call("point_patrol"));
    T_ASSERT(check_jass("check_point"));
    T_ASSERT(check_jass("check_patrolling"));
    poi_run(20, "check_patrolling");
    reset_entities();
}

/* A group's patrol is each unit's point patrol. */
TEST(wc3_patrol_order_id, a_group_patrol_reads_851991) {
    T_ASSERT(poi_install());
    T_ASSERT(poi_call("group_patrol"));
    T_ASSERT(check_jass("check_point"));
    poi_run(20, "check_patrolling");
    reset_entities();
}

/* A patrol at a unit is accepted, issues the target order 851990, reads 851990 and follows the unit
 * (tools/parity/probes/patrol-unit-walk.j). */
TEST(wc3_patrol_order_id, a_patrol_at_a_unit_is_accepted) {
    T_ASSERT(poi_install());
    T_ASSERT(poi_call("unit_patrol"));
    T_ASSERT(check_jass("check_unit"));
    T_ASSERT(check_jass("check_unit_order"));
    poi_run(20, "check_unit_order");
    T_ASSERT(check_jass("check_followed"));
    reset_entities();
}

/* 851991 by id: the issued point event fires with it, the native answers false and the unit gets no order. */
TEST(wc3_patrol_order_id, issuing_851991_fires_its_event_and_answers_false) {
    T_ASSERT(poi_install());
    T_ASSERT(poi_call("byid_patrol"));
    T_ASSERT(check_jass("check_byid"));
    reset_entities();
}

#endif
