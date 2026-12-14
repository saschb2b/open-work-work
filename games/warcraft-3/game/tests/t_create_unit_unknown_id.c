/*
 * t_create_unit_unknown_id.c -- CreateUnit with a rawcode that names no unit returns null (#1746). 1.29.2 measured with
 * tools/parity/probes/create-unit-unknown-id.j: CreateUnit(Player(0), 'hmtr', ...), a typo for the Mortar Team, is
 * null and GetUnitTypeId of it 0. Ours made a ghost unit with that type id and no data that never died.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

TEST(wc3_create_unit_unknown_id, unknown_rawcode_gives_null) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'hmtr', 0.0, 0.0, 0.0)\n"
        "  local location l = Location(64.0, 0.0)\n"
        "  call BJassAssert(u == null, \"CreateUnit 'hmtr' must be null\")\n"
        "  call BJassAssert(GetUnitTypeId(u) == 0, \"GetUnitTypeId of it must be 0\")\n"
        "  call BJassAssert(CreateUnitAtLoc(Player(0), 'hmtr', l, 0.0) == null, \"CreateUnitAtLoc 'hmtr' must be null\")\n"
        "  call BJassAssert(BlzCreateUnitWithSkin(Player(0), 'hmtr', 0.0, 0.0, 0.0, 'hmtr') == null, \"with skin\")\n"
        "  set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call BJassAssert(GetUnitTypeId(u) == 'hfoo', \"a known rawcode still makes its unit\")\n"
        "endfunction\n"));
    T_ASSERT(!jass_rterror_pending(level.vm));
    edict_t *ent;
    int ghosts = 0;
    FOR_LOOP(i, globals.num_edicts) {
        ent = &globals.edicts[i];
        if (ent->inuse && ent->class_id == MAKEFOURCC('h', 'm', 't', 'r')) ghosts++;
    }
    T_EQ(ghosts, 0);
}

#endif
