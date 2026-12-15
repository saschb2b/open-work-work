#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_skills.h"

/* #1792: 1.29.2 exposes a visible, dead unit during the callback and a hidden
 * corpse at the following poll. Both reads use the original script handle. */
static void sdr_expire(bool image) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    T_ASSERT(run_test_jass(
        "globals\n unit subject = null\n integer deaths = 0\n boolean hidden = true\nendglobals\n"
        "function died takes nothing returns nothing\n"
        " set deaths = deaths + 1\n set hidden = IsUnitHidden(subject)\nendfunction\n"
        "function main takes nothing returns nothing\n local trigger t = CreateTrigger()\n"
        " set subject = CreateUnit(Player(0), 'hfoo', 128, 128, 0)\n"
        " call TriggerRegisterUnitEvent(t, subject, EVENT_UNIT_DEATH)\n"
        " call TriggerAddAction(t, function died)\nendfunction\n"
        "function checkHero takes nothing returns nothing\n"
        " call BJassAssert(GetUnitLevel(subject) == 10, \"hero level\")\nendfunction\n"
        "function checkLevel takes nothing returns nothing\n"
        " call BJassAssert(GetUnitLevel(subject) == 5, \"type level\")\nendfunction\n"
        "function checkDeath takes nothing returns nothing\n"
        " call BJassAssert(deaths == 1, \"one death\")\n"
        " call BJassAssert(not hidden, \"visible at death\")\n"
        " call BJassAssert(IsUnitHidden(subject), \"hidden after death\")\n"
        " call BJassAssert(GetUnitAbilityLevel(subject, 'BOmi') == 0, \"no illusion buff\")\nendfunction\n"));
    edict_t *unit = NULL;
    FILTER_EDICTS(u, u->inuse && u->class_id == MAKEFOURCC('h','f','o','o')) unit = u;
    T_NOT_NULL(unit);
    if (!unit) return;
    UnitBalance_t data = *unit->data.UnitBalance;
    if (image) {
        data.strength = 10;
        data.level = 5;
        unit->data.UnitBalance = &data;
        unit->unit_state->hero.level = 10;
        jass_callbyname(level.vm, "checkHero", false);
        T_ASSERT(!jass_rterror_pending(level.vm));
        unit->aiflags |= AI_ILLUSION;
        unit_addstatus(unit, "BOmi", 1);
        jass_callbyname(level.vm, "checkLevel", false);
        T_ASSERT(!jass_rterror_pending(level.vm));
        T_EQ(unit->unit_state->hero.level, 10u);
        jass_rterror_clear(level.vm);
    } else {
        unit->summon_ability = MAKEFOURCC('A','O','s','f');
        unit->aiflags |= AI_SUMMON_EXPLODES_ON_DEATH;
    }
    S_SpellApplyTimedLife(unit, 1, 1);
    level.time += 1000;
    G_RunEntities();
    G_RunEventsNow();
    T_ASSERT(unit->inuse && M_IsDead(unit));
    jass_callbyname(level.vm, "checkDeath", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    reset_entities();
}

TEST(wc3_summon_death_reads, wolf) { sdr_expire(false); }
TEST(wc3_summon_death_reads, mirror_image) { sdr_expire(true); }
#endif
