#ifdef BZ_TESTS
/*
 * t_set_unit_facing_timed.c - SetUnitFacingTimed turns the gameplay facing over the duration and stops within 0.2 rad
 * of the goal (#1568).
 *
 * 1.29.2 (tools/parity/probes/set-unit-facing-timed.j, unit-facing.md): 63 Footmen facing east turned to 90, 180 or
 * 270 over 0.25 to 3.0 s by |angle| * 0.03 / duration on each 0.03 s update, the short way round, and stopped on the
 * first update that left them within 0.2 rad of the goal: 172.8 for 180 over 1.0 s, 79.2 for 90 over 0.75 s, 280.8
 * for 270 over 0.75 s, 170.1 for 180 over 2.0 s, at three call phases alike. A duration of 0 set it at once. The engine
 * set the goal at once whatever the duration. Covered: the linear turn on the updates after the call, the finals, the
 * zero duration, a SetUnitFacing that ends the turn, and a save in the middle of one.
 */
#include "test.h"
#include "t_utils.h"

void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *);
void free_slk_rows(slkTestData_t *);

#define SFTI_START 1000 // ms; the call's moment, a tick's end: the turn starts on the update at 1020 ms

static slkTestData_t *sfti_rows, *sfti_old;

/* A Footman (turnRate 0.6, orientInterp 0) facing east, made by a script that then runs `call` on it as `u`. */
static edict_t *sfti_begin(char const *call) {
    static char const units[] =
        "ID;PWXL;N;EBB;Y2;X4\n"
        "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"movetp\"\nC;Y1;X3;K\"turnRate\"\nC;Y1;X4;K\"orientInterp\"\n"
        "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K\"foot\"\nC;Y2;X3;K0.6\nC;Y2;X4;K0\nE\n";
    char script[512];
    edict_t *unit = NULL;
    reset_entities(); setup_test_world(); level.time = SFTI_START; level.started = true;
    sfti_rows = parse_slk_string(units), sfti_old = G_SetSLKRows("UnitData", sfti_rows);
    snprintf(script, sizeof(script), "function main takes nothing returns nothing\n  local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n  %s\nendfunction\n", call);
    T_ASSERT(run_test_jass(script));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) unit = ent;
    T_ASSERT(unit != NULL);
    return unit;
}

static void sfti_end(void) {
    G_SetSLKRows("UnitData", sfti_old); free_slk_rows(sfti_rows);
    level.started = false; reset_entities(); setup_test_world();
}

static void sfti_ticks(int count) {
    FOR_LOOP(i, count) level.time += FRAMETIME, level.framenum++, G_RunEntities(), M_RunFacings();
}

/* The gameplay facing in degrees, 0 to 360. */
static float sfti_deg(edict_t const *unit) { float const d = RAD2DEG(unit->facing); return d < 0.0f ? d + 360.0f : d; }

/* Each turn ends where 1.29.2's did, and the drawn facing GetUnitFacing reads comes to rest there too. */
TEST(wc3_set_unit_facing_timed, the_turn_stops_within_the_gate_as_measured) {
    static struct { char const *call; float final; } const cases[] = {
        { "call SetUnitFacingTimed(u, 180.0, 1.0)", 172.8f },
        { "call SetUnitFacingTimed(u, 90.0, 0.75)", 79.2f },
        { "call SetUnitFacingTimed(u, 270.0, 0.75)", 280.8f },
        { "call SetUnitFacingTimed(u, 180.0, 2.0)", 170.1f },
        { "call SetUnitFacingTimed(u, 90.0, 0.25)", 86.4f },
        { "call SetUnitFacingTimed(u, 180.0, 0.0)", 180.0f },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        edict_t *unit = sfti_begin(cases[i].call);
        sfti_ticks(40);
        T_FEQ(sfti_deg(unit), cases[i].final, 0.05f);
        T_FEQ(cosf(unit->s.angle), cosf(unit->facing), 0.001f);
        sfti_end();
    }
}

/* 180 over 1.0 s turns 5.4 degrees on each update after the call: 10 updates by 1.3 s, the first tick's 3 by 1.1 s. */
TEST(wc3_set_unit_facing_timed, the_turn_is_linear_from_the_call) {
    edict_t *unit = sfti_begin("call SetUnitFacingTimed(u, 180.0, 1.0)");
    T_FEQ(sfti_deg(unit), 0.0f, 0.001f);
    sfti_ticks(1);
    T_FEQ(sfti_deg(unit), 16.2f, 0.01f);
    sfti_ticks(2);
    T_FEQ(sfti_deg(unit), 54.0f, 0.01f);
    sfti_end();
}

/* SetUnitFacing during a timed turn sets its own angle and ends the turn. */
TEST(wc3_set_unit_facing_timed, set_unit_facing_ends_the_turn) {
    edict_t *unit = sfti_begin("call SetUnitFacingTimed(u, 180.0, 1.0)");
    sfti_ticks(2);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n  local group g = CreateGroup()\n  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n  call SetUnitFacing(FirstOfGroup(g), 45.0)\nendfunction\n"));
    sfti_ticks(10);
    T_FEQ(sfti_deg(unit), 45.0f, 0.01f);
    sfti_end();
}

/* A save in the middle of the turn keeps it (save 236): the turn goes on to the same end. */
TEST(wc3_set_unit_facing_timed, a_save_keeps_the_turn) {
    cstring_t const filename = Test_TempPath("wc3-set-unit-facing-timed.bin");
    edict_t *unit = sfti_begin("call SetUnitFacingTimed(u, 180.0, 1.0)");
    uint32_t const index = (uint32_t)(unit - g_edicts);
    sfti_ticks(3);
    T_ASSERT(WriteGame(filename));
    unit->facestep = 0.0f, unit->facegoal = 0.0f;
    T_ASSERT(ReadGame(filename));
    unit = g_edicts + index;
    sfti_ticks(10);
    T_FEQ(sfti_deg(unit), 172.8f, 0.05f);
    remove(filename);
    sfti_end();
}
#endif
