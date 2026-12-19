#ifdef BZ_TESTS
/* A unit made in range on a scanner's scan frame (#1338). 1.29.2 acquired a Peasant made by a JASS timer every 1.537 s
 * 0.008 to 0.500 s after it was made (tools/parity/probes/acquire-scan-phase.j). The engine missed one made on the
 * scanner's own scan frame and took it a whole cycle later, up to 0.597 s after. */
#include "test.h"
#include "../g_local.h"
#include "jass/jass.h"

bool run_test_jass(cstring_t src);
bool check_jass(cstring_t func);
void setup_test_world(void);
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

#define ASF_FRAMES 650 // frames; 65 s, 40 rounds of the probe's 1.537 s

/* The Footman acquires within 500; the Peasant has no weapon. */
static char const asf_weapons[] =
    "ID;PWXL;N;EBB;Y3;X11\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
    "C;Y1;X10;K\"dmgpt1\"\nC;Y1;X11;K\"dice1\"\n"
    "C;Y2;X1;K\"hpea\"\nC;Y2;X2;K0\nC;Y2;X3;K\"_\"\nC;Y2;X4;K\"normal\"\nC;Y2;X5;K\"_\"\n"
    "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K1\nC;Y3;X3;K\"ground,structure,debris,item,ward\"\nC;Y3;X4;K\"normal\"\n"
    "C;Y3;X5;K\"normal\"\nC;Y3;X6;K1\nC;Y3;X7;K90\nC;Y3;X8;K1.0\nC;Y3;X9;K500\nC;Y3;X10;K0.3\nC;Y3;X11;K1\nE\n";
static char const asf_data[] =
    "ID;PWXL;N;EBB;Y3;X3\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
    "C;Y2;X1;K\"hpea\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\n"
    "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\nE\n";

static char const asf_script[] =
    "globals\n"
    "    timer clock = CreateTimer()\n"
    "    unit a = null\n"
    "    unit b = null\n"
    "    real made = 0.0\n"
    "    integer rounds = 0\n"
    "    integer acqs = 0\n"
    "    real worst = 0.0\n"
    "endglobals\n"
    "function Round takes nothing returns nothing\n"
    "    if b != null then\n"
    "        call RemoveUnit(b)\n"
    "    endif\n"
    "    set b = CreateUnit(Player(0), 'hpea', 200.0, 0.0, 180.0)\n"
    "    set made = TimerGetElapsed(clock)\n"
    "    set rounds = rounds + 1\n"
    "endfunction\n"
    "function Acq takes nothing returns nothing\n"
    "    local real d = TimerGetElapsed(clock) - made\n"
    "    set acqs = acqs + 1\n"
    "    if d > worst then\n"
    "        set worst = d\n"
    "    endif\n"
    "    call RemoveUnit(b)\n"
    "    set b = null\n"
    "endfunction\n"
    "function Check takes nothing returns nothing\n"
    "    call BJassAssert(rounds >= 40, \"40 rounds\")\n"
    "    call BJassAssert(acqs >= rounds - 1, \"every Peasant acquired but the last, made as the run ends\")\n"
    "    call BJassAssert(worst <= 0.5001, \"each within one 0.5 s cycle of its making, as in 1.29.2\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "    local trigger t = CreateTrigger()\n"
    "    call TimerStart(clock, 100000.0, false, null)\n"
    "    set a = CreateUnit(Player(1), 'hfoo', 0.0, 0.0, 0.0)\n"
    "    call TriggerRegisterUnitEvent(t, a, EVENT_UNIT_ACQUIRED_TARGET)\n"
    "    call TriggerAddAction(t, function Acq)\n"
    "    call TimerStart(CreateTimer(), 1.537, true, function Round)\n"
    "endfunction\n";

TEST(wc3_acquire_same_frame, a_unit_made_on_the_scan_frame_is_acquired_on_it) {
    slkTestData_t *weapons = parse_slk_string(asf_weapons), *data = parse_slk_string(asf_data);
    reset_entities();
    setup_test_world();
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman; /* an empty slot's units are no enemy */
    slkTestData_t *old_weapons = G_SetSLKRows("UnitWeapons", weapons), *old_data = G_SetSLKRows("UnitData", data);
    T_ASSERT(run_test_jass(asf_script));
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, ASF_FRAMES) {
        level.time += FRAMETIME;
        globals.RunFrame();
        CM_ProcessPathJobs(65536);
    }
    T_ASSERT(check_jass("Check"));
    G_SetSLKRows("UnitWeapons", old_weapons);
    G_SetSLKRows("UnitData", old_data);
    free_slk_rows(data);
    free_slk_rows(weapons);
    reset_entities();
    setup_test_world();
}
#endif
