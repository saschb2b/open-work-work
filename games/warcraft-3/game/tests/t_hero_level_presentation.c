#ifdef BZ_TESTS
#include "t_utils.h"

/* A map can provide its own AHer caster art. Use a generated model so the transition can be checked without retail. */
static void hlp_check_level_change(cstring_t script, bool show) {
    static char const art[] = "[AHer]\nCasterart=TestUI\\Models\\anim_pulse.mdx\n";
    uint32_t effects = 0;
    bool ran;

    T_ASSERT(G_TestPushAbilityConfig(art));
    ran = run_test_jass(script);
    G_TestPopAbilityConfig();
    T_ASSERT(ran);

    FILTER_EDICTS(effect, effect->unit_flags & UNIT_FLAG_SPECIAL_EFFECT) {
        edict_t const *hero = effect->goalentity;
        T_NOT_NULL(hero);
        T_EQ(hero->class_id, MAKEFOURCC('H', 'p', 'a', 'l'));
        T_ASSERT(effect->s.model && effect->animation && effect->movetype == MOVETYPE_LINK);
        effects++;
    }
    T_EQ(effects, show ? 1u : 0u);
}

#define HLP_BEGIN "function main takes nothing returns nothing\n" \
                  "local unit h = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 270.0)\n"
#define HLP_END "endfunction\n"

TEST(wc3_hero_level_presentation, set_hero_level_plays_the_authored_effect) {
    hlp_check_level_change(HLP_BEGIN
        "call SetHeroLevel(h, 2, true)\n"
        "call BJassAssert(GetHeroLevel(h) == 2, \"level did not change\")\n"
        "call SetHeroLevel(h, 2, true)\n" HLP_END, true);
}

TEST(wc3_hero_level_presentation, add_hero_xp_plays_the_authored_effect) {
    hlp_check_level_change(HLP_BEGIN
        "call SetHeroLevel(h, 2, false)\n"
        "call AddHeroXP(h, 1, true)\n"
        "call AddHeroXP(h, 400, true)\n"
        "call BJassAssert(GetHeroLevel(h) == 3, \"XP did not raise level\")\n" HLP_END, true);
}

TEST(wc3_hero_level_presentation, false_suppresses_the_effect_for_both_natives) {
    hlp_check_level_change(HLP_BEGIN
        "call SetHeroLevel(h, 2, false)\n"
        "call AddHeroXP(h, 400, false)\n"
        "call BJassAssert(GetHeroLevel(h) == 3, \"silent XP did not raise level\")\n" HLP_END, false);
}

TEST(wc3_hero_level_presentation, set_hero_xp_and_the_blizzard_wrapper_honor_the_flag) {
    hlp_check_level_change(HLP_BEGIN
        "call SetHeroXP(h, 200, false)\n"
        "call SetHeroLevelBJ(h, 3, true)\n"
        "call SetHeroLevelBJ(h, 2, true)\n"
        "call SetHeroXP(h, 400, true)\n"
        "call BJassAssert(GetHeroLevel(h) == 2, \"wrong level after XP and level changes\")\n" HLP_END, true);
}

TEST(wc3_hero_level_presentation, temporary_effect_shows_initial_frame_then_advances_and_expires) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    edict_t *effect = G_SpawnModelEffect("TestUI\\Models\\anim_oneshot.mdx", &(vec2_t){32, 32}, NULL, NULL, true);
    T_NOT_NULL(effect);
    T_NOT_NULL(effect->animation);
    uint32_t const start = effect->animation->interval[0], end = effect->animation->interval[1];

    G_RunEntities();
    T_EQ(effect->s.frame, start);
    for (uint32_t frame = start + FRAMETIME; frame < end; frame += FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntities();
        T_ASSERT(effect->inuse);
        T_EQ(effect->s.frame, frame);
    }
    level.time += FRAMETIME;
    G_RunEntities();
    T_ASSERT(!effect->inuse);
}

#endif
