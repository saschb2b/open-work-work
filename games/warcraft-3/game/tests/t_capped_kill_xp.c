#ifdef BZ_TESTS

#include "t_utils.h"
#include "units/hero_level.h"

static UnitBalance_t const capped_kill_xp_hero_balance = { .strength = 14 };

static edict_t *capped_kill_xp_unit(uint32_t code, float x, uint32_t player,
                                    UnitBalance_t const *balance) {
    edict_t *unit = alloc_test_unit(code, x, 0.0f);
    unit->data.UnitBalance = balance;
    unit->svflags |= SVF_MONSTER;
    unit->s.player = player;
    unit->health.value = unit->health.max_value = 500.0f;
    if (G_UnitIsHero(unit)) unit->unit_state->hero.level = 1;
    return unit;
}

TEST(wc3_capped_kill_xp, melee_level_ten_gets_no_xp_from_any_measured_victim) {
    static UnitBalance_t const normal_balance[] = { { .level = 1 }, { .level = 2 }, { .level = 4 } };
    static uint32_t const victim_codes[] = {
        MAKEFOURCC('h','p','e','a'), MAKEFOURCC('h','f','o','o'), MAKEFOURCC('h','k','n','i'),
    };
    static uint32_t const hero_levels[] = { 1, 5, 10 };
    reset_entities();
    setup_test_world();
    void *old_misc = game.config.misc.source;
    game.config.misc.source = NULL;
    edict_t *paladin = capped_kill_xp_unit(MAKEFOURCC('H','p','a','l'), 0.0f, 0,
                                        &capped_kill_xp_hero_balance);
    G_HeroSetLevel(paladin, 10);
    T_EQ(paladin->unit_state->hero.level, 10u);
    T_EQ(paladin->unit_state->hero.xp, 5400u);

    FOR_LOOP(i, 3) {
        edict_t *victim = capped_kill_xp_unit(victim_codes[i], 100.0f, 1, &normal_balance[i]);
        G_GrantKillXP(victim, paladin);
        T_EQ(paladin->unit_state->hero.xp, 5400u);
    }
    edict_t *archmage = capped_kill_xp_unit(MAKEFOURCC('H','a','m','g'), 100.0f, 1,
                                          &capped_kill_xp_hero_balance);
    FOR_LOOP(i, 3) {
        G_HeroSetLevel(archmage, hero_levels[i]);
        G_GrantKillXP(archmage, paladin);
        T_EQ(paladin->unit_state->hero.xp, 5400u);
    }
    game.config.misc.source = old_misc;
}

static void capped_kill_xp_shared(char const *settings, uint32_t lower_award) {
    static UnitBalance_t const footman_balance = { .level = 2 };
    stbIniCache_t misc = { 0 };
    reset_entities();
    setup_test_world();
    T_ASSERT(Stb_IniCacheLoadBuffer(&misc, settings));
    void *old_misc = game.config.misc.source;
    game.config.misc.source = misc.source;
    edict_t *low = capped_kill_xp_unit(MAKEFOURCC('H','a','m','g'), 0.0f, 0, &capped_kill_xp_hero_balance);
    edict_t *max = capped_kill_xp_unit(MAKEFOURCC('H','p','a','l'), 50.0f, 0, &capped_kill_xp_hero_balance);
    edict_t *victim = capped_kill_xp_unit(MAKEFOURCC('h','f','o','o'), 100.0f, 1, &footman_balance);
    G_HeroSetLevel(max, 4);
    G_GrantKillXP(victim, low);
    T_EQ(max->unit_state->hero.xp, 900u);
    T_EQ(low->unit_state->hero.xp, lower_award);

    G_HeroSetXPWithPresentation(low, 890, false);
    T_EQ(low->unit_state->hero.level, 3u);
    G_GrantKillXP(victim, low);
    T_EQ(low->unit_state->hero.level, 4u);
    T_EQ(low->unit_state->hero.xp, 900u);
    G_GrantKillXP(victim, low);
    T_EQ(low->unit_state->hero.xp, 900u);

    game.config.misc.source = old_misc;
    Stb_IniCacheFree(&misc);
}

TEST(wc3_capped_kill_xp, configured_cap_stops_kill_awards_and_preserves_sharing) {
    capped_kill_xp_shared("[Misc]\nMaxHeroLevel=4\nMaxLevelHeroesDrainExp=1\nGrantNormalXP=25,40\n", 20);
    capped_kill_xp_shared("[Misc]\nMaxHeroLevel=4\nMaxLevelHeroesDrainExp=0\nGrantNormalXP=25,40\n", 40);
}

TEST(wc3_capped_kill_xp, kill_does_not_change_xp_set_by_scripts_above_the_cap) {
    static UnitBalance_t const footman_balance = { .level = 2 };
    reset_entities();
    setup_test_world();
    void *old_misc = game.config.misc.source;
    game.config.misc.source = NULL;
    edict_t *hero = capped_kill_xp_unit(MAKEFOURCC('H','p','a','l'), 0.0f, 0, &capped_kill_xp_hero_balance);
    edict_t *victim = capped_kill_xp_unit(MAKEFOURCC('h','f','o','o'), 100.0f, 1, &footman_balance);
    G_HeroSetXPWithPresentation(hero, 5500, false);
    T_EQ(hero->unit_state->hero.level, 10u);
    T_EQ(hero->unit_state->hero.xp, 5500u);
    G_GrantKillXP(victim, hero);
    T_EQ(hero->unit_state->hero.xp, 5500u);
    game.config.misc.source = old_misc;
}

#endif
