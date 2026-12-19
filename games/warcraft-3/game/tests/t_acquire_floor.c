#ifdef BZ_TESTS
/*
 * t_acquire_floor.c — SetUnitAcquireRange refuses a range of 50 or less (#1740).
 *
 * 1.29.2 keeps the unit's current acquisition range when a script sets 0, 1 or 50, and takes 51 and anything above
 * (tools/parity/probes/acquire-zero.j: a Footman and a Rifleman alike, a refused set after 300 leaves 300). Ours
 * stored every value, so a unit set to 0 never acquired anything.
 */
#include "t_utils.h"

/* The fixture's UnitWeapons has no acquire cell: a non-stock 450 for the Footman, weapons on. */
static char const aqf_weapons[] =
    "ID;PWXL;N;EBB;Y2;X5\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"acquire\"\nC;Y1;X3;K\"weapsOn\"\nC;Y1;X4;K\"dice1\"\nC;Y1;X5;K\"atkType1\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K450\nC;Y2;X3;K1\nC;Y2;X4;K1\nC;Y2;X5;K\"normal\"\nE\n";

TEST(wc3_acquire_floor, a_range_of_50_or_less_is_refused) {
    slkTestData_t *rows = parse_slk_string(aqf_weapons), *old = G_SetSLKRows("UnitWeapons", rows);
    reset_entities(); setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit u = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  local real d\n"
        "  set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set d = GetUnitAcquireRange(u)\n"
        "  call BJassAssert(d == 450.0, \"the type's acquire cell\")\n"
        "  call SetUnitAcquireRange(u, 0.0)\n"
        "  call BJassAssert(GetUnitAcquireRange(u) == d, \"0 keeps the type's range\")\n"
        "  call SetUnitAcquireRange(u, 300.0)\n"
        "  call SetUnitAcquireRange(u, 50.0)\n"
        "  call BJassAssert(GetUnitAcquireRange(u) == 300.0, \"50 keeps the range set before\")\n"
        "  call SetUnitAcquireRange(u, 1.0)\n"
        "  call BJassAssert(GetUnitAcquireRange(u) == 300.0, \"1 keeps the range set before\")\n"
        "  call SetUnitAcquireRange(u, 51.0)\n"
        "  call BJassAssert(GetUnitAcquireRange(u) == 51.0, \"51 is taken\")\n"
        "endfunction\n"));
    G_SetSLKRows("UnitWeapons", old); free_slk_rows(rows);
    reset_entities(); setup_test_world();
}

#endif
