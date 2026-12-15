#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_skills.h"

/* KillUnit runs in a timer before the entity pass. The original handle still
 * names a hidden corpse until the first invalid poll in summon-controls.j. */
static void ssd_kill(bool split) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    T_ASSERT(run_test_jass(
        "globals\n unit pet = null\nendglobals\n"
        "function main takes nothing returns nothing\n"
        " set pet = CreateUnit(Player(0), 'hfoo', 128, 128, 0)\nendfunction\n"
        "function kill takes nothing returns nothing\n"
        " call KillUnit(pet)\n"
        " call BJassAssert(IsUnitHidden(pet), \"hidden on return\")\nendfunction\n"));
    edict_t *unit = NULL;
    FILTER_EDICTS(u, u->inuse && u->class_id == MAKEFOURCC('h','f','o','o')) unit = u;
    T_NOT_NULL(unit);
    if (!unit) return;
    uint32_t const serial = unit->serial;
    if (split) {
        edict_t *hero = alloc_test_unit(MAKEFOURCC('N','p','b','m'), 0, 0);
        unit->class_id = MAKEFOURCC('n','p','n','3');
        unit->summon_ability = MAKEFOURCC('A','N','e','f');
        unit->owner = hero;
        hero->aiflags |= AI_SOUL_TRAPPED;
        edict_t *ctrl = S_SpellIdentityThinker(hero, unit->summon_ability, NULL);
        ctrl->think = brewmaster_split_think;
        ctrl->freetime = G_Time() + 45000;
    } else {
        unit->summon_ability = MAKEFOURCC('A','O','s','f');
        unit->aiflags |= AI_SUMMON_EXPLODES_ON_DEATH;
    }
    unit->think = monster_think;
    S_SpellApplyTimedLife(unit, 1, 45);
    jass_callbyname(level.vm, "kill", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    uint32_t const limit = split ? 2600 : 1800;
    for (uint32_t t = 0; t < limit; t += FRAMETIME) {
        G_RunEntities();
        level.time += FRAMETIME;
        if (t + FRAMETIME == limit - 200)
            T_ASSERT(unit->inuse && unit->serial == serial && M_IsDead(unit) && (unit->s.renderfx & RF_HIDDEN));
    }
    T_ASSERT(!unit->inuse || unit->serial != serial);
}

TEST(wc3_script_summon_death, wolf) { ssd_kill(false); }
TEST(wc3_script_summon_death, last_split_spirit) { ssd_kill(true); }
#endif
