#ifdef BZ_TESTS

/* Stop and Hold Position are done once their order is given (#1624). Measured in 1.29.2
 * (tools/parity/probes/hold-stop-order.j): GetUnitCurrentOrder read 851993 or 851972 inside the order's own issued
 * order trigger and 0 as soon as IssueImmediateOrder returned, for an idle Footman put on hold and for walking ones
 * stopped or put on hold, and kept reading 0 while they held. The engine read 851993 for as long as a unit held and
 * 851972 for 1.75 s after a stop, so a map's idle check (GetUnitCurrentOrder(u) == 0) took them for busy. */

#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"
#include "t_utils.h"
#include "guard_terrain.h"

bool check_jass(cstring_t func);

#define HSO_FRAMES 10u // frames; 1 s, past the 0.25 s rows of the probe that read 0

/* The Footman's UnitData walk columns: the fixture's row has only movetp and propWin. */
static char const hso_data[] =
    "ID;PWXL;N;EBB;Y2;X5\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\nC;Y1;X4;K\"propWin\"\nC;Y1;X5;K\"turnRate\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\nC;Y2;X4;K60\nC;Y2;X5;K0.6\nE\n";

/* h1 idle, h2 and h3 walking north; log keeps "<issued>:<current> " from each issued immediate order trigger. */
static cstring_t const hso_jass =
    "globals\n"
    "  unit h1 = null\n"
    "  unit h2 = null\n"
    "  unit h3 = null\n"
    "  string log = \"\"\n"
    "endglobals\n"
    "function ordered takes nothing returns nothing\n"
    "  set log = log + I2S(GetIssuedOrderId()) + \":\" + I2S(GetUnitCurrentOrder(GetTriggerUnit())) + \" \"\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  set h1 = CreateUnit(Player(0), 'hfoo', -800.0, 0.0, 90.0)\n"
    "  set h2 = CreateUnit(Player(0), 'hfoo', 0.0, -600.0, 90.0)\n"
    "  set h3 = CreateUnit(Player(0), 'hfoo', 800.0, -600.0, 90.0)\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
    "  call TriggerAddAction(t, function ordered)\n"
    "endfunction\n"
    "function walk takes nothing returns nothing\n"
    "  call IssuePointOrder(h2, \"move\", 0.0, 1200.0)\n"
    "  call IssuePointOrder(h3, \"move\", 800.0, 1200.0)\n"
    "endfunction\n"
    "function halt takes nothing returns nothing\n"
    "  call BJassAssert(IssueImmediateOrder(h1, \"holdposition\"), \"hold answers true\")\n"
    "  call BJassAssert(GetUnitCurrentOrder(h1) == 0, \"an idle unit on hold reads no order\")\n"
    "  call BJassAssert(IssueImmediateOrder(h2, \"stop\"), \"stop answers true\")\n"
    "  call BJassAssert(GetUnitCurrentOrder(h2) == 0, \"a stopped unit reads no order\")\n"
    "  call BJassAssert(IssueImmediateOrder(h3, \"holdposition\"), \"hold on a walker answers true\")\n"
    "  call BJassAssert(GetUnitCurrentOrder(h3) == 0, \"a walker put on hold reads no order\")\n"
    "  call BJassAssert(log == \"851993:851993 851972:851972 851993:851993 \", \"[\" + log + \"]: each trigger reads its order\")\n"
    "endfunction\n"
    "function still takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitCurrentOrder(h1) == 0 and GetUnitCurrentOrder(h2) == 0 and GetUnitCurrentOrder(h3) == 0, \"no order later either\")\n"
    "endfunction\n";

static void hso_run(void) {
    FOR_LOOP(frame, HSO_FRAMES) {
        level.time += FRAMETIME;
        globals.RunFrame();
        CM_ProcessPathJobs(65536);
    }
}

static edict_t *hso_find(float x) {
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o') && fabsf(ent->s.origin2.x - x) < 1.0f)
        return ent;
    return NULL;
}

TEST(wc3_hold_stop_order, hold_position_and_stop_read_no_current_order_once_given) {
    slkTestData_t *data = parse_slk_string(hso_data), *old_data = G_SetSLKRows("UnitData", data);
    edict_t *h1, *h2, *h3;
    float y2, y3;
    reset_entities(); setup_test_world(); guard_terrain(); level.time = 1000; /* a walkable 4096 square */
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    T_ASSERT(run_test_jass(hso_jass));
    level.started = level.scriptsStarted = true;
    h1 = hso_find(-800.0f), h2 = hso_find(0.0f), h3 = hso_find(800.0f);
    T_NOT_NULL(h1); T_NOT_NULL(h2); T_NOT_NULL(h3);
    if (h1 && h2 && h3) {
        T_ASSERT(check_jass("walk"));
        hso_run();
        T_ASSERT(h2->s.origin2.y > -500.0f && h3->s.origin2.y > -500.0f); /* both walk */
        T_ASSERT(check_jass("halt"));
        y2 = h2->s.origin2.y, y3 = h3->s.origin2.y;
        hso_run();
        T_ASSERT(check_jass("still"));
        T_FEQ(h2->s.origin2.y, y2, 1.0f); /* the stopped and the held walker stand */
        T_FEQ(h3->s.origin2.y, y3, 1.0f);
        T_ASSERT(h1->orders->holding_position && h3->orders->holding_position); /* and the held units still hold */
    }
    G_SetSLKRows("UnitData", old_data);
    free_slk_rows(data);
    reset_entities();
}
#endif
