#ifdef BZ_TESTS

/* Rejuvenation heals once a second, the first a second after the effect (issue #1662). Retail 1.29.2
 * (unit-buff-timers.j, row rejuv: a Druid of the Claw's Rejuvenation on a Footman at 100/420, life read every 2 s):
 * 134, 201, 269, 336, 403, 420 at 2 ... 12 s, steps of DataA / Dur = 33.3 at 1, 2, 3 ... s. The engine healed it as
 * continuous regeneration from the effect: 164, 231, ... a step ahead the whole time. */

#include "t_utils.h"

#define RJT_START 1000u // milliseconds; level.time of the effect

static UnitBalance_t const rjt_balance = { .healthRegen = 0.0f }; /* the Footman's own regeneration kept out */

typedef struct { slkTestData_t *rows, *old; edict_t *druid, *foot; } rjtFix_t;

/* A Druid's Rejuvenation of `total` life over `dur` seconds on a friendly Footman at 100 of 1000 life. */
static void rjt_begin(rjtFix_t *fix, char const *total, char const *dur) {
    char slk[512];
    abilityitem_t item;
    spellTarget_t target;
    abilityCall_t call;

    snprintf(slk, sizeof(slk), "ID;PWXL;N;EBB;Y2;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Dur1\"\nC;Y1;X4;K\"HeroDur1\"\nC;Y1;X5;K\"DataA1\"\n"
        "C;Y1;X6;K\"BuffID1\"\nC;Y1;X7;K\"targs\"\n"
        "C;Y2;X1;K\"Arej\"\nC;Y2;X2;K\"Arej\"\nC;Y2;X3;K%s\nC;Y2;X4;K%s\nC;Y2;X5;K%s\nC;Y2;X6;K\"Brej\"\n"
        "C;Y2;X7;K\"air,ground,friend,self,vuln,invu\"\nE\n", dur, dur, total);
    reset_entities(); setup_test_world(); level.time = RJT_START;
    fix->rows = parse_slk_string(slk), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    fix->druid = alloc_test_unit(MAKEFOURCC('e','d','o','c'), 0, 0);
    fix->foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 100, 0);
    fix->druid->s.player = fix->foot->s.player = 0;
    fix->druid->svflags |= SVF_MONSTER; fix->foot->svflags |= SVF_MONSTER;
    fix->foot->data.UnitBalance = &rjt_balance;
    fix->foot->health.max_value = 1000.0f, fix->foot->health.value = 100.0f;
    item = S_AbilityItem(MAKEFOURCC('A','r','e','j'));
    target = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = fix->foot);
    call = MAKE(abilityCall_t, .item = &item, .target = &target);
    T_ASSERT(S_AbilityMessage(fix->druid, A_EXECUTE, &call));
    T_ASSERT(S_UnitHasStatus(fix->foot, MAKEFOURCC('B','r','e','j')));
}

static void rjt_end(rjtFix_t *fix) {
    reset_entities();
    G_SetSLKRows("AbilityData", fix->old), free_slk_rows(fix->rows);
}

/* The Footman's life once level.time is `ms` after the effect. */
static float rjt_life_at(rjtFix_t *fix, uint32_t ms) {
    while (level.time < RJT_START + ms) level.time += FRAMETIME, level.framenum++, G_RunEntities();
    return fix->foot->health.value;
}

TEST(wc3_rejuvenation_ticks, stock_rejuvenation_heals_a_twelfth_each_second_from_one_second) {
    rjtFix_t fix;
    float const step = 400.0f / 12.0f;

    rjt_begin(&fix, "400", "12");
    T_FEQ(rjt_life_at(&fix, 900), 100.0f, 0.01f);
    T_FEQ(rjt_life_at(&fix, 1000), 100.0f + step, 0.01f);
    T_FEQ(rjt_life_at(&fix, 1900), 100.0f + step, 0.01f);
    T_FEQ(rjt_life_at(&fix, 2000), 100.0f + 2.0f * step, 0.01f);
    T_FEQ(rjt_life_at(&fix, 11900), 100.0f + 11.0f * step, 0.05f);
    T_FEQ(rjt_life_at(&fix, 13000), 500.0f, 0.05f); /* the twelfth step comes with the buff's end */
    T_ASSERT(!S_UnitHasStatus(fix.foot, MAKEFOURCC('B','r','e','j')));
    T_FEQ(rjt_life_at(&fix, 15000), 500.0f, 0.05f);
    rjt_end(&fix);
}

TEST(wc3_rejuvenation_ticks, authored_total_and_duration_set_the_step) {
    rjtFix_t fix;

    rjt_begin(&fix, "90", "3");
    T_FEQ(rjt_life_at(&fix, 500), 100.0f, 0.01f);
    T_FEQ(rjt_life_at(&fix, 1000), 130.0f, 0.01f);
    T_FEQ(rjt_life_at(&fix, 2500), 160.0f, 0.01f);
    T_FEQ(rjt_life_at(&fix, 5000), 190.0f, 0.01f);
    rjt_end(&fix);
}

#endif
