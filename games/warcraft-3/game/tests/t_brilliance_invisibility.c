#ifdef BZ_TESTS
#include "t_utils.h"
#include "t_aura_clock.h"

#define BIN_AURA MAKEFOURCC('A', 'I', 'b', 'a')
#define BIN_POTION MAKEFOURCC('A', 'I', 'v', '1')
#define BIN_BUFF MAKEFOURCC('B', 'H', 'a', 'b')

/* Item Brilliance uses a flat value. Non-stock strength checks that the aura still reads its own row. */
static char const bin_rows[] =
    "ID;PWXL;N;E\nB;X8;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Area1\"\n"
    "C;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\nC;X7;K\"BuffID1\"\nC;X8;K\"targs1\"\n"
    "C;X1;Y2;K\"AIba\"\nC;X2;K\"AHab\"\nC;X3;K1\nC;X4;K800\nC;X5;K0.625\nC;X6;K0\n"
    "C;X7;K\"BHab\"\nC;X8;K\"air,ground,friend,self\"\n"
    "C;X1;Y3;K\"AIv1\"\nC;X2;K\"AIvi\"\nC;X3;K1\nC;X7;K\"Binv\"\n"
    "C;X1;Y4;K\"AHad\"\nC;X2;K\"AHad\"\nC;X3;K1\nC;X4;K800\nC;X5;K3\nC;X6;K0\n"
    "C;X7;K\"BHad\"\nC;X8;K\"ground,friend,self\"\nE\n";

static edict_t *bin_hero(float x, float y) {
    edict_t *hero = alloc_test_unit(MAKEFOURCC('H', 'p', 'a', 'l'), x, y);
    hero->s.player = 0;
    hero->svflags |= SVF_MONSTER;
    hero->targtype = TARG_GROUND;
    hero->mana.max_value = 200.0f;
    hero->mana.value = 0.0f;
    hero->unit_state->hero.intel = 17;
    return hero;
}

static heroabilitystatus_t *bin_drink(edict_t *hero) {
    heroabilitystatus_t *status = S_SpellApplyTimedStatus(hero, "Binv", 1, 120.0f);
    T_NOT_NULL(status);
    if (status) status->data = BIN_POTION;
    hero->s.renderfx |= RF_HIDDEN;
    T_ASSERT(S_UnitIsInvisibleToPlayer(hero, 1));
    return status;
}

TEST(wc3_brilliance_invisibility, in_range_recipients_gain_equal_mana_with_or_without_a_potion) {
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(bin_rows), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *source = bin_hero(0, 0), *plain = bin_hero(3000, 0);
    edict_t *units[] = {
        bin_hero(680, 0), bin_hero(0, 680), bin_hero(1400, 0), bin_hero(0, 1400),
        bin_hero(plain->s.origin2.x - 680, 0), bin_hero(plain->s.origin2.x + 680, 0)
    };
    T_ASSERT(G_ActorAddSkill(source, BIN_AURA));
    FOR_LOOP(i, 3) bin_drink(units[i * 2 + 1]);
    auras_begin();
    FOR_LOOP(i, 1000 / FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    float const base = units[4]->mana.value;
    T_ASSERT(base > 0.0f);
    FOR_LOOP(i, 6) {
        T_FEQ(units[i]->mana.value, base + (i < 2 ? 0.625f : 0.0f), 0.001f);
        S_UpdateHeroAuraEffects(units[i]);
        T_EQ(S_UnitHasAuraBuff(units[i], BIN_BUFF), i < 2);
    }
    T_ASSERT(S_UnitIsInvisibleToPlayer(units[1], 1));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* Only Brilliance reached an invisible unit here; 1.29.2 helps it with every family (#3123, aura-ends.j). */
TEST(wc3_brilliance_invisibility, a_potion_keeps_every_aura) {
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(bin_rows), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *source = bin_hero(0, 0), *target = bin_hero(680, 0);
    T_ASSERT(G_ActorAddSkill(source, BIN_AURA));
    T_ASSERT(G_ActorAddSkill(source, MAKEFOURCC('A', 'H', 'a', 'd')));
    auras_begin();
    T_FEQ(S_DevotionArmorBonus(target), 3.0f, 0.001f);
    heroabilitystatus_t *status = bin_drink(target);
    FOR_LOOP(i, 3) {
        T_FEQ(S_BrillianceManaRegen(target), 0.625f, 0.001f);
        T_FEQ(S_DevotionArmorBonus(target), 3.0f, 0.001f);
        auras_end();
    }
    unit_removestatus(target, status, STATUS_REMOVE_SCRIPT);
    T_FEQ(S_DevotionArmorBonus(target), 3.0f, 0.001f);
    target->s.renderfx |= RF_HIDDEN; /* ShowUnit(false) without the potion status */
    T_FEQ(S_BrillianceManaRegen(target), 0.0f, 0.001f);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
