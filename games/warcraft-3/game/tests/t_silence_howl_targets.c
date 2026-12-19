#ifdef BZ_TESTS
#include "t_utils.h"

#define SHT_SILENCE MAKEFOURCC('A', 'N', 's', 'i')
#define SHT_HOWL MAKEFOURCC('A', 'N', 'h', 't')

static char const sht_abilities[] =
    "ID;PWXL;N;EBB;Y8;X11\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\n"
    "C;Y1;X5;K\"Area1\"\nC;Y1;X6;K\"Dur1\"\nC;Y1;X7;K\"BuffID1\"\nC;Y1;X8;K\"Rng1\"\nC;Y1;X9;K\"DataA1\"\n"
    "C;Y1;X10;K\"Cost1\"\nC;Y1;X11;K\"DataC1\"\n"
    "C;Y2;X1;K\"ANsi\"\nC;Y2;X2;K\"ANsi\"\nC;Y2;X3;K1\nC;Y2;X4;K\"ground,enemy,organic\"\n"
    "C;Y2;X5;K220\nC;Y2;X6;K13\nC;Y2;X7;K\"BNsi\"\nC;Y2;X8;K650\n"
    "C;Y3;X1;K\"ANht\"\nC;Y3;X2;K\"ANht\"\nC;Y3;X3;K1\nC;Y3;X4;K\"ground,enemy,organic\"\n"
    "C;Y3;X5;K350\nC;Y3;X6;K12\nC;Y3;X7;K\"BNht\"\nC;Y3;X9;K0.25\n"
    "C;Y4;X1;K\"A0H0\"\nC;Y4;X2;K\"Ahea\"\nC;Y4;X3;K1\nC;Y4;X10;K0\n"
    "C;Y5;X1;K\"A0D1\"\nC;Y5;X2;K\"Adef\"\nC;Y5;X3;K1\nC;Y5;X10;K20\n"
    "C;Y6;X1;K\"A0C1\"\nC;Y6;X2;K\"ANcl\"\nC;Y6;X3;K1\nC;Y6;X11;K1\n"
    "C;Y7;X1;K\"A0C5\"\nC;Y7;X2;K\"ANcl\"\nC;Y7;X3;K1\nC;Y7;X11;K5\n"
    "C;Y8;X1;K\"A0C9\"\nC;Y8;X2;K\"ANcl\"\nC;Y8;X3;K1\nC;Y8;X11;K9\nE\n";

static edict_t *sht_unit(uint32_t type, uint32_t player, float x) {
    edict_t *unit = alloc_test_unit(type, x, 0.0f);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->unit_state->attack1.type = ATK_NORMAL;
    return unit;
}

static void sht_setup(void) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
}

TEST(wc3_silence_howl_targets, silence_requires_a_spell_even_with_empty_or_edited_mana) {
    static UnitAbilities_t const priest_spells = { .abilList = "A0H0" };
    static UnitAbilities_t const no_spells = {0};
    uint32_t const silence_buff = MAKEFOURCC('B', 'N', 's', 'i');
    uint32_t const heal = MAKEFOURCC('A', '0', 'H', '0');
    sht_setup();
    slkTestData_t *rows = parse_slk_string(sht_abilities);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = sht_unit(MAKEFOURCC('N', 'b', 'r', 'n'), 0, 0.0f);
    edict_t *empty_priest = sht_unit(MAKEFOURCC('h', 'm', 'p', 'r'), 1, 80.0f);
    edict_t *full_footman = sht_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 120.0f);
    edict_t *heal_footman = sht_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 160.0f);
    edict_t *defend_footman = sht_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 200.0f);
    edict_t *stripped_priest = sht_unit(MAKEFOURCC('h', 'm', 'p', 'r'), 1, 240.0f);
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = SHT_SILENCE, .level = 1);
    empty_priest->data.UnitAbilities = stripped_priest->data.UnitAbilities = &priest_spells;
    full_footman->data.UnitAbilities = heal_footman->data.UnitAbilities = defend_footman->data.UnitAbilities = &no_spells;
    full_footman->mana.value = full_footman->mana.max_value = 200.0f;
    stripped_priest->mana.value = stripped_priest->mana.max_value = 200.0f;
    T_ASSERT(G_ActorRemoveSkill(stripped_priest, heal));
    T_ASSERT(G_ActorAddSkill(heal_footman, heal));
    T_ASSERT(G_ActorAddSkill(defend_footman, MAKEFOURCC('A', '0', 'D', '1')));
    T_ASSERT(unit_addstatus(full_footman, "Bkee", 1));
    T_ASSERT(S_CastPointTargetSpell(caster, SHT_SILENCE, &MAKE(vec2_t, 150.0f, 0.0f)));
    T_ASSERT(unit_findstatus(empty_priest, silence_buff));
    T_ASSERT(unit_findstatus(heal_footman, silence_buff));
    T_NULL(unit_findstatus(full_footman, silence_buff));
    T_NULL(unit_findstatus(defend_footman, silence_buff));
    T_NULL(unit_findstatus(stripped_priest, silence_buff));
    T_ASSERT(unit_findstatus(full_footman, MAKEFOURCC('B', 'k', 'e', 'e')));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_silence_howl_targets, howl_requires_an_enabled_attack) {
    static UnitWeapons_t const no_weapons = {0};
    uint32_t const howl_buff = MAKEFOURCC('B', 'N', 'h', 't');
    sht_setup();
    slkTestData_t *rows = parse_slk_string(sht_abilities);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = sht_unit(MAKEFOURCC('N', 'p', 'l', 'h'), 0, 0.0f);
    edict_t *footman = sht_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 100.0f);
    edict_t *disarmed = sht_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 140.0f);
    edict_t *priest = sht_unit(MAKEFOURCC('h', 'm', 'p', 'r'), 1, 180.0f);
    edict_t *sheep = sht_unit(MAKEFOURCC('n', 's', 'h', 'e'), 1, 220.0f);
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = SHT_HOWL, .level = 1);
    T_ASSERT(G_ActorRemoveSkill(disarmed, MAKEFOURCC('A', 'a', 't', 'k')));
    sheep->data.UnitWeapons = &no_weapons;
    sheep->unit_state->attack1.type = ATK_NONE;
    T_ASSERT(unit_addstatus(disarmed, "Bkee", 1));
    T_ASSERT(S_CastNoTargetSpell(caster, SHT_HOWL));
    T_ASSERT(unit_findstatus(footman, howl_buff));
    T_ASSERT(unit_findstatus(priest, howl_buff));
    T_NULL(unit_findstatus(disarmed, howl_buff));
    T_NULL(unit_findstatus(sheep, howl_buff));
    T_ASSERT(unit_findstatus(disarmed, MAKEFOURCC('B', 'k', 'e', 'e')));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_silence_howl_targets, silence_distinguishes_channel_options_and_unlearned_hero_abilities) {
    static UnitAbilities_t const ordinary = { .abilList = "A0C1" };
    static UnitAbilities_t const physical = { .abilList = "A0C5" };
    static UnitAbilities_t const universal = { .abilList = "A0C9" };
    static UnitAbilities_t const paladin = { .heroAbilList = "AHhb,AHds,AHad,AHre" };
    static UnitBalance_t const hero_balance = { .strength = 22 };
    uint32_t const silence_buff = MAKEFOURCC('B', 'N', 's', 'i');
    sht_setup();
    slkTestData_t *rows = parse_slk_string(sht_abilities);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = sht_unit(MAKEFOURCC('N', 'b', 'r', 'n'), 0, 0.0f);
    edict_t *ordinary_caster = sht_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 80.0f);
    edict_t *physical_caster = sht_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 120.0f);
    edict_t *universal_caster = sht_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 160.0f);
    edict_t *unlearned_hero = sht_unit(MAKEFOURCC('H', 'p', 'a', 'l'), 1, 200.0f);
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = SHT_SILENCE, .level = 1);
    ordinary_caster->data.UnitAbilities = &ordinary;
    physical_caster->data.UnitAbilities = &physical;
    universal_caster->data.UnitAbilities = &universal;
    unlearned_hero->data.UnitAbilities = &paladin;
    unlearned_hero->data.UnitBalance = &hero_balance;
    T_ASSERT(S_CastPointTargetSpell(caster, SHT_SILENCE, &MAKE(vec2_t, 150.0f, 0.0f)));
    T_ASSERT(unit_findstatus(ordinary_caster, silence_buff));
    T_ASSERT(unit_findstatus(physical_caster, silence_buff));
    T_NULL(unit_findstatus(universal_caster, silence_buff));
    T_ASSERT(unit_findstatus(unlearned_hero, silence_buff));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
