/*
 * t_buff_rawcode_zero.c - rawcode 0 names no buff. #1785's lookup matched a status by the buff it shows as, and a
 * status that shows none (a timed Axxx status, G_UnitStatusBuffCode 0) matched 0: GetUnitAbilityLevel(u, 0) read 1
 * and UnitRemoveAbility(u, 0) took that status off. 1.29.2 read 0 for a Robo-Goblin Tinker
 * (tools/parity/probes/hero-morphs.j, buff 0 for its rows).
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

TEST(wc3_buff_rawcode_zero, rawcode_zero_reads_no_buff_and_removes_nothing) {
    edict_t *unit = NULL;
    reset_entities(); setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n  unit target = null\nendglobals\n"
        "function main takes nothing returns nothing\n"
        "  set target = CreateUnit(Player(0), 'hfoo', 0, 0, 0)\n"
        "endfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(GetUnitAbilityLevel(target, 0) == 0, \"level of 0: \" + I2S(GetUnitAbilityLevel(target, 0)))\n"
        "  call BJassAssert(not UnitRemoveAbility(target, 0), \"UnitRemoveAbility 0\")\n"
        "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) unit = ent;
    T_NOT_NULL(unit);
    if (!unit) return;
    /* A timed status of an ability rawcode shows no buff (G_UnitStatusBuffCode 0). */
    T_NOT_NULL(S_SpellApplyTimedStatus(unit, "AHtb", 1, 10.0f));
    T_EQ(G_UnitStatusBuffCode(unit_findstatus(unit, MAKEFOURCC('A','H','t','b'))), 0u);
    jass_callbyname(level.vm, "verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    jass_rterror_clear(level.vm);
    T_NOT_NULL(unit_findstatus(unit, MAKEFOURCC('A','H','t','b')));
}
#endif
