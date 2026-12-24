/*
 * t_stun_bpse.c - what scripts read from a stunned or sleeping unit (#1785). In 1.29.2 a Footman hit by Storm Bolt or
 * War Stomp carries BPSE ("Stunned (Pause)") for the stun's length and IsUnitType(UNIT_TYPE_STUNNED) stays false,
 * as it does for a sleeping one (tools/parity/probes/stun-bpse.j). Ours kept the stun as Bstu,
 * so GetUnitAbilityLevel(u, 'BPSE') read 0 and UnitRemoveAbility(u, 'BPSE') kept the stun, and answered STUNNED
 * from its own stun state.
 * docs/games/warcraft-3/custom-map-script-contracts.md#jass
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define SBP_STUN 2.0f // seconds; a stun shorter than the test's run so its end is seen

static cstring_t const sbp_script =
    "globals\n  unit target = null\nendglobals\n"
    "function main takes nothing returns nothing\n"
    "  set target = CreateUnit(Player(0), 'hfoo', 0, 0, 0)\n"
    "endfunction\n"
    "function stunned takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitAbilityLevel(target, 'BPSE') == 1, \"BPSE \" + I2S(GetUnitAbilityLevel(target, 'BPSE')))\n"
    "  call BJassAssert(not IsUnitType(target, UNIT_TYPE_STUNNED), \"STUNNED while stunned\")\n"
    "endfunction\n"
    "function free takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitAbilityLevel(target, 'BPSE') == 0, \"BPSE after the stun\")\n"
    "  call BJassAssert(not IsUnitType(target, UNIT_TYPE_STUNNED), \"STUNNED after the stun\")\n"
    "endfunction\n"
    "function asleep takes nothing returns nothing\n"
    "  call BJassAssert(not IsUnitType(target, UNIT_TYPE_STUNNED), \"STUNNED while asleep\")\n"
    "endfunction\n"
    "function unstun takes nothing returns nothing\n"
    "  call BJassAssert(UnitRemoveAbility(target, 'BPSE'), \"UnitRemoveAbility BPSE\")\n"
    "  call BJassAssert(GetUnitAbilityLevel(target, 'BPSE') == 0, \"BPSE after its removal\")\n"
    "endfunction\n"
    "function typed takes nothing returns nothing\n"
    "  call BJassAssert(not UnitAddType(target, UNIT_TYPE_STUNNED), \"UnitAddType STUNNED rejected\")\n"
    "  call BJassAssert(not IsUnitType(target, UNIT_TYPE_STUNNED), \"STUNNED stays false\")\n"
    "endfunction\n";

static edict_t *sbp_begin(void) {
    edict_t *unit = NULL;
    reset_entities(); setup_test_world();
    T_ASSERT(run_test_jass(sbp_script));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) unit = ent;
    T_NOT_NULL(unit);
    return unit;
}

static void sbp_call(cstring_t name) {
    jass_callbyname(level.vm, name, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS %s: %s\n", name, jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    jass_rterror_clear(level.vm);
}

/* The stun every stunning ability applies (S_SpellApplyStun) reads BPSE to scripts while it lasts, never STUNNED. */
TEST(wc3_stun_bpse, a_stunned_unit_carries_bpse_and_is_not_unit_type_stunned) {
    edict_t *unit = sbp_begin();
    if (!unit) return;
    S_SpellApplyStun(unit, NULL, 0, SBP_STUN);
    T_ASSERT(unit_hasstatusstate(unit, WC3_STATUS_STATE_STUNNED));
    sbp_call("stunned");
    FOR_LOOP(i, (uint32_t)(SBP_STUN * 1000.0f / FRAMETIME) + 2) level.time += FRAMETIME, level.framenum++, G_RunEntities();
    T_ASSERT(!unit_hasstatusstate(unit, WC3_STATUS_STATE_STUNNED));
    sbp_call("free");
}

/* UnitRemoveAbility(u, 'BPSE') ends the stun, as 1.29.2's does: the unit walks away at once. */
TEST(wc3_stun_bpse, removing_bpse_ends_the_stun) {
    edict_t *unit = sbp_begin();
    if (!unit) return;
    S_SpellApplyStun(unit, NULL, 0, SBP_STUN);
    sbp_call("unstun");
    T_ASSERT(!unit_hasstatusstate(unit, WC3_STATUS_STATE_STUNNED));
}

/* Sleep stops the unit as a stun does, and still does not read STUNNED. */
TEST(wc3_stun_bpse, a_sleeping_unit_is_not_unit_type_stunned) {
    edict_t *unit = sbp_begin();
    if (!unit) return;
    T_NOT_NULL(S_SpellApplyTimedStatus(unit, "BUsl", 1, 10.0f));
    sbp_call("asleep");
}

/* Retail 1.29.2 (#2790, probe-hero-ticks2.w3x): UnitAddType mutates only classification words;
 * UNIT_TYPE_STUNNED is rejected (returns false) and IsUnitType stays false. */
TEST(wc3_stun_bpse, unit_add_type_stunned_still_reads_stunned) {
    edict_t *unit = sbp_begin();
    if (!unit) return;
    sbp_call("typed");
}
#endif
