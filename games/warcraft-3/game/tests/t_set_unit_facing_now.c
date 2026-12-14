#ifdef BZ_TESTS
/*
 * t_set_unit_facing_now.c - SetUnitFacing sets the gameplay facing in the call; only the drawn facing trails (#1542).
 *
 * 1.29.2 (tools/parity/probes/set-unit-facing.j, unit-facing.md): a Naga Sea Witch and a Priestess of the Moon given
 * SetUnitFacing 180 and an arrow at a Footman due west in the same call fired CHANNEL in the order call, which an arrow
 * does only within 0.2 rad of its target, while GetUnitFacing still read 0. The mover does not turn it at turnRate.
 */
#include "test.h"
#include "t_utils.h"

void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *);
void free_slk_rows(slkTestData_t *);

/* A Footman with a turn rate looking east is turned to 180 by script: before any tick its gameplay facing is 180
 * degrees and its drawn facing, which GetUnitFacing reads, still 0. */
TEST(wc3_set_unit_facing_now, the_gameplay_facing_is_set_in_the_call) {
    static char const units[] =
        "ID;PWXL;N;EBB;Y2;X4\n"
        "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"movetp\"\nC;Y1;X3;K\"turnRate\"\nC;Y1;X4;K\"orientInterp\"\n"
        "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K\"foot\"\nC;Y2;X3;K0.6\nC;Y2;X4;K0\nE\n";
    slkTestData_t *rows, *old;
    edict_t *unit = NULL;
    reset_entities(); setup_test_world(); level.time = 0; level.started = true;
    rows = parse_slk_string(units), old = G_SetSLKRows("UnitData", rows);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call SetUnitFacing(u, 180.0)\n"
        "  call BJassAssert(GetUnitFacing(u) < 0.001, \"the drawn facing has not turned in the call\")\n"
        "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) unit = ent;
    T_ASSERT(unit != NULL);
    if (unit) {
        T_FEQ(cosf(unit->facing), -1.0f, 0.0001f);
        T_FEQ(unit->s.angle, 0.0f, 0.0001f);
    }
    G_SetSLKRows("UnitData", old); free_slk_rows(rows);
    level.started = false; reset_entities(); setup_test_world();
}
#endif
