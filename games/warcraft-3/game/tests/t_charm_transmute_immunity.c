#ifdef BZ_TESTS

#include "t_utils.h"

static char const ultimate_target_rows[] =
    "ID;PWXL;N;EBB;Y4;X10\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs\"\n"
    "C;Y1;X5;K\"Cost1\"\nC;Y1;X6;K\"Cool1\"\nC;Y1;X7;K\"Rng1\"\n"
    "C;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataC1\"\nC;Y1;X10;K\"DataD1\"\n"
    "C;Y2;X1;K\"ANch\"\nC;Y2;X2;K\"ANch\"\nC;Y2;X3;K1\n"
    "C;Y2;X4;K\"air,ground,enemy,neutral,nonhero,organic\"\nC;Y2;X5;K150\nC;Y2;X6;K45\n"
    "C;Y2;X7;K650\nC;Y2;X8;K5\n"
    "C;Y3;X1;K\"ANtm\"\nC;Y3;X2;K\"ANtm\"\nC;Y3;X3;K1\n"
    "C;Y3;X4;K\"air,ground,enemy,neutral,nonhero\"\nC;Y3;X5;K150\nC;Y3;X6;K45\n"
    "C;Y3;X7;K650\nC;Y3;X8;K0.8\nC;Y3;X9;K5\nC;Y3;X10;K1\n"
    "C;Y4;X1;K\"ACch\"\nC;Y4;X2;K\"ACch\"\nC;Y4;X3;K1\n"
    "C;Y4;X4;K\"air,ground,enemy,neutral,nonhero,organic\"\nC;Y4;X7;K650\nC;Y4;X8;K5\nE\n";

static UnitBalance_t const ultimate_target_balance = { .maxHealth = 500, .level = 2, .goldCost = 125 };
static UnitAbilities_t const ultimate_target_immunity = { .abilList = "ACmi" };
static UnitAbilities_t const ultimate_target_resistant = { .abilList = "ACmi,ACsk" };

static edict_t *ultimate_target_unit(uint32_t code, float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(code, x, 0);
    unit->s.player = player;
    unit->targtype = TARG_GROUND;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 500;
    unit->data.UnitBalance = (UnitBalance_t *)&ultimate_target_balance;
    unit->stand = unit_stand;
    unit->die = unit_die;
    return unit;
}

TEST(wc3_charm_transmute_immunity, stock_ultimates_reach_ordinary_and_immune_targets) {
    uint32_t const charm = MAKEFOURCC('A', 'N', 'c', 'h'), transmute = MAKEFOURCC('A', 'N', 't', 'm');
    uint32_t const creep_charm = MAKEFOURCC('A', 'C', 'c', 'h');
    uint32_t const footman = MAKEFOURCC('h', 'f', 'o', 'o');
    uint32_t const spells[] = { charm, transmute };

    FOR_LOOP(i, 2) FOR_LOOP(immune, 2) {
        reset_entities();
        setup_test_world();
        level.time = 1000;
        FOR_LOOP(player, 2) ((mapInfo_t *)level.mapinfo)->players[player].playerType = kPlayerTypeHuman;
        slkTestData_t *rows = parse_slk_string(ultimate_target_rows);
        slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
        uint32_t const spell = spells[i];
        edict_t *caster = ultimate_target_unit(MAKEFOURCC('N', 'b', 'r', 'n'), 0, 0);
        edict_t *target = ultimate_target_unit(footman, 100, 1);
        edict_t *resistant = ultimate_target_unit(footman, 150, 1);
        caster->unit_state->ranks[0] = MAKE(heroability_t, .code = spell, .level = 1);
        caster->unit_state->ranks[1] = MAKE(heroability_t, .code = creep_charm, .level = 1);
        caster->mana.value = caster->mana.max_value = 200.0f;
        if (immune) target->data.UnitAbilities = &ultimate_target_immunity;
        resistant->data.UnitAbilities = &ultimate_target_resistant;

        T_ASSERT(S_UnitSpellImmune(target) == (bool)immune);
        T_ASSERT(S_UnitIsResistant(resistant));
        T_ASSERT(!S_CastUnitTargetSpell(caster, spell, resistant));
        if (immune) T_ASSERT(!S_CastUnitTargetSpell(caster, creep_charm, target));
        T_FEQ(caster->mana.value, 200.0f, 0.001f);
        T_FEQ(S_SpellCooldownRemaining(caster, spell), 0.0f, 0.001f);
        T_ASSERT(S_CastUnitTargetSpell(caster, spell, target));
        T_FEQ(caster->mana.value, 50.0f, 0.001f);
        T_FEQ(S_SpellCooldownRemaining(caster, spell), 45.0f, 0.001f);
        T_EQ(target->s.player, spell == charm ? 0u : 1u);
        T_ASSERT(M_IsDead(target) == (spell == transmute));
        G_SetSLKRows("AbilityData", old);
        free_slk_rows(rows);
    }
}

#endif
