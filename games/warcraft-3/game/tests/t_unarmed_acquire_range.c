/*
 * t_unarmed_acquire_range.c -- GetUnitAcquireRange of an unarmed structure is 0 (#1806). 1.29.2 measured with
 * tools/parity/probes/combat-upgrades.j: a Scout Tower and a Farm read 0 for every player, before and after
 * upgrades; ours read the Scout Tower's authored acquire of 800 and the Farm's fallback of half its sight, 450.
 * Armed units matched (Footman 500, Rifleman 600, ...). The fixture's Barracks is such an unarmed structure.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

TEST(wc3_unarmed_acquire_range, an_unarmed_structure_reads_zero) {
    edict_t *barracks = NULL;

    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit uar_barracks = null\n"
        "endglobals\n"
        "function UAR_Check takes nothing returns nothing\n"
        "  call BJassAssert(GetUnitAcquireRange(uar_barracks) == 0.0, \"an unarmed structure acquires at 0\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set uar_barracks = CreateUnit(Player(0), 'hbar', 0.0, 0.0, 270.0)\n"
        "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts)
        if (globals.edicts[i].inuse && globals.edicts[i].class_id == MAKEFOURCC('h', 'b', 'a', 'r'))
            barracks = &globals.edicts[i];
    T_NOT_NULL(barracks);
    if (barracks) {
        T_ASSERT(G_UnitIsStructure(barracks));
        T_EQ(S_UnitWeaponsOn(barracks), 0u);
        /* The fixture's row has no sight; a Farm's spawn keeps half its 900 sight, the fallback for no acquire. */
        barracks->runtime.acquisition_range = 450.0f;
        jass_callbyname(level.vm, "UAR_Check", false);
    }
    T_ASSERT(!jass_rterror_pending(level.vm));
}

#endif
