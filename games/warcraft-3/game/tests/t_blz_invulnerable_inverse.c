/*
 * t_blz_invulnerable_inverse.c -- BlzIsUnitInvulnerable answers the inverse of the unit's state in 1.29.2 (#1658).
 * Measured with the hero-effect probes (40 units polled every 0.2 s): true for every vulnerable unit, false for a
 * Footman after SetUnitInvulnerable(u, true). Scripts written for 1.29 test "not BlzIsUnitInvulnerable(u)" to mean
 * invulnerable. Blizzard fixed the native later, and a map saved by a Reforged World Editor (w3i format 28 and later)
 * was written for the fixed meaning, which it keeps.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

TEST(wc3_blz_invulnerable_inverse, classic_maps_get_the_inverse) {
    static mapInfo_t classic = { .fileFormat = 25, .editorVersion = 6060 }; /* a 1.29 World Editor map */
    setup_test_world();
    level.mapinfo = &classic;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call BJassAssert(BlzIsUnitInvulnerable(u), \"a vulnerable unit reads true\")\n"
        "  call SetUnitInvulnerable(u, true)\n"
        "  call BJassAssert(not BlzIsUnitInvulnerable(u), \"an invulnerable unit reads false\")\n"
        "endfunction\n"));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_blz_invulnerable_inverse, reforged_maps_get_the_state) {
    static mapInfo_t wide = { .fileFormat = 33 }; /* Footmen Frenzy Solo 1.7's war3map.w3i */
    setup_test_world();
    level.mapinfo = &wide;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call BJassAssert(not BlzIsUnitInvulnerable(u), \"a vulnerable unit reads false\")\n"
        "  call SetUnitInvulnerable(u, true)\n"
        "  call BJassAssert(BlzIsUnitInvulnerable(u), \"an invulnerable unit reads true\")\n"
        "endfunction\n"));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

#endif
