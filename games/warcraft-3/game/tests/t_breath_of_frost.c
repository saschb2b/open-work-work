#ifdef BZ_TESTS
/* Breath of Frost (ACbf) breathes a cone as Breath of Fire does, then its buff hurts each second. 1.29.2
 * (spell-order-rest.j, a Paladin given ACbf): ordered at an enemy Footman 300 away or at its point, the Footman went
 * from 420 to 356 life in 2.2 s, DataA1 50 and DataE1 7 twice, and own units in the cone were spared. Ours cast Frost
 * Nova on the unit, read DataB1 (99999, the cone's damage cap) as its damage and killed it, and refused the point (#3095).
 * Values here are no stock numbers: 45 at once, 6 a second, Dur 4. */
#include "t_utils.h"
#include "../units/script_order.h"

static char const bfr_rows[] =
    "ID;PWXL;N;EBB;Y2;X13\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"Dur1\"\nC;Y1;X5;K\"HeroDur1\"\n"
    "C;Y1;X6;K\"Area1\"\nC;Y1;X7;K\"Rng1\"\nC;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataB1\"\nC;Y1;X10;K\"DataC1\"\n"
    "C;Y1;X11;K\"DataD1\"\nC;Y1;X12;K\"DataE1\"\nC;Y1;X13;K\"BuffID1\"\n"
    "C;Y2;X1;K\"ACbf\"\nC;Y2;X2;K\"ACbf\"\nC;Y2;X3;K\"ground,air\"\nC;Y2;X4;K4\nC;Y2;X5;K4\nC;Y2;X6;K140\n"
    "C;Y2;X7;K700\nC;Y2;X8;K45\nC;Y2;X9;K99999\nC;Y2;X10;K700\nC;Y2;X11;K140\nC;Y2;X12;K6\nC;Y2;X13;K\"BCbf\"\nE\n";
static char const bfr_config[] = "[ACbf]\nMissilespeed=1050\n";

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *caster, *foe, *friend;
    UnitBalance_t still[2]; /* no regeneration: only the breath moves their life */
} bfrFix_t;

static void bfr_begin(bfrFix_t *fix) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(bfr_rows), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(bfr_config));
    fix->caster = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    fix->caster->s.player = 0, fix->caster->svflags |= SVF_MONSTER, fix->caster->targtype = TARG_GROUND;
    fix->caster->unit_state->ranks[0] = MAKE(heroability_t, .code = FS_SLKKey("ACbf"), .level = 1);
    fix->caster->mana.value = fix->caster->mana.max_value = 500;
    fix->foe = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 300, 0);
    fix->friend = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 200, 20);
    edict_t *const units[] = { fix->foe, fix->friend };
    FOR_LOOP(i, 2) {
        edict_t *const unit = units[i];
        unit->s.player = i ? 0 : 1, unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND;
        unit->health.value = unit->health.max_value = 420;
        unit->stand = unit_stand;
        if (unit->data.UnitBalance) fix->still[i] = *unit->data.UnitBalance;
        fix->still[i].healthRegen = 0;
        unit->data.UnitBalance = &fix->still[i];
    }
}

static void bfr_end(bfrFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old), free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void bfr_run_to(uint32_t time) {
    while (level.time < time) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

TEST(wc3_breath_of_frost, a_cone_then_a_hurt_each_second) {
    bfrFix_t fix;
    bfr_begin(&fix);
    T_ASSERT(S_CastPointTargetSpell(fix.caster, FS_SLKKey("ACbf"), &fix.foe->s.origin2));
    bfr_run_to(3200);
    T_FEQ(fix.foe->health.value, 420 - 45 - 2 * 6, 0.01f);
    T_FEQ(fix.friend->health.value, 420, 0.01f);
    bfr_run_to(9000);
    float const after = fix.foe->health.value;
    T_ASSERT(after < 420 - 45 - 2 * 6 && after >= 420 - 45 - 4 * 6); /* hurts until Dur ends; the last unmeasured */
    bfr_run_to(15000);
    T_FEQ(fix.foe->health.value, after, 0.01f);
    bfr_end(&fix);
}

/* A unit order gives the point it stands at, as 1.29.2 took it. */
TEST(wc3_breath_of_frost, an_order_at_a_unit_breathes_at_its_place) {
    bfrFix_t fix;
    bfr_begin(&fix);
    T_ASSERT(G_ScriptTargetOrder(fix.caster, G_OrderId("breathoffrost"), fix.foe));
    bfr_run_to(3200);
    T_FEQ(fix.foe->health.value, 420 - 45 - 2 * 6, 0.01f); /* the cone and its hurts, no Frost Nova */
    bfr_end(&fix);
}
#endif
