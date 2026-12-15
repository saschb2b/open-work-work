#ifdef BZ_TESTS
#include "t_utils.h"

static edict_t *mana_drain_unit(uint32_t type, UnitBalance_t const *balance, float mana) {
    edict_t *unit = alloc_test_unit(type, 0.0f, 0.0f);
    unit->data.UnitBalance = balance;
    unit->health.value = unit->health.max_value = 420.0f;
    unit->mana.value = mana;
    unit->mana.max_value = balance->maxMana;
    return unit;
}

static void mana_drain_tick(edict_t *unit, uint32_t duration_ms) {
    FOR_LOOP(i, duration_ms / FRAMETIME) G_RunEntity(unit);
}

TEST(wc3_mana_drain, destroyer_drains_from_full_and_stops_at_zero) {
    static UnitBalance_t const balance = { .maxMana = 400, .manaRegen = -3.0f };
    reset_entities(); setup_test_world();
    edict_t *destroyer = mana_drain_unit(MAKEFOURCC('u','b','s','p'), &balance, 0.0f);

    mana_drain_tick(destroyer, 3000);
    T_FEQ(destroyer->mana.value, 0.0f, 0.001f);
    T_EQ(destroyer->s.stats[ENT_MANA], 0u);

    destroyer->mana.value = 4.5f;
    mana_drain_tick(destroyer, 1000);
    T_FEQ(destroyer->mana.value, 1.5f, 0.001f);
    mana_drain_tick(destroyer, 1000);
    T_FEQ(destroyer->mana.value, 0.0f, 0.001f);

    destroyer->mana.value = destroyer->mana.max_value;
    mana_drain_tick(destroyer, 1000);
    T_FEQ(destroyer->mana.value, 397.0f, 0.001f);

    destroyer->mana.value = 9.0f;
    G_SetUnitFlag(destroyer, UNIT_FLAG_SCRIPT_PAUSED, true);
    mana_drain_tick(destroyer, 2000);
    T_FEQ(destroyer->mana.value, 3.0f, 0.001f);
}

TEST(wc3_mana_drain, normal_and_paused_hero_regeneration_keep_their_rates) {
    static UnitBalance_t const balance = { .maxMana = 100, .manaRegen = 1.0f };
    static UnitBalance_t const hero_balance = { .baseMana = 100, .maxMana = 100, .manaRegen = 1.0f, .intelligence = 20 };
    reset_entities(); setup_test_world();
    edict_t *priest = mana_drain_unit(MAKEFOURCC('h','p','r','i'), &balance, 99.5f);
    edict_t *hero = mana_drain_unit(MAKEFOURCC('H','a','m','g'), &hero_balance, 50.0f);
    T_ASSERT(G_UnitIsHero(hero));
    hero->unit_state->hero.intel = 20;

    mana_drain_tick(priest, 1000);
    T_FEQ(priest->mana.value, 100.0f, 0.001f);
    mana_drain_tick(hero, 1000);
    T_FEQ(hero->mana.value, 52.0f, 0.001f);
    G_SetUnitFlag(hero, UNIT_FLAG_SCRIPT_PAUSED, true);
    mana_drain_tick(hero, 1000);
    T_FEQ(hero->mana.value, 52.0f, 0.001f);
}
#endif
