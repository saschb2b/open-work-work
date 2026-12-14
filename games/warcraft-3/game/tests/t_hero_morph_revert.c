#ifdef BZ_TESTS

/* A timed Hero morph takes hold at the end of its Dur and ends with a free EFFECT (issue #1830). Retail 1.29.2
 * (tools/parity/probes/hero-morphs.j, level 10 Heroes ordered at 1 s, read every 0.1 s): Metamorphosis' form and buff
 * came 1.5 s (Dur) after the effect; 60 s (HeroDur) later EVENT_PLAYER_UNIT_SPELL_EFFECT fired again for AEme with mana
 * and cooldown untouched, the buff went at once and the Demon Hunter turned back 1.5 s after that. Chemical Rage the
 * same with 0.35 and 15 s. The engine turned the Hero at the effect and back with no EFFECT, buff and type at once. */

#include "t_utils.h"

#define HMR_START 1000u // milliseconds; level.time of the order

static char const hmr_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"UnitID1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"DataE1\"\n"
    "C;X1;Y2;K\"AEme\"\nC;X2;K\"AEme\"\nC;X3;K1\nC;X4;K150\nC;X5;K180\nC;X6;K1.5\nC;X7;K60\nC;X8;K\"Edem\"\n"
    "C;X9;K\"Edmm\"\nC;X10;K\"BEme\"\nC;X11;K500\n"
    "C;X1;Y3;K\"ANcr\"\nC;X2;K\"ANcr\"\nC;X3;K1\nC;X4;K25\nC;X5;K30\nC;X6;K0.35\nC;X7;K15\nC;X8;K\"Nalc\"\n"
    "C;X9;K\"Nalm\"\nC;X10;K\"BNcr\"\nC;X11;K0.5\nE\n";
static char const hmr_unit_ui[] =
    "ID;PWXL;N;EBB;Y5;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"Edem\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"Edmm\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y4;X1;K\"Nalc\"\nC;Y4;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y5;X1;K\"Nalm\"\nC;Y5;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
static char const hmr_unit_balance[] =
    "ID;PWXL;N;EBB;Y5;X2\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\n"
    "C;Y2;X1;K\"Edem\"\nC;Y2;X2;K700\nC;Y3;X1;K\"Edmm\"\nC;Y3;X2;K700\n"
    "C;Y4;X1;K\"Nalc\"\nC;Y4;X2;K700\nC;Y5;X1;K\"Nalm\"\nC;Y5;X2;K700\nE\n";
static char const hmr_profile[] = "[AEme]\nOrder=metamorphosis\n[ANcr]\nOrder=chemicalrage\n";
#define HMR_TABLES 3 // the SLK tables a Hero morph reads
static char const *const hmr_tables[HMR_TABLES] = { "AbilityData", "UnitUI", "UnitBalance" };

/* One timed Hero morph: its Hero, ability, order, buff, Dur and HeroDur in frames. */
typedef struct { uint32_t unit, code, buff; cstring_t order; uint32_t dur, herodur; } hmrCase_t;
typedef struct { slkTestData_t *rows[HMR_TABLES], *old[HMR_TABLES]; } hmrFix_t;

static void hmr_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

/* The EFFECTs `caster` fired for `code` since queue index `from`. */
static uint32_t hmr_effects(edict_t const *caster, uint32_t code, uint32_t from) {
    uint32_t n = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        n += evt->edict == caster && evt->type == EVENT_PLAYER_UNIT_SPELL_EFFECT && evt->value == (int32_t)code;
    }
    return n;
}

static edict_t *hmr_begin(hmrFix_t *fix, hmrCase_t const *c) {
    char const *const texts[HMR_TABLES] = { hmr_abilities, hmr_unit_ui, hmr_unit_balance };
    edict_t *hero;

    reset_entities(); setup_test_world(); level.time = HMR_START;
    FOR_LOOP(i, HMR_TABLES) fix->rows[i] = parse_slk_string(texts[i]), fix->old[i] = G_SetSLKRows(hmr_tables[i], fix->rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(hmr_profile));
    hero = alloc_test_unit(c->unit, 0, 0);
    hero->spawn_time = G_Time(); hero->svflags |= SVF_MONSTER; hero->s.player = 0; hero->targtype = TARG_GROUND;
    hero->stand = unit_stand; hero->die = unit_die; unit_stand(hero);
    hero->health.value = hero->health.max_value = 700;
    hero->mana.value = hero->mana.max_value = 500;
    hero->unit_state->ranks[0] = MAKE(heroability_t, .code = c->code, .level = 1);
    return hero;
}

static void hmr_end(hmrFix_t *fix) {
    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, HMR_TABLES) G_SetSLKRows(hmr_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

/* With `save`, the game is saved between the way back's EFFECT and the turn back, played on past the turn back and
 * loaded: the second step's time (morph_end's freetime, save version 250) must come back with it. */
static void hmr_morph(hmrCase_t const *c, bool save) {
    cstring_t const path = Test_TempPath("hmr-save.bin");
    hmrFix_t fix;
    edict_t *hero = hmr_begin(&fix, c);
    uint32_t const from = level.events.write, form = S_SpellUnitId(c->code, 1);
    float mana;

    T_ASSERT(unit_issueimmediateorder(hero, c->order));
    T_EQ(hmr_effects(hero, c->code, from), 1u);
    T_EQ(hero->class_id, c->unit); /* the Hero keeps its type through the Dur */
    T_ASSERT(!S_UnitHasStatus(hero, c->buff));
    hmr_run(c->dur - 1);
    T_EQ(hero->class_id, c->unit);
    hmr_run(1);
    T_EQ(hero->class_id, form); /* the form and its buff at the Dur's end */
    T_ASSERT(S_UnitHasStatus(hero, c->buff));
    hmr_run(c->herodur - 1);
    T_ASSERT(S_UnitHasStatus(hero, c->buff));
    T_EQ(hmr_effects(hero, c->code, from), 1u);
    mana = hero->mana.value;
    hmr_run(1);
    T_EQ(hmr_effects(hero, c->code, from), 2u); /* HeroDur after the form: the free EFFECT of the way back */
    T_ASSERT(!S_UnitHasStatus(hero, c->buff));
    T_ASSERT(hero->mana.value >= mana); /* nothing paid */
    T_EQ(hero->class_id, form);
    if (save) {
        T_ASSERT(WriteGame(path));
        hmr_run(c->dur);
        T_EQ(hero->class_id, c->unit);
        T_ASSERT(ReadGame(path));
        remove(path);
        T_EQ(hero->class_id, form);
    }
    hmr_run(c->dur - 1);
    T_EQ(hero->class_id, form);
    hmr_run(1);
    T_EQ(hero->class_id, c->unit); /* back a Dur later */
    T_EQ(hmr_effects(hero, c->code, from), 2u);
    hmr_end(&fix);
}

TEST(wc3_hero_morph_revert, metamorphosis_takes_hold_after_its_dur_and_ends_with_an_effect) {
    hmr_morph(&(hmrCase_t){ MAKEFOURCC('E','d','e','m'), MAKEFOURCC('A','E','m','e'), MAKEFOURCC('B','E','m','e'),
                            "metamorphosis", 15, 600 }, false);
}

TEST(wc3_hero_morph_revert, metamorphosis_turns_back_a_dur_after_its_effect_through_a_save) {
    hmr_morph(&(hmrCase_t){ MAKEFOURCC('E','d','e','m'), MAKEFOURCC('A','E','m','e'), MAKEFOURCC('B','E','m','e'),
                            "metamorphosis", 15, 600 }, true);
}

TEST(wc3_hero_morph_revert, chemical_rage_takes_hold_after_its_dur_and_ends_with_an_effect) {
    /* Dur 0.35 s: the hold ends on the fourth frame (spell_hold_end runs at or after it). */
    hmr_morph(&(hmrCase_t){ MAKEFOURCC('N','a','l','c'), MAKEFOURCC('A','N','c','r'), MAKEFOURCC('B','N','c','r'),
                            "chemicalrage", 4, 150 }, false);
}

#endif
