#ifdef BZ_TESTS
/* EVENT_UNIT_ACQUIRED_TARGET and EVENT_UNIT_TARGET_IN_RANGE (issue #1216). Measured in 1.29.2 (acq.j): a unit that
 * picks its own target, standing, on attack-move, answering a hit from 900 away or alerted by its camp, fires
 * ACQUIRED_TARGET with GetEventTargetUnit() the target; an explicit Attack order never does. TARGET_IN_RANGE fires
 * at every swing, on the tick of EVENT_PLAYER_UNIT_ATTACKED, whoever chose the target. */
#include "test.h"
#include "../g_local.h"
#include "jass/jass.h"

bool run_test_jass(cstring_t src);
bool check_jass(cstring_t func);
void setup_test_world(void);
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

/* A Footman with a 1-damage melee attack and acquisition 500; the Peasant has no weapon. The harness does not walk
 * units, so a swinging scene puts the Peasant in reach. */
static char const acq_weapons[] =
    "ID;PWXL;N;EBB;Y3;X11\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
    "C;Y1;X10;K\"dmgpt1\"\nC;Y1;X11;K\"dice1\"\n"
    "C;Y2;X1;K\"hpea\"\nC;Y2;X2;K0\nC;Y2;X3;K\"_\"\nC;Y2;X4;K\"normal\"\nC;Y2;X5;K\"_\"\n"
    "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K1\nC;Y3;X3;K\"ground,structure,debris,item,ward\"\nC;Y3;X4;K\"normal\"\n"
    "C;Y3;X5;K\"normal\"\nC;Y3;X6;K1\nC;Y3;X7;K90\nC;Y3;X8;K1.0\nC;Y3;X9;K500\nC;Y3;X10;K0.3\nC;Y3;X11;K1\nE\n";
static char const acq_data[] =
    "ID;PWXL;N;EBB;Y3;X3\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
    "C;Y2;X1;K\"hpea\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\n"
    "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\nE\n";

/* `scene` runs once the game has started, with the Footman a (Player 1) and the Peasant b (Player 0) in place. */
static void acq_run(cstring_t peasant_x, cstring_t scene, cstring_t check) {
    slkTestData_t *weapons = parse_slk_string(acq_weapons), *data = parse_slk_string(acq_data);
    char src[4096];
    reset_entities();
    setup_test_world();
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman; /* an empty slot's units are no enemy */
    slkTestData_t *old_weapons = G_SetSLKRows("UnitWeapons", weapons);
    slkTestData_t *old_data = G_SetSLKRows("UnitData", data);
    snprintf(src, sizeof(src),
        "globals\n"
        "    unit a = null\n"
        "    unit b = null\n"
        "    integer acq = 0\n"
        "    integer inrange = 0\n"
        "    integer wrong = 0\n"
        "endglobals\n"
        "function Acq takes nothing returns nothing\n"
        "    if GetTriggerUnit() == a and GetEventTargetUnit() == b then\n"
        "        set acq = acq + 1\n"
        "    else\n"
        "        set wrong = wrong + 1\n"
        "    endif\n"
        "endfunction\n"
        "function InRange takes nothing returns nothing\n"
        "    if GetTriggerUnit() == a and GetEventTargetUnit() == b then\n"
        "        set inrange = inrange + 1\n"
        "    else\n"
        "        set wrong = wrong + 1\n"
        "    endif\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "    call BJassAssert(wrong == 0, \"GetTriggerUnit is the attacker, GetEventTargetUnit its target\")\n"
        "%s"
        "endfunction\n"
        "function Scene takes nothing returns nothing\n"
        "%s"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local trigger t = CreateTrigger()\n"
        "    local trigger r = CreateTrigger()\n"
        "    set a = CreateUnit(Player(1), 'hfoo', 0.0, 0.0, 0.0)\n"
        "    set b = CreateUnit(Player(0), 'hpea', %s, 0.0, 180.0)\n"
        "    call TriggerRegisterUnitEvent(t, a, EVENT_UNIT_ACQUIRED_TARGET)\n"
        "    call TriggerAddAction(t, function Acq)\n"
        "    call TriggerRegisterUnitEvent(r, a, EVENT_UNIT_TARGET_IN_RANGE)\n"
        "    call TriggerAddAction(r, function InRange)\n"
        "endfunction\n", check, scene, peasant_x);
    T_ASSERT(run_test_jass(src));
    level.started = level.scriptsStarted = true;
    T_ASSERT(check_jass("Scene"));
    FOR_LOOP(i, 80) {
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

static char const acq_swings[] = "    call BJassAssert(inrange >= 2, \"every swing is in range\")\n";

TEST(wc3_acquired_target_event, standing_unit_acquires_a_peasant) {
    char check[256];
    snprintf(check, sizeof(check), "%s    call BJassAssert(acq == 1, \"one acquisition\")\n", acq_swings);
    acq_run("100.0", "", check);
}

TEST(wc3_acquired_target_event, explicit_attack_is_not_an_acquisition) {
    char check[256];
    snprintf(check, sizeof(check), "%s    call BJassAssert(acq == 0, \"an Attack order acquires nothing\")\n", acq_swings);
    acq_run("100.0", "    call IssueTargetOrder(a, \"attack\", b)\n", check);
}

TEST(wc3_acquired_target_event, a_hit_from_afar_is_acquired) {
    acq_run("900.0", "    call UnitDamageTarget(b, a, 10.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, null)\n",
            "    call BJassAssert(acq == 1, \"the attacker is acquired\")\n");
}

#endif
