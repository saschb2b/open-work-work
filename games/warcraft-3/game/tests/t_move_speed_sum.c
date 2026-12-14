#ifdef BZ_TESTS
/* How movement speed modifiers combine. 1.29.2 adds their percentages into one factor (#1713,
 * tools/parity/probes/unit-buff-stacking.j on (4)LostTemple.w3m, a Footman of 270): Bloodlust 337, Bloodlust and Slow
 * 175 (walking about 157 a second), Bloodlust and level 1 Endurance Aura 364. The engine multiplied them one after
 * the other: 270 * 1.25 * 0.4 = 135, held at the minimum of 150, and 270 * 1.25 * 1.1 = 371. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Retail's Slow (DataA 0.6), Bloodlust (DataA attack 0.4, DataB movement 0.25) and level 1 Endurance Aura (0.1). */
static char const sum_abilities[] =
    "ID;PWXL;N;EBB;Y4;X6\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Area1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"levels\"\n"
    "C;Y2;X1;K\"Aslo\"\nC;Y2;X2;K\"Aslo\"\nC;Y2;X4;K0.6\nC;Y2;X6;K1\n"
    "C;Y3;X1;K\"Ablo\"\nC;Y3;X2;K\"Ablo\"\nC;Y3;X4;K0.4\nC;Y3;X5;K0.25\nC;Y3;X6;K1\n"
    "C;Y4;X1;K\"AOr2\"\nC;Y4;X2;K\"AOae\"\nC;Y4;X3;K900\nC;Y4;X4;K0.1\nC;Y4;X6;K1\nE\n";

static edict_t *sum_unit(UnitBalance_t const *row, float x) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);

    unit->data.UnitBalance = row;
    unit->s.player = 0;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 500;
    return unit;
}

/* The speed the unit walks at: unit_movedistance is its step per frame. */
static float sum_speed(edict_t *unit) { return unit_movedistance(unit) * (float)FRAMETIME / 10.0f; }

TEST(wc3_move_speed_sum, buffs_and_slows_add_their_percentages) {
    static UnitBalance_t const footman = { .speed = 270.0f };
    static UnitAbilities_t const endurance = { .abilList = "AOr2" };
    slkTestData_t *rows, *old;
    edict_t *lust, *slowed, *aura, *chieftain;

    reset_entities();
    setup_test_world();
    rows = parse_slk_string(sum_abilities);
    old = G_SetSLKRows("AbilityData", rows);
    game.constants.minUnitSpeed = 150.0f;
    game.constants.maxUnitSpeed = 400.0f;
    lust = sum_unit(&footman, 0);
    slowed = sum_unit(&footman, 3000);
    aura = sum_unit(&footman, 6000);
    chieftain = sum_unit(&footman, 6100);
    chieftain->data.UnitAbilities = &endurance;
    T_NOT_NULL(S_SpellApplyTimedStatus(lust, "Bblo", 1, 60.0f));
    T_NOT_NULL(S_SpellApplyTimedStatus(slowed, "Bblo", 1, 60.0f));
    T_ASSERT(unit_addstatus(slowed, "Bslo", 1));
    T_NOT_NULL(S_SpellApplyTimedStatus(aura, "Bblo", 1, 60.0f));
    T_FEQ(S_EnduranceMoveBonus(aura), 0.1f, 0.001f);
    T_FEQ(S_EnduranceMoveBonus(lust), 0.0f, 0.001f);
    T_FEQ(sum_speed(lust), 337.5f, 0.01f);   /* 270 * 1.25 */
    T_FEQ(sum_speed(slowed), 175.5f, 0.01f); /* 270 * (1 + 0.25 - 0.6); the product 135 was held at 150 */
    T_FEQ(sum_speed(aura), 364.5f, 0.01f);   /* 270 * (1 + 0.25 + 0.1); the product was 371.25 */
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
