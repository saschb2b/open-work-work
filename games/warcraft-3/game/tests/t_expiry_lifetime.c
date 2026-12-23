#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_hit_clock.h"
#include "../skills/s_immolation.h"

bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

static edict_t *elt_echo(void) {
    FILTER_EDICTS(e, e->inuse && e->class_id == IMPALE_ECHO_ID) return e;
    return NULL;
}

TEST(wc3_spell_hits, save_between_expiry_events_and_before_burn) {
    cstring_t path = Test_TempPath("wc3-save-impale-echo.bin");
    reset_entities();
    setup_test_world();
    level.time = 1000;
    edict_t *caster = alloc_test_unit(FS_SLKKey("hfoo"), 0, 0);
    edict_t *foot = alloc_test_unit(FS_SLKKey("hfoo"), 100, 0);
    foot->health.value = foot->health.max_value = 420;
    foot->svflags |= SVF_MONSTER;
    uint32_t const code = FS_SLKKey("AUim");
    heroabilitystatus_t *slot = S_SpellApplyTimedStatusFromAbility(foot, code, 1, "BUim", 1);
    T_NOT_NULL(slot);
    S_DisableSource(slot, caster, code);
    unit_removestatus(foot, slot, STATUS_REMOVE_SCRIPT);
    T_NULL(elt_echo());
    slot = S_SpellApplyTimedStatusFromAbility(foot, code, 1, "BUim", 1);
    S_DisableSource(slot, caster, code);
    level.time = 2000;
    unit_updatestatuses(foot);
    T_NOT_NULL(elt_echo());
    edict_t *summon = alloc_test_unit(FS_SLKKey("hfoo"), 200, 0);
    summon->summon_ability = FS_SLKKey("AUin");
    slot = S_SpellApplyTimedStatusFromAbility(summon, FS_SLKKey("ANpi"), 1, "BNpi", 0);
    T_NOT_NULL(slot);
    if (!slot) return;
    S_DisableSource(slot, summon, FS_SLKKey("ANpi"));
    slot->next_tick = 2010;
    T_ASSERT(WriteGame(path));
    slot->next_tick = 0;
    T_ASSERT(ReadGame(path));
    remove(path);
    edict_t *echo = elt_echo();
    T_NOT_NULL(echo);
    if (!echo) return;
    T_EQ(echo->owner, caster);
    T_EQ(echo->goalentity, foot);
    T_EQ(echo->freetime, 2020u);
    T_ASSERT(echo->think == impale_wave_think);
    slot = S_ImmolationStatus(summon, true);
    T_NOT_NULL(slot);
    if (slot) T_EQ(slot->next_tick, 2010u);
    /* A replacement incarnation cannot inherit either side of the callback. */
    caster->serial++;
    level.time += FRAMETIME;
    G_RunTimers();
    T_NULL(elt_echo());
    reset_entities();
}
#endif
