#ifdef BZ_TESTS
/* MiscGame.txt hero agility move speed (AgiMoveBonus) and illusion bonus flags
 * (IllusionsGetAttackBonus, IllusionsGetAttackSpeedBonus, IllusionsGetDefenseBonus,
 * IllusionsGetMoveSpeedBonus). */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static cstring_t const misc_illusion_slk =
    "ID;PWXL;N;EBB;Y2;X9\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"Dur1\"\nC;Y1;X5;K\"DataA1\"\n"
    "C;Y1;X6;K\"DataB1\"\nC;Y1;X7;K\"DataC1\"\nC;Y1;X8;K\"BuffID1\"\nC;Y1;X9;K\"Rng1\"\n"
    "C;Y2;X1;K\"AIil\"\nC;Y2;X2;K\"AIil\"\nC;Y2;X3;K\"ground,air,friend,self\"\nC;Y2;X4;K\"60\"\nC;Y2;X5;K\"0\"\n"
    "C;Y2;X6;K\"2\"\nC;Y2;X7;K\"0\"\nC;Y2;X8;K\"BIil\"\nC;Y2;X9;K\"500\"\nE\n";

static edict_t *cast_test_illusion(edict_t *caster, edict_t *target) {
    abilityitem_t item = S_AbilityItem(MAKEFOURCC('A','I','i','l'));
    spellTarget_t st = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = target);
    abilityCall_t call = MAKE(abilityCall_t, .item = &item, .target = &st);
    uint32_t const before = globals.num_edicts;
    if (!item.ability || !S_AbilityMessage(caster, A_EXECUTE, &call)) return NULL;
    for (uint32_t i = globals.num_edicts; i-- > before;)
        if (globals.edicts[i].inuse && (globals.edicts[i].aiflags & AI_ILLUSION)) return globals.edicts + i;
    return NULL;
}

static void load_test_misc(cstring_t text) {
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = (stbIniCache_t){0};
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc, text));
}

TEST(wc3_misc_agi_illusions, agi_move_bonus_speeds_up_heroes_and_respects_clamp) {
    float const old_agi_move = game.constants.agiMoveBonus;
    float const old_min = game.constants.minUnitSpeed;
    float const old_max = game.constants.maxUnitSpeed;
    edict_t *hero, *foot;
    float base_hero_speed, base_foot_speed;
    reset_entities();
    setup_test_world();
    game.constants.minUnitSpeed = 150.0f;
    game.constants.maxUnitSpeed = 400.0f;
    hero = unit_create(0, MAKEFOURCC('H','p','a','l'), &(vec2_t){ 0.0f, 0.0f }, 0.0f);
    foot = unit_create(0, MAKEFOURCC('h','f','o','o'), &(vec2_t){ 64.0f, 0.0f }, 0.0f);
    T_NOT_NULL(hero);
    T_NOT_NULL(foot);
    if (hero && foot) {
        base_hero_speed = hero->unitinfo.MoveSpeed;
        base_foot_speed = foot->unitinfo.MoveSpeed;
        hero->unit_state->hero.agi = 40;

        game.constants.agiMoveBonus = 0.0f;
        T_FEQ(S_UnitMoveSpeed(hero), base_hero_speed, 0.01f);
        T_FEQ(S_UnitMoveSpeed(foot), base_foot_speed, 0.01f);

        game.constants.agiMoveBonus = 0.5f;
        T_FEQ(S_UnitMoveSpeed(hero), base_hero_speed + 20.0f, 0.01f);
        T_FEQ(S_UnitMoveSpeed(foot), base_foot_speed, 0.01f);
        /* Base MoveSpeed (returned by GetUnitMoveSpeed) stays untouched. */
        T_FEQ(hero->unitinfo.MoveSpeed, base_hero_speed, 0.01f);

        hero->unit_state->hero.agi = 100;
        T_FEQ(S_UnitMoveSpeed(hero), base_hero_speed + 50.0f, 0.01f);

        /* Huge agility still respects MaxUnitSpeed. */
        hero->unit_state->hero.agi = 1000;
        T_FEQ(S_UnitMoveSpeed(hero), 400.0f, 0.01f);
    }
    game.constants.agiMoveBonus = old_agi_move;
    game.constants.minUnitSpeed = old_min;
    game.constants.maxUnitSpeed = old_max;
}

TEST(wc3_misc_agi_illusions, illusion_bonuses_follow_misc_flags) {
    slkTestData_t *rows = parse_slk_string(misc_illusion_slk), *old = G_SetSLKRows("AbilityData", rows);
    stbIniCache_t const old_misc = game.config.misc;
    float const old_min = game.constants.minUnitSpeed;
    float const old_max = game.constants.maxUnitSpeed;
    edict_t *caster, *target, *img0, *img1, *img_partial;
    float base_armor, base_speed;
    unitPassiveModifier_t const gloves = {
        .code = MAKEFOURCC('A','I','a','s'),
        .mod = { .type = WC3_STATUS_MOD_ATTACK_SPEED_PERCENT, .family = MAKEFOURCC('A','I','a','s'),
                 .policy = WC3_STATUS_MOD_ADD, .value = 0.25f, .owner = WC3_STATUS_MOD_OWNER_AUTHORED },
    };
    unitPassiveModifier_t const boots = {
        .code = MAKEFOURCC('A','I','m','s'),
        .mod = { .type = WC3_STATUS_MOD_MOVE_SPEED_FLAT, .family = MAKEFOURCC('A','I','m','s'),
                 .policy = WC3_STATUS_MOD_STRONGEST_POSITIVE, .value = 60.0f, .owner = WC3_STATUS_MOD_OWNER_AUTHORED },
    };

    reset_entities();
    setup_test_world();
    game.constants.minUnitSpeed = 150.0f;
    game.constants.maxUnitSpeed = 400.0f;
    game.config.misc = (stbIniCache_t){0};

    caster = unit_create(0, MAKEFOURCC('h','f','o','o'), &(vec2_t){ 0.0f, 0.0f }, 0.0f);
    target = unit_create(0, MAKEFOURCC('h','f','o','o'), &(vec2_t){ 64.0f, 0.0f }, 0.0f);
    T_NOT_NULL(caster);
    T_NOT_NULL(target);
    if (caster && target) {
        base_armor = G_UnitArmorValue(target);
        base_speed = S_UnitMoveSpeed(target);
        G_ApplyTemporaryAttackDamageBonus(target, 12.0f);
        G_ApplyTemporaryArmorBonus(target, 5.0f);
        T_ASSERT(unit_addpassivemodifier(target, &gloves));
        T_ASSERT(unit_addpassivemodifier(target, &boots));

        load_test_misc(
            "[Misc]\n"
            "IllusionsGetAttackBonus=0\n"
            "IllusionsGetDefenseBonus=0\n"
            "IllusionsGetAttackSpeedBonus=0\n"
            "IllusionsGetMoveSpeedBonus=0\n");
        img0 = cast_test_illusion(caster, target);
        T_NOT_NULL(img0);
        if (img0) {
            T_FEQ(img0->unit_state->attack1.temporaryDamageBonus, 0.0f, 0.01f);
            T_FEQ(img0->unit_state->temporary_armor_bonus, 0.0f, 0.01f);
            T_FEQ(G_UnitArmorValue(img0), base_armor, 0.01f);
            T_FEQ(unit_status_modifier_total(img0, WC3_STATUS_MOD_ATTACK_SPEED_PERCENT), 0.0f, 0.01f);
            T_FEQ(unit_status_modifier_total(img0, WC3_STATUS_MOD_MOVE_SPEED_FLAT), 0.0f, 0.01f);
            T_FEQ(S_UnitMoveSpeed(img0), base_speed, 0.01f);
        }

        load_test_misc(
            "[Misc]\n"
            "IllusionsGetAttackBonus=1\n"
            "IllusionsGetDefenseBonus=1\n"
            "IllusionsGetAttackSpeedBonus=1\n"
            "IllusionsGetMoveSpeedBonus=1\n");
        img1 = cast_test_illusion(caster, target);
        T_NOT_NULL(img1);
        if (img1) {
            T_FEQ(img1->unit_state->attack1.temporaryDamageBonus, 12.0f, 0.01f);
            T_FEQ(img1->unit_state->attack2.temporaryDamageBonus, 12.0f, 0.01f);
            T_FEQ(img1->unit_state->temporary_armor_bonus, 5.0f, 0.01f);
            T_FEQ(G_UnitArmorValue(img1), base_armor + 5.0f, 0.01f);
            T_FEQ(unit_status_modifier_total(img1, WC3_STATUS_MOD_ATTACK_SPEED_PERCENT), 0.25f, 0.01f);
            T_FEQ(unit_status_modifier_total(img1, WC3_STATUS_MOD_MOVE_SPEED_FLAT), 60.0f, 0.01f);
            T_FEQ(S_UnitMoveSpeed(img1), base_speed + 60.0f, 0.01f);
        }

        load_test_misc(
            "[Misc]\n"
            "IllusionsGetAttackBonus=1\n"
            "IllusionsGetDefenseBonus=0\n"
            "IllusionsGetAttackSpeedBonus=0\n"
            "IllusionsGetMoveSpeedBonus=1\n");
        img_partial = cast_test_illusion(caster, target);
        T_NOT_NULL(img_partial);
        if (img_partial) {
            T_FEQ(img_partial->unit_state->attack1.temporaryDamageBonus, 12.0f, 0.01f);
            T_FEQ(img_partial->unit_state->temporary_armor_bonus, 0.0f, 0.01f);
            T_FEQ(unit_status_modifier_total(img_partial, WC3_STATUS_MOD_ATTACK_SPEED_PERCENT), 0.0f, 0.01f);
            T_FEQ(unit_status_modifier_total(img_partial, WC3_STATUS_MOD_MOVE_SPEED_FLAT), 60.0f, 0.01f);
        }
    }

    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = old_misc;
    game.constants.minUnitSpeed = old_min;
    game.constants.maxUnitSpeed = old_max;
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
