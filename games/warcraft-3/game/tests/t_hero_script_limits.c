#ifdef BZ_TESTS
#include "t_utils.h"

static void hsl_cap(cstring_t settings) {
    stbIniCache_t misc = { 0 };
    reset_entities();
    setup_test_world();
    void *old = game.config.misc.source;
    T_ASSERT(Stb_IniCacheLoadBuffer(&misc, settings));
    game.config.misc.source = misc.source;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local unit h = CreateUnit(Player(0), 'Hpal', 0, 0, 0)\n"
        "  call SetHeroXP(h, 210, false)\n"
        "  call BJassAssert(GetHeroXP(h) == 210, \"below cap\")\n"
        "  call SetHeroLevel(h, 4, false)\n"
        "  call BJassAssert(GetHeroXP(h) == 900, \"initial cap\")\n"
        "  call SetHeroXP(h, 950, false)\n"
        "  call BJassAssert(GetHeroXP(h) == 900 and GetHeroLevel(h) == 4, \"above cap\")\n"
        "endfunction\n"));
    game.config.misc.source = old;
    Stb_IniCacheFree(&misc);
}

TEST(wc3_script_hero, script_xp_respects_map_cap) {
    hsl_cap("[Misc]\nMaxHeroLevel=4\nMaxLevelHeroesDrainExp=0\n");
    hsl_cap("[Misc]\nMaxHeroLevel=4\nMaxLevelHeroesDrainExp=1\n");
}

TEST(wc3_script_hero, script_revive_finish_precedes_return_once) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n unit hero\n integer count = 0\nendglobals\n"
        "function finished takes nothing returns nothing\n"
        "  call BJassAssert(GetRevivingUnit() == hero, \"wrong handle\")\n"
        "  call BJassAssert(GetWidgetLife(hero) > 0, \"still dead\")\n"
        "  set count = count + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  set hero = CreateUnit(Player(0), 'Hpal', 0, 0, 0)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), ConvertPlayerUnitEvent(46), null)\n"
        "  call TriggerAddAction(t, function finished)\n"
        "  call KillUnit(hero)\n"
        "  call BJassAssert(ReviveHero(hero, 64, 64, false), \"revive failed\")\n"
        "  call BJassAssert(count == 1, \"missing synchronous finish\")\n"
        "  call BJassAssert(not ReviveHero(hero, 64, 64, false), \"repeated revive\")\n"
        "  call BJassAssert(count == 1, \"repeated finish\")\n"
        "  call KillUnit(hero)\n"
        "  call BJassAssert(ReviveHeroLoc(hero, Location(32, 32), false), \"location revive failed\")\n"
        "  call BJassAssert(count == 2, \"location finish\")\n"
        "endfunction\n"));
}
#endif
