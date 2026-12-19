#ifdef BZ_TESTS
/* Where an attack's missile starts and when it first hits (#1538). 1.29.2, measured with
 * tools/parity/probes/missile-flight*.j: the flight from the damage point to the hit is the distance from the launch
 * point, launchY ahead of the unit and launchX beside it, to the target, at Missilespeed; a target within a tenth of
 * a second's flight of that point is hit at the damage point. A Firelord (launch -12,100, Missilespeed 1200) hit a
 * Footman 200 away at its damage point and one 450 away 0.29 s after it. The engine put launchY to the unit's side
 * and stepped a missile on its launch frame or not, as its edict came after its shooter's or before. */
#include "test.h"
#include "../g_local.h"
#include "jass/jass.h"

bool run_test_jass(cstring_t src);
bool check_jass(cstring_t func);
void setup_test_world(void);
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
slkTestData_t *G_SetProfileRows(slkTestData_t *data);

#define MLP_FRAMES 20 // frames; 2 s, the first swing (damage point 0.5 s) and its flight

/* The fixture's Gryphon Rider (hgry) shoots like a Firelord here, without a hero's attack speed: launch -12,100,120,
 * damage point 0.5, one swing in the run, on foot. The fixture's Footman (hfoo) is the paused target, hit at impactZ
 * 120, as high as the launch, so the flight is flat. The fixture's UnitUI has no modelScale, and the launch point
 * scales with the model (M_GetEntityMatrix), so the script gives the shooter scale 1. */
static char const mlp_weapons[] =
    "ID;PWXL;N;EBB;Y3;X16\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
    "C;Y1;X10;K\"dmgpt1\"\nC;Y1;X11;K\"backSw1\"\nC;Y1;X12;K\"launchX\"\nC;Y1;X13;K\"launchY\"\nC;Y1;X14;K\"launchZ\"\n"
    "C;Y1;X15;K\"impactZ\"\nC;Y1;X16;K\"dice1\"\n"
    "C;Y2;X1;K\"hgry\"\nC;Y2;X2;K1\nC;Y2;X3;K\"ground,structure,debris,item,ward\"\nC;Y2;X4;K\"normal\"\n"
    "C;Y2;X5;K\"missile\"\nC;Y2;X6;K1\nC;Y2;X7;K600\nC;Y2;X8;K5.0\nC;Y2;X9;K600\nC;Y2;X10;K0.5\nC;Y2;X11;K0.5\n"
    "C;Y2;X12;K-12\nC;Y2;X13;K100\nC;Y2;X14;K120\nC;Y2;X15;K120\nC;Y2;X16;K1\n"
    "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K0\nC;Y3;X3;K\"_\"\nC;Y3;X4;K\"normal\"\nC;Y3;X5;K\"_\"\nC;Y3;X15;K120\nE\n";
static char const mlp_data[] =
    "ID;PWXL;N;EBB;Y3;X3\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
    "C;Y2;X1;K\"hgry\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\n"
    "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\nE\n";
static char const mlp_profile[] =
    "ID;PWXL;N;EBB;Y2;X2\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"Missilespeed\"\n"
    "C;Y2;X1;K\"hgry\"\nC;Y2;X2;K1200\nE\n";

/* One shooter facing east at a paused Footman `distance` east of it, ordered to attack it; Check asserts its swing
 * started in the order call. */
#define MLP_SCRIPT(distance) \
    "globals\n" \
    "    unit shooter = null\n" \
    "    unit foe = null\n" \
    "    integer swings = 0\n" \
    "endglobals\n" \
    "function Swing takes nothing returns nothing\n" \
    "    set swings = swings + 1\n" \
    "endfunction\n" \
    "function Check takes nothing returns nothing\n" \
    "    call BJassAssert(swings == 1, \"the swing started at the order\")\n" \
    "endfunction\n" \
    "function main takes nothing returns nothing\n" \
    "    local trigger s = CreateTrigger()\n" \
    "    set shooter = CreateUnit(Player(0), 'hgry', 0.0, 0.0, 0.0)\n" \
    "    call SetUnitScale(shooter, 1.0, 1.0, 1.0)\n" \
    "    set foe = CreateUnit(Player(1), 'hfoo', " distance ", 0.0, 180.0)\n" \
    "    call PauseUnit(foe, true)\n" \
    "    call TriggerRegisterUnitEvent(s, foe, EVENT_UNIT_ATTACKED)\n" \
    "    call TriggerAddAction(s, function Swing)\n" \
    "    call IssueTargetOrder(shooter, \"attack\", foe)\n" \
    "endfunction\n"

static char const mlp_near[] = MLP_SCRIPT("200.0");
static char const mlp_far[] = MLP_SCRIPT("450.0");

/* Runs `script` with the fixture rows installed and answers the milliseconds from the order to the Footman's first
 * damage, or -1 when it was not hit in MLP_FRAMES or the swing did not start at the order. Measured on level.time:
 * TimerGetElapsed reads a frame off it. */
static int32_t mlp_order_to_hit(cstring_t script) {
    slkTestData_t *weapons = parse_slk_string(mlp_weapons), *data = parse_slk_string(mlp_data);
    slkTestData_t *profile = parse_slk_string(mlp_profile);
    reset_entities();
    setup_test_world();
    /* an empty slot's units are no enemy */
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    slkTestData_t *old_weapons = G_SetSLKRows("UnitWeapons", weapons), *old_data = G_SetSLKRows("UnitData", data);
    slkTestData_t *old_profile = G_SetProfileRows(profile);
    uint32_t const start = level.time;
    int32_t hit = -1;
    edict_t *foe = NULL;
    if (run_test_jass(script)) {
        FOR_LOOP(i, globals.num_edicts)
            if (globals.edicts[i].inuse && globals.edicts[i].class_id == MAKEFOURCC('h','f','o','o')) foe = globals.edicts + i;
        level.started = level.scriptsStarted = true;
        for (uint32_t i = 0; foe && hit < 0 && i < MLP_FRAMES; i++) {
            level.time += FRAMETIME;
            globals.RunFrame();
            if (foe->health.value < foe->health.max_value) hit = (int32_t)(level.time - start);
        }
        if (!check_jass("Check")) hit = -1;
    }
    G_SetProfileRows(old_profile);
    G_SetSLKRows("UnitData", old_data);
    G_SetSLKRows("UnitWeapons", old_weapons);
    free_slk_rows(profile);
    free_slk_rows(data);
    free_slk_rows(weapons);
    reset_entities();
    setup_test_world();
    return hit;
}

/* 100 from the launch point, under the 120 a 1200 missile flies in a frame: hit at the damage point, as the Firelord
 * 200 from a Footman was. */
TEST(wc3_missile_launch_point, a_target_within_a_frame_of_the_launch_point_is_hit_at_the_damage_point) {
    T_EQ(mlp_order_to_hit(mlp_near), 500);
}

/* 350 from the launch point: the missile steps 120 on its launch frame and each after, and hits on the second frame
 * after the damage point (1.29.2: 0.29 s). From the unit's centre or its side it was the third. */
TEST(wc3_missile_launch_point, the_flight_starts_launch_y_ahead_of_the_unit) {
    T_EQ(mlp_order_to_hit(mlp_far), 700);
}
#endif
