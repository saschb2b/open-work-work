/*
 * t_hidden_not_invisible.c -- IsUnitHidden is false for an invisible unit (#1686). 1.29.2 measured with
 * tools/parity/probes/unit-stealth-cargo.j: a Footman under the Sorceress's Invisibility reads invis=1 vis=0 hidden=0
 * for player 1, and a Blademaster in Wind Walk reads IsUnitHidden false throughout; ShowUnit(u, false) and a unit
 * loaded into a Zeppelin read true. Invisibility shares RF_HIDDEN with those states, so ours answered true.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

TEST(wc3_hidden_not_invisible, an_invisible_unit_is_not_hidden) {
    edict_t *footman = NULL;

    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit hni_u = null\n"
        "endglobals\n"
        "function HNI_Invisible takes nothing returns nothing\n"
        "  call BJassAssert(not IsUnitHidden(hni_u), \"an invisible unit is not hidden\")\n"
        "  call ShowUnit(hni_u, false)\n"
        "endfunction\n"
        "function HNI_Shown takes nothing returns nothing\n"
        "  call BJassAssert(not IsUnitHidden(hni_u), \"a visible unit is not hidden\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set hni_u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call ShowUnit(hni_u, false)\n"
        "  call BJassAssert(IsUnitHidden(hni_u), \"ShowUnit false hides the unit\")\n"
        "  call ShowUnit(hni_u, true)\n"
        "  call HNI_Shown()\n"
        "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts)
        if (globals.edicts[i].inuse && globals.edicts[i].class_id == MAKEFOURCC('h', 'f', 'o', 'o'))
            footman = &globals.edicts[i];
    T_NOT_NULL(footman);
    if (!footman) return;
    /* What Invisibility's buff leaves on the unit (t_wards.c): the Binv status and RF_HIDDEN. */
    footman->s.renderfx |= RF_HIDDEN;
    T_ASSERT(unit_addtimedstatus(footman, "Binv", 1, 5.0f));
    T_ASSERT(footman->s.renderfx & RF_HIDDEN);
    T_ASSERT(S_UnitUsesInvisibilityRenderFlag(footman));
    jass_callbyname(level.vm, "HNI_Invisible", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

#endif
