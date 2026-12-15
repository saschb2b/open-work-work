#ifdef BZ_TESTS

#include "t_utils.h"

static char const cleave_type_rows[] =
    "ID;PWXL;N;EBB;Y2;X8\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
    "C;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataA2\"\nC;Y1;X5;K\"DataA3\"\n"
    "C;Y1;X6;K\"Area1\"\nC;Y1;X7;K\"Area2\"\nC;Y1;X8;K\"Area3\"\n"
    "C;Y2;X1;K\"ANca\"\nC;Y2;X2;K\"ANca\"\nC;Y2;X3;K0.30\nC;Y2;X4;K0.55\nC;Y2;X5;K0.80\n"
    "C;Y2;X6;K200\nC;Y2;X7;K200\nC;Y2;X8;K200\nE\n";

static UnitAbilities_t const cleave_type_magic_immune = { .abilList = "ACmi" };

static edict_t *cleave_type_unit(uint32_t code, float x, float y, uint32_t player, uint32_t defense, float armor) {
    edict_t *unit = alloc_test_unit(code, x, y);
    unit->s.player = player;
    unit->targtype = TARG_GROUND;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 500.0f;
    unit->unit_state->defense_type = defense;
    unit->unit_state->armor_value = armor;
    return unit;
}

TEST(wc3_cleave_defense_type, hero_cleave_halves_against_fortified_independent_of_armor) {
    uint32_t const footman = MAKEFOURCC('h', 'f', 'o', 'o');
    uint32_t const siege_engine = MAKEFOURCC('h', 'm', 't', 't');
    uint32_t const large = 2, fortified = 3, hero = 5; /* Attack table defense columns. */
    float const shares[] = { 30.0f, 55.0f, 80.0f };

    FOR_LOOP(i, 3) {
        reset_entities();
        setup_test_world();
        memset(level.alliances, 0, sizeof(level.alliances));
        FOR_LOOP(player, 2) ((mapInfo_t *)level.mapinfo)->players[player].playerType = kPlayerTypeHuman;
        slkTestData_t *rows = parse_slk_string(cleave_type_rows);
        slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
        edict_t *pit = cleave_type_unit(MAKEFOURCC('N', 'p', 'l', 'h'), 0, 0, 0, hero, 0);
        edict_t *primary = cleave_type_unit(footman, 120, 0, 1, large, 0);
        edict_t *engine_zero = cleave_type_unit(siege_engine, 200, -80, 1, fortified, 0);
        edict_t *engine_armor = cleave_type_unit(siege_engine, 200, 80, 1, fortified, 10);
        edict_t *mage = cleave_type_unit(MAKEFOURCC('H', 'a', 'm', 'g'), 280, 0, 1, hero, 0);
        edict_t *immune = cleave_type_unit(footman, 240, -100, 1, large, 10);
        edict_t *outside = cleave_type_unit(footman, 200, 350, 1, large, 0);
        pit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_HERO, .weapon = WPN_NORMAL, .range = 100.0f,
                                        .targetsAllowed = G_TargetFlagForType(TARG_GROUND));
        pit->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
        pit->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A', 'N', 'c', 'a'), .level = i + 1);
        immune->data.UnitAbilities = &cleave_type_magic_immune;

        S_ResolveAttackHit(pit, primary, 100.0f);
        T_FEQ(primary->health.value, 400.0f, 0.001f);
        T_FEQ(engine_zero->health.value, 500.0f - shares[i] * 0.5f, 0.001f);
        T_FEQ(engine_armor->health.value, engine_zero->health.value, 0.001f);
        T_FEQ(mage->health.value, 500.0f - shares[i], 0.001f);
        T_FEQ(immune->health.value, 500.0f - shares[i], 0.001f);
        T_FEQ(outside->health.value, 500.0f, 0.001f);
        G_SetSLKRows("AbilityData", old);
        free_slk_rows(rows);
    }
}

#endif
