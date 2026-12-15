#ifdef BZ_TESTS
#include "t_utils.h"

#define SRG_SCROLL MAKEFOURCC('A','I','s','l')
#define SRG_LIFE MAKEFOURCC('B','I','r','l')
#define SRG_OLD MAKEFOURCC('B','I','r','g')
#define SRG_MANA MAKEFOURCC('B','I','r','m')

static char const srg_rows[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\n"
    "C;X5;K\"DataB1\"\nC;X6;K\"Area1\"\nC;X7;K\"targs1\"\n"
    "C;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AIsl\"\nC;X2;K\"AIsl\"\nC;X3;K1\nC;X4;K225\nC;X5;K0\nC;X6;K600\n"
    "C;X7;K\"air,ground,friend,self,organic,vuln,invu\"\nC;X8;K45\nC;X9;K45\nC;X10;K\"BIrg,BIrl,BIrm\"\n"
    "C;Y3;X1;K\"AIrl\"\nC;X2;K\"AIrl\"\nC;X3;K1\nC;X4;K400\nC;X5;K0\n"
    "C;X7;K\"air,ground,friend,self,organic,vuln,invu\"\nC;X8;K45\nC;X9;K45\nC;X10;K\"BIrg,BIrl,BIrm\"\nE\n";

typedef struct { slkTestData_t *rows, *old; edict_t *user, *foot, *control; } srgFixture_t;
static UnitBalance_t const srg_balance = { .healthRegen = 0.25f, .healthRegenType = "always" };

static edict_t *srg_unit(float distance) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), distance, 0);
    unit->s.player = 0;
    unit->targtype = TARG_GROUND;
    unit->svflags |= SVF_MONSTER;
    unit->spawn_time = G_Time();
    unit->collision = 31;
    unit->health.value = 100;
    unit->health.max_value = 420;
    unit->data.UnitBalance = &srg_balance;
    gi.LinkEntity(unit);
    return unit;
}

static srgFixture_t srg_begin(void) {
    reset_entities();
    setup_test_world();
    level.time = 3000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    srgFixture_t f = { .rows = parse_slk_string(srg_rows), .user = srg_unit(0),
                      .foot = srg_unit(630), .control = srg_unit(640) };
    f.old = G_SetSLKRows("AbilityData", f.rows);
    return f;
}

static void srg_end(srgFixture_t *f) {
    reset_entities();
    G_SetSLKRows("AbilityData", f->old);
    free_slk_rows(f->rows);
}

static void srg_scroll(srgFixture_t *f) {
    abilityitem_t item = S_AbilityItem(SRG_SCROLL);
    abilityCall_t call = MAKE(abilityCall_t, .item = &item, .entity = f->user);
    T_ASSERT(S_AbilityMessage(f->user, A_ITEM_USE, &call));
}

static void srg_run_until(srgFixture_t *f, uint32_t time) {
    while (level.time < time) {
        level.time = MIN(level.time + FRAMETIME, time);
        G_RunEntity(f->user);
        G_RunEntity(f->foot);
        G_RunEntity(f->control);
    }
}

static void srg_life_buff(edict_t *unit) {
    T_NOT_NULL(unit_findstatus(unit, SRG_LIFE));
    T_NULL(unit_findstatus(unit, SRG_OLD));
    T_NULL(unit_findstatus(unit, SRG_MANA));
}

TEST(wc3_scroll_regeneration, life_buff_and_full_heal_from_first_pulse_to_expiry) {
    srgFixture_t f = srg_begin();
    srg_scroll(&f);
    srg_life_buff(f.user);
    srg_life_buff(f.foot);
    T_NULL(unit_findstatus(f.control, SRG_LIFE));
    T_FEQ(f.foot->health.value, 100, 0.001f);
    srg_run_until(&f, 3900);
    T_FEQ(f.foot->health.value, f.control->health.value, 0.001f);
    T_ASSERT(f.control->health.value > 100);
    srg_run_until(&f, 4000);
    T_FEQ(f.foot->health.value - f.control->health.value, 5, 0.002f);
    T_FEQ(f.user->health.value - f.control->health.value, 5, 0.002f);
    srg_run_until(&f, 47900);
    T_FEQ(f.foot->health.value - f.control->health.value, 220, 0.01f);
    srg_life_buff(f.foot);
    srg_run_until(&f, 48000);
    T_FEQ(f.foot->health.value - f.control->health.value, 225, 0.01f);
    T_NULL(unit_findstatus(f.foot, SRG_LIFE));
    srg_run_until(&f, 49000);
    T_FEQ(f.foot->health.value - f.control->health.value, 225, 0.01f);
    srg_end(&f);
}

TEST(wc3_scroll_regeneration, refresh_preserves_phase_through_off_phase_expiry) {
    srgFixture_t f = srg_begin();
    srg_scroll(&f);
    srg_run_until(&f, 10350);
    T_FEQ(f.foot->health.value - f.control->health.value, 35, 0.006f);
    srg_scroll(&f);
    T_FEQ(f.foot->health.value - f.control->health.value, 35, 0.006f);
    srg_run_until(&f, 10950);
    T_FEQ(f.foot->health.value - f.control->health.value, 35, 0.006f);
    srg_run_until(&f, 11000);
    T_FEQ(f.foot->health.value - f.control->health.value, 40, 0.006f);

    srg_run_until(&f, 55300);
    srg_life_buff(f.user);
    T_FEQ(f.user->health.value - f.control->health.value, 260, 0.012f);
    srg_run_until(&f, 55400);
    T_NULL(unit_findstatus(f.user, SRG_LIFE));
    T_FEQ(f.user->health.value - f.control->health.value, 260, 0.012f);
    srg_end(&f);
}

TEST(wc3_scroll_regeneration, a_scroll_cast_after_damage_starts_a_new_schedule) {
    srgFixture_t f = srg_begin();
    srg_scroll(&f);
    srg_run_until(&f, 6000);
    edict_t *attacker = srg_unit(50);
    attacker->s.player = 1;
    S_ResolveAttackHit(attacker, f.foot, 20);
    T_NULL(unit_findstatus(f.foot, SRG_LIFE));
    float const after_hit = f.foot->health.value - f.control->health.value;

    srg_run_until(&f, 6500);
    srg_scroll(&f);
    srg_life_buff(f.foot);
    srg_run_until(&f, 7400);
    T_FEQ(f.foot->health.value - f.control->health.value, after_hit, 0.006f);
    srg_run_until(&f, 7500);
    T_FEQ(f.foot->health.value - f.control->health.value, after_hit + 5, 0.006f);
    srg_end(&f);
}

#include "salve_pulses.inc"

TEST(wc3_scroll_regeneration, targeted_salve_buffs_only_the_patient) {
    srgFixture_t f = srg_begin();
    abilityitem_t salve = S_AbilityItem(MAKEFOURCC('A','I','r','l'));
    spellTarget_t target = { .type = SPELL_TARGET_UNIT, .entity = f.foot };
    abilityCall_t call = MAKE(abilityCall_t, .item = &salve, .target = &target);
    T_ASSERT(S_AbilityMessage(f.user, A_EXECUTE, &call));
    srg_life_buff(f.foot);
    T_NULL(unit_findstatus(f.user, SRG_LIFE));
    T_NULL(unit_findstatus(f.user, SRG_OLD));
    T_FEQ(f.foot->health.value, 100, 0.001f);
    srg_end(&f);
}

TEST(wc3_scroll_regeneration, save_and_load_preserve_the_deadline_and_remaining_heal) {
    srgFixture_t f = srg_begin();
    srg_scroll(&f);
    srg_run_until(&f, 12350);
    T_FEQ(f.foot->health.value - f.control->health.value, 45, 0.006f);
    uint32_t const user_num = f.user->s.number, foot_num = f.foot->s.number, control_num = f.control->s.number;
    cstring_t path = Test_TempPath("scroll-regeneration-mid-duration.bin");
    bool const saved = WriteGame(path);
    T_ASSERT(saved);
    bool const loaded = saved && ReadGame(path);
    T_ASSERT(loaded);
    remove(path);
    if (loaded) {
        T_EQ(level.time, 12350u);
        f.user = &g_edicts[user_num];
        f.foot = &g_edicts[foot_num];
        f.control = &g_edicts[control_num];
        f.user->data.UnitBalance = f.foot->data.UnitBalance = f.control->data.UnitBalance = &srg_balance;
        srg_life_buff(f.foot);
        heroabilitystatus_t const *status = unit_findstatus(f.foot, SRG_LIFE);
        if (status) {
            T_EQ(status->source, f.foot);
            T_EQ(status->source_spawn_time, f.foot->spawn_time);
            T_EQ(status->next_tick, 13000u);
            T_EQ(status->timestamp, 48000u);
        }
        srg_run_until(&f, 12950);
        T_FEQ(f.foot->health.value - f.control->health.value, 45, 0.006f);
        srg_run_until(&f, 13000);
        T_FEQ(f.foot->health.value - f.control->health.value, 50, 0.006f);
        srg_run_until(&f, 48000);
        T_FEQ(f.foot->health.value - f.control->health.value, 225, 0.01f);
        T_NULL(unit_findstatus(f.foot, SRG_LIFE));
    }
    srg_end(&f);
}
#endif
