#ifdef BZ_TESTS

#include "t_utils.h"
#include "skills/s_skills.h"

#define TRV_TINKER MAKEFOURCC('N','t','i','n')
#define TRV_ROBOT MAKEFOURCC('N','r','o','b')
#define TRV_ROBO_GOBLIN MAKEFOURCC('A','N','r','g')
#define TRV_ATTACK MAKEFOURCC('A','a','t','k')

static char const trv_abilities[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"DataE1\"\nC;X8;K\"DataF1\"\n"
    "C;X1;Y2;K\"ANrg\"\nC;X2;K\"ANrg\"\nC;X3;K1\nC;X4;K25\nC;X5;K1\nC;X6;K1.5\nC;X7;K5\nC;X8;K1\nE\n";
static char const trv_ui[] =
    "ID;PWXL;N;E\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"Ntin\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"Nrob\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
static char const trv_balance[] =
    "ID;PWXL;N;E\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"realM\"\n"
    "C;Y1;X4;K\"STR\"\nC;Y1;X5;K\"realdef\"\n"
    "C;Y2;X1;K\"Ntin\"\nC;Y2;X2;K700\nC;Y2;X3;K500\nC;Y2;X4;K20\nC;Y2;X5;K7\n"
    "C;Y3;X1;K\"Nrob\"\nC;Y3;X2;K700\nC;Y3;X3;K500\nC;Y3;X4;K20\nC;Y3;X5;K7\nE\n";
static char const trv_weapons[] =
    "ID;PWXL;N;E\nC;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"dice1\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y2;X1;K\"Ntin\"\nC;Y2;X2;K1\nC;Y2;X3;K1\nC;Y2;X4;K\"hero\"\n"
    "C;Y3;X1;K\"Nrob\"\nC;Y3;X2;K1\nC;Y3;X3;K1\nC;Y3;X4;K\"hero\"\nE\n";

static void trv_finish_hold(void) {
    FOR_LOOP(i, 17) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

static edict_t *trv_create(float x) {
    edict_t *hero = alloc_test_unit(TRV_TINKER, x, 0.0f);
    hero->s.player = 0;
    hero->svflags |= SVF_MONSTER;
    hero->targtype = TARG_GROUND;
    hero->spawn_time = G_Time();
    hero->stand = unit_stand;
    hero->die = unit_die;
    G_HeroApplyLevel(hero, 1);
    hero->health.value = hero->health.max_value;
    hero->mana.value = hero->mana.max_value;
    hero->unit_state->attack1.type = ATK_HERO;
    hero->unit_state->ranks[0] = MAKE(heroability_t, .code = TRV_ROBO_GOBLIN, .level = 1);
    G_ActorRestoreSkill(hero, BZ_AATK);
    unit_stand(hero);
    return hero;
}

static void trv_expect(edict_t const *hero, uint32_t type, float armor, float life, float max_life) {
    T_EQ(hero->class_id, type);
    T_FEQ(hero->unit_state->armor_value, armor, 0.01f);
    T_FEQ(hero->health.value, life, 0.01f);
    T_FEQ(hero->health.max_value, max_life, 0.01f);
    T_EQ(G_UnitAbilityLevel(hero, TRV_ROBO_GOBLIN), 1u);
    T_EQ(G_UnitAbilityLevel(hero, TRV_ATTACK), 1u);
    T_EQ(G_GetCurrentOrderId(hero), 0u);
}

static void trv_refuse(edict_t *hero, cstring_t order) {
    uint32_t const before = level.events.write;
    float const mana = hero->mana.value;
    T_ASSERT(S_SpellCooldownReady(hero, TRV_ROBO_GOBLIN));
    T_ASSERT(!unit_issueimmediateorder(hero, order));
    T_ASSERT(S_SpellCooldownReady(hero, TRV_ROBO_GOBLIN));
    T_EQ(hero->mana.value, mana);
    T_EQ(level.events.write, before);
    T_EQ(G_GetCurrentOrderId(hero), 0u);
}

TEST(wc3_tinker_revive, death_retires_form_bonuses_and_revival_restores_the_original_form) {
    static char const *const names[] = { "AbilityData", "UnitUI", "UnitBalance", "UnitWeapons" };
    static char const *const tables[] = { trv_abilities, trv_ui, trv_balance, trv_weapons };
    slkTestData_t *rows[4], *old[4];
    edict_t *modified, *untouched, *plain;
    uint32_t modified_index;
    cstring_t const save = Test_TempPath("tinker-revive.bin");

    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, 4) rows[i] = parse_slk_string(tables[i]), old[i] = G_SetSLKRows(names[i], rows[i]);
    T_ASSERT(G_TestPushAbilityConfig("[ANrg]\nOrder=robogoblin\nUnorder=unrobogoblin\n"));
    modified = trv_create(0.0f);
    untouched = trv_create(256.0f);
    plain = trv_create(512.0f);
    modified_index = modified - globals.edicts;
    G_ApplyPermanentArmorBonus(modified, -modified->unit_state->armor_value);
    T_ASSERT(G_ActorRemoveSkill(modified, TRV_ATTACK));
    T_EQ(G_UnitAbilityLevel(modified, TRV_ATTACK), 0u);
    T_ASSERT(unit_issueimmediateorder(modified, "robogoblin"));
    T_ASSERT(unit_issueimmediateorder(untouched, "robogoblin"));
    trv_finish_hold();
    trv_expect(modified, TRV_ROBOT, 1.0f, 825.0f, 825.0f);
    trv_expect(untouched, TRV_ROBOT, 8.0f, 825.0f, 825.0f);
    trv_expect(plain, TRV_TINKER, 7.0f, 700.0f, 700.0f);
    trv_refuse(modified, "robogoblin");

    unit_die(modified, NULL);
    unit_die(untouched, NULL);
    unit_die(plain, NULL);
    trv_expect(modified, TRV_ROBOT, 0.0f, 0.0f, 700.0f);
    trv_expect(untouched, TRV_ROBOT, 7.0f, 0.0f, 700.0f);
    trv_expect(plain, TRV_TINKER, 7.0f, 0.0f, 700.0f);
    T_ASSERT(!unit_issueimmediateorder(modified, "unrobogoblin"));
    T_ASSERT(WriteGame(save));
    T_ASSERT(ReadGame(save));
    remove(save);
    T_EQ(modified, &globals.edicts[modified_index]);
    trv_expect(modified, TRV_ROBOT, 0.0f, 0.0f, 700.0f);

    uint32_t const events = level.events.write;
    T_ASSERT(G_ReviveHero(modified, 64.0f, 64.0f));
    T_ASSERT(G_ReviveHero(untouched, 320.0f, 64.0f));
    T_ASSERT(G_ReviveHero(plain, 576.0f, 64.0f));
    for (uint32_t i = events; i < level.events.write; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        T_ASSERT(event->type != EVENT_PLAYER_UNIT_ISSUED_ORDER && event->type != EVENT_PLAYER_UNIT_SPELL_EFFECT);
    }
    trv_expect(modified, TRV_TINKER, 0.0f, 700.0f, 700.0f);
    trv_expect(untouched, TRV_TINKER, 7.0f, 700.0f, 700.0f);
    trv_expect(plain, TRV_TINKER, 7.0f, 700.0f, 700.0f);

    modified->mana.value = modified->mana.max_value;
    plain->mana.value = plain->mana.max_value;
    trv_refuse(modified, "unrobogoblin");
    trv_refuse(plain, "unrobogoblin");
    T_ASSERT(unit_issueimmediateorder(modified, "robogoblin"));
    trv_finish_hold();
    trv_expect(modified, TRV_ROBOT, 1.0f, 825.0f, 825.0f);
    T_ASSERT(unit_issueimmediateorder(modified, "unrobogoblin"));
    trv_finish_hold();
    trv_expect(modified, TRV_TINKER, 0.0f, 700.0f, 700.0f);
    T_ASSERT(S_CastNoTargetSpell(plain, TRV_ROBO_GOBLIN));
    trv_finish_hold();
    trv_expect(plain, TRV_ROBOT, 8.0f, 825.0f, 825.0f);
    T_ASSERT(S_CastNoTargetSpell(plain, TRV_ROBO_GOBLIN));
    trv_finish_hold();
    trv_expect(plain, TRV_TINKER, 7.0f, 700.0f, 700.0f);

    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, 4) G_SetSLKRows(names[i], old[i]), free_slk_rows(rows[i]);
}

#endif
