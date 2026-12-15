#ifdef BZ_TESTS
#include "t_utils.h"

/* Legion TD Mega's Crabs have 30 life. At 0.4 they died in 1.29.2, at 0.41 they kept walking.
 * The lane script counts deaths, so check the event as well as the life left on the unit. */
TEST(wc3_damage_min_life, a_fractional_hit_finishes_a_unit_once) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer deaths = 0\n"
        "endglobals\n"
        "function count_death takes nothing returns nothing\n"
        "  set deaths = deaths + 1\n"
        "endfunction\n"
        "function strike takes unit a, unit b, real damage returns nothing\n"
        "  call UnitDamageTarget(a, b, damage, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, null)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local unit a = CreateUnit(Player(0), 'hfoo', 0., 0., 0.)\n"
        "  local unit b = CreateUnit(Player(1), 'hfoo', 128., 0., 0.)\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterUnitEvent(t, b, EVENT_UNIT_DEATH)\n"
        "  call TriggerAddAction(t, function count_death)\n"
        "  call SetWidgetLife(b, 30.)\n"
        "  call strike(a, b, 29.59)\n"
        "  call BJassAssert(deaths == 0 and GetWidgetLife(b) > 0.405, \"0.41 lives\")\n"
        "  call SetWidgetLife(b, 30.)\n"
        "  call strike(a, b, 29.60)\n"
        "  call BJassAssert(GetWidgetLife(b) == 0. and IsUnitType(b, UNIT_TYPE_DEAD), \"0.40 dies\")\n"
        "  call strike(a, b, 1.)\n"
        "  call BJassAssert(deaths == 1, \"one death for the wave counter\")\n"
        "endfunction\n"));
}
#endif
