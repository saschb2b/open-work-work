#ifdef BZ_TESTS

/* A Hero morph keeps the Hero's own attributes and armor and adds only the ability's bonus (issue #1830). Retail
 * 1.29.2 (tools/parity/probes/hero-morphs.j, level 10 Demon Hunter with Metamorphosis at level 1): max life 1100 to
 * 1600 in the form (DataE 500) and 1100 again after it, armor 8.5 throughout though Edmm's row reads 26 STR and 20 AGI
 * to Edem's 19 and 22; after BlzSetUnitArmor(h, 0) and UnitRemoveAbility(h, 'Aatk') the armor stays 0 and the form
 * has its Attack, and keeps it after the turn back. The engine rebuilt the form from Edmm's row (1775 life, 7.9
 * armor, 7.9 for the trigger's 0 too) and the removed Attack stayed removed. */

#include "t_utils.h"

#define HMS_FORM_FRAMES 20     // frames; past Metamorphosis' Dur (1.5 s) under either morph timing
#define HMS_BACK_FRAMES 640    // frames; past HeroDur (60 s) and the turn back's Dur after the form

static char const hms_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y5;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Dur1\"\nC;X6;K\"HeroDur1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"UnitID1\"\nC;X9;K\"BuffID1\"\nC;X10;K\"DataE1\"\n"
    "C;X1;Y2;K\"AEme\"\nC;X2;K\"AEme\"\nC;X3;K1\nC;X4;K150\nC;X5;K1.5\nC;X6;K60\nC;X7;K\"Edem\"\nC;X8;K\"Edmm\"\n"
    "C;X9;K\"BEme\"\nC;X10;K500\n"
    "C;X1;Y3;K\"AEmb\"\nC;X2;K\"AEmb\"\nC;X3;K3\nC;X1;Y4;K\"AEim\"\nC;X2;K\"AEim\"\nC;X3;K3\n"
    "C;X1;Y5;K\"AEev\"\nC;X2;K\"AEev\"\nC;X3;K3\nE\n";
static char const hms_unit_ui[] =
    "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"Edem\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"Edmm\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
/* 1.29.2's UnitBalance rows for the Demon Hunter and its demon form. */
static char const hms_unit_balance[] =
    "ID;PWXL;N;E\nB;X10;Y3;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"HP\"\nC;X3;K\"def\"\nC;X4;K\"STR\"\nC;X5;K\"AGI\"\nC;X6;K\"INT\"\n"
    "C;X7;K\"STRplus\"\nC;X8;K\"AGIplus\"\nC;X9;K\"INTplus\"\nC;X10;K\"Primary\"\n"
    "C;X1;Y2;K\"Edem\"\nC;X2;K100\nC;X3;K0\nC;X4;K19\nC;X5;K22\nC;X6;K16\nC;X7;K2.4\nC;X8;K1.5\nC;X9;K2.1\nC;X10;K\"AGI\"\n"
    "C;X1;Y3;K\"Edmm\"\nC;X2;K100\nC;X3;K0\nC;X4;K26\nC;X5;K20\nC;X6;K16\nC;X7;K2.4\nC;X8;K1.5\nC;X9;K2.1\nC;X10;K\"AGI\"\n"
    "E\n";
static char const hms_unit_weapons[] =
    "ID;PWXL;N;EBB;Y3;X4\nC;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"dice1\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y2;X1;K\"Edem\"\nC;Y2;X2;K1\nC;Y2;X3;K1\nC;Y2;X4;K\"hero\"\n"
    "C;Y3;X1;K\"Edmm\"\nC;Y3;X2;K1\nC;Y3;X3;K1\nC;Y3;X4;K\"hero\"\nE\n";
static char const hms_profile[] = "[AEme]\nOrder=metamorphosis\n";
#define HMS_TABLES 4 // the SLK tables the morph reads
static char const *const hms_tables[HMS_TABLES] = { "AbilityData", "UnitUI", "UnitBalance", "UnitWeapons" };

typedef struct { slkTestData_t *rows[HMS_TABLES], *old[HMS_TABLES]; bool loaded; } hmsFix_t;

static void hms_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

/* A level 10 Demon Hunter of player 0 with Metamorphosis at level 1, under the stock Misc constants (25 life a
 * strength, 0.3 armor an agility less 2). */
static edict_t *hms_begin(hmsFix_t *fix) {
    char const *const texts[HMS_TABLES] = { hms_abilities, hms_unit_ui, hms_unit_balance, hms_unit_weapons };
    edict_t *hero;

    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, HMS_TABLES) fix->rows[i] = parse_slk_string(texts[i]), fix->old[i] = G_SetSLKRows(hms_tables[i], fix->rows[i]);
    fix->loaded = game.constants.combatConstantsLoaded;
    game.constants.combatConstantsLoaded = false;
    T_ASSERT(G_TestPushAbilityConfig(hms_profile));
    hero = alloc_test_unit(MAKEFOURCC('E','d','e','m'), 0, 0);
    hero->s.player = 0;
    G_BindEntityData(hero); /* the rows above, not alloc_test_unit's weaponless one */
    SP_SpawnUnit(hero);
    hero->spawn_time = G_Time(); hero->svflags |= SVF_MONSTER; hero->targtype = TARG_GROUND;
    hero->stand = unit_stand; hero->die = unit_die; unit_stand(hero);
    G_HeroSetLevel(hero, 10);
    hero->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','E','m','e'), .level = 1);
    hero->health.value = hero->health.max_value, hero->mana.value = hero->mana.max_value;
    T_EQ(hero->health.max_value, 1100.0f); /* 100 + 40 STR x 25 */
    T_FEQ(G_UnitArmorValue(hero), 8.5f, 0.01f); /* 35 AGI x 0.3 - 2 */
    return hero;
}

static void hms_end(hmsFix_t *fix) {
    G_TestPopAbilityConfig();
    reset_entities();
    game.constants.combatConstantsLoaded = fix->loaded;
    FOR_LOOP(i, HMS_TABLES) G_SetSLKRows(hms_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

TEST(wc3_hero_morph_stats, metamorphosis_keeps_the_heros_life_and_armor_and_adds_its_bonus) {
    hmsFix_t fix;
    edict_t *hero = hms_begin(&fix);

    T_ASSERT(unit_issueimmediateorder(hero, "metamorphosis"));
    hms_run(HMS_FORM_FRAMES);
    T_EQ(hero->class_id, MAKEFOURCC('E','d','m','m'));
    T_EQ(hero->unit_state->hero.str, 40u); /* the Hero's own strength, not Edmm's 26 + 21 */
    T_EQ(hero->health.max_value, 1600.0f); /* 1100 + DataE 500 */
    T_FEQ(G_UnitArmorValue(hero), 8.5f, 0.01f);
    hms_run(HMS_BACK_FRAMES);
    T_EQ(hero->class_id, MAKEFOURCC('E','d','e','m'));
    T_EQ(hero->health.max_value, 1100.0f);
    T_FEQ(G_UnitArmorValue(hero), 8.5f, 0.01f);
    hms_end(&fix);
}

TEST(wc3_hero_morph_stats, metamorphosis_keeps_a_trigger_armor_and_gives_attack_back) {
    hmsFix_t fix;
    edict_t *hero = hms_begin(&fix);

    hero->unit_state->armor_value = 0.0f; /* what BlzSetUnitArmor(h, 0) writes */
    T_ASSERT(G_ActorRemoveSkill(hero, BZ_AATK));
    T_ASSERT(unit_issueimmediateorder(hero, "metamorphosis"));
    hms_run(HMS_FORM_FRAMES);
    T_EQ(hero->class_id, MAKEFOURCC('E','d','m','m'));
    T_FEQ(G_UnitArmorValue(hero), 0.0f, 0.01f);
    T_EQ(hero->health.max_value, 1600.0f);
    T_ASSERT(G_ActorHasSkill(hero, "Aatk")); /* the form has its Attack */
    hms_run(HMS_BACK_FRAMES);
    T_EQ(hero->class_id, MAKEFOURCC('E','d','e','m'));
    T_FEQ(G_UnitArmorValue(hero), 0.0f, 0.01f);
    T_ASSERT(G_ActorHasSkill(hero, "Aatk")); /* and keeps it after the turn back */
    hms_end(&fix);
}

/* The skills the Hero has in its form and after it are the ones it learned, at their levels
 * (tools/parity/probes/metamorphosis-skills.j, #3321). The demon form gave Mana Burn, Immolation and Evasion to a
 * Demon Hunter without them, which kept them for good. */
TEST(wc3_hero_morph_stats, metamorphosis_teaches_no_other_skill) {
    static uint32_t const skills[] = { MAKEFOURCC('A','E','m','b'), MAKEFOURCC('A','E','i','m'), MAKEFOURCC('A','E','e','v') };
    static uint32_t const learned[][3] = { { 0, 0, 0 }, { 3, 0, 2 } };
    FOR_LOOP(n, 2) {
        hmsFix_t fix;
        edict_t *hero = hms_begin(&fix);
        FOR_LOOP(i, 3) if (learned[n][i])
            hero->unit_state->ranks[i + 1] = MAKE(heroability_t, .code = skills[i], .level = learned[n][i]);
        T_ASSERT(unit_issueimmediateorder(hero, "metamorphosis"));
        hms_run(HMS_FORM_FRAMES);
        T_EQ(hero->class_id, MAKEFOURCC('E','d','m','m'));
        FOR_LOOP(i, 3) T_EQ(G_UnitAbilityLevel(hero, skills[i]), learned[n][i]);
        T_EQ(G_UnitAbilityLevel(hero, MAKEFOURCC('A','E','m','e')), 1u);
        hms_run(HMS_BACK_FRAMES);
        T_EQ(hero->class_id, MAKEFOURCC('E','d','e','m'));
        FOR_LOOP(i, 3) T_EQ(G_UnitAbilityLevel(hero, skills[i]), learned[n][i]);
        T_EQ(G_UnitAbilityLevel(hero, MAKEFOURCC('A','E','m','e')), 1u);
        hms_end(&fix);
    }
}

#endif
