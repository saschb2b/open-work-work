/*
 * t_tech_max_level.c -- SetPlayerTechResearched above an upgrade's maximum holds it at the maximum (#1805). 1.29.2
 * measured with tools/parity/probes/combat-upgrades.j: Sorceress Adept Training (max 2) set to 3 leaves a Sorceress
 * at level 2's 405 life / 400 mana, and Marksmanship (max 1) set to 2 or 3 at level 1's damage. Ours applied the
 * extra levels (445 / 500). The fixture's Rhac has maxlevel 1 and Rhme 3.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

TEST(wc3_tech_max_level, set_tech_researched_holds_at_the_maximum) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetPlayerTechResearched(Player(0), 'Rhac', 3)\n"
        "  call BJassAssert(GetPlayerTechResearched(Player(0), 'Rhac', true), \"Rhac is researched\")\n"
        "  call BJassAssert(GetPlayerTechCount(Player(0), 'Rhac', true) == 1, \"3 holds at its maximum, 1\")\n"
        "  call SetPlayerTechResearched(Player(0), 'Rhme', 2)\n"
        "  call BJassAssert(GetPlayerTechCount(Player(0), 'Rhme', true) == 2, \"a level within the maximum is kept\")\n"
        "  call SetPlayerTechResearched(Player(0), 'Rhme', 9)\n"
        "  call BJassAssert(GetPlayerTechCount(Player(0), 'Rhme', true) == 3, \"9 holds at 3\")\n"
        "endfunction\n"));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

#endif
