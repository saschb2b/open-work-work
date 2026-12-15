#ifdef BZ_TESTS

#include "t_utils.h"

static edict_t *hero_mana_pool_unit(uint32_t code, UnitBalance_t const *balance, uint32_t intelligence) {
    edict_t *unit = alloc_test_unit(code, 0.0f, 0.0f);
    unit->data.UnitBalance = balance;
    unit->health.value = 100.0f;
    unit->health.max_value = 500.0f;
    unit->mana.value = 10.0f;
    unit->mana.max_value = 300.0f;
    unit->unit_state->hero.intel = intelligence;
    return unit;
}

static void hero_mana_pool_second(edict_t *unit) {
    FOR_LOOP(i, 1000 / FRAMETIME) G_RunEntity(unit);
}

TEST(wc3_hero_mana_pool, base_regeneration_uses_authored_pool_even_with_scripted_capacity) {
    static UnitBalance_t const stock = { .intelligence = 19, .manaRegen = 0.01f };
    static UnitBalance_t const no_pool = { .strength = 14, .intelligence = 19, .manaRegen = 2.0f,
        .healthRegen = 0.25f, .healthRegenType = "always" };
    static UnitBalance_t const pool = { .strength = 14, .intelligence = 19, .baseMana = 300, .manaRegen = 2.0f };
    static UnitBalance_t const nonhero = { .manaRegen = 0.01f };
    uint32_t const archmage = MAKEFOURCC('H', 'a', 'm', 'g');

    reset_entities();
    setup_test_world();
    edict_t *normal = hero_mana_pool_unit(archmage, &stock, 19);
    edict_t *script_pool = hero_mana_pool_unit(archmage, &no_pool, 19);
    edict_t *authored_pool = hero_mana_pool_unit(archmage, &pool, 19);
    edict_t *priest = hero_mana_pool_unit(MAKEFOURCC('h', 'm', 'p', 'r'), &nonhero, 0);
    script_pool->unit_state->hero.str = 14;

    hero_mana_pool_second(normal);
    hero_mana_pool_second(script_pool);
    hero_mana_pool_second(authored_pool);
    hero_mana_pool_second(priest);
    T_FEQ(normal->mana.value, 10.95f, 0.001f);
    T_FEQ(script_pool->mana.value, 10.95f, 0.001f);
    T_FEQ(authored_pool->mana.value, 12.95f, 0.001f);
    T_FEQ(priest->mana.value, 10.01f, 0.001f);
    T_FEQ(script_pool->health.value, 100.95f, 0.001f);

    script_pool->unit_state->hero.intel = authored_pool->unit_state->hero.intel = 0;
    hero_mana_pool_second(script_pool);
    hero_mana_pool_second(authored_pool);
    T_FEQ(script_pool->mana.value, 10.95f, 0.001f);
    T_FEQ(authored_pool->mana.value, 14.95f, 0.001f);
    script_pool->unit_state->hero.intel = authored_pool->unit_state->hero.intel = 19;
    hero_mana_pool_second(script_pool);
    hero_mana_pool_second(authored_pool);
    T_FEQ(script_pool->mana.value, 11.90f, 0.001f);
    T_FEQ(authored_pool->mana.value, 17.90f, 0.001f);
}

#endif
