/*
 * t_ability_map.c - a map's own abilities (g_metadata.c G_SetMapAbilityOverrides, war3map.w3a) through the game's
 * cast path, with the modifications as the editor's Abilities tab writes them (docs/editor/abilities.md): a field with
 * a value per level carries its level, a Data field its data pointer (1 for Data A), any other field level 0 and
 * pointer 0. A custom ability of Holy Light with five levels heals and costs at its fifth level what the map says and
 * at a level the map leaves alone what its base does; the standard ability the map changes heals changed; both are
 * gone with the map. A custom ability's icon, tips, hotkey and button position are the map's where it sets them and
 * its base's elsewhere, so its command button shows (Footmen Frenzy's Summon Skeletons, made from Summon Quilbeast,
 * was dropped from its Hero's card for want of an icon). The tables and texts are the test's own, no retail row's.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../g_unitrow.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define TM(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define TM_BASE TM('A', 'H', 'h', 'b') /* Holy Light, three levels in the test's table */
#define TM_NEW TM('A', '0', '0', '0')  /* the map's custom ability of it */
#define TM_HEALTH 5000.0f // hit points; the target's most, above every heal the test makes
#define TM_MANA 500.0f // mana; the caster's, above every cost the test pays
#define TM_QUIL TM('A', 'N', 's', 'q') /* Summon Quilbeast, three levels in the test's table */
#define TM_SKEL TM('A', '0', '1', 'C') /* the map's Summon Skeletons, made from it */
#define TM_NAME_STRING 1026            // war3map.wts string number of the custom ability's name

static char const tm_abilities[] =
    "ID;PWXL;N;EBB;Y2;X14\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"targs2\"\n"
    "C;Y1;X6;K\"targs3\"\nC;Y1;X7;K\"Cost1\"\nC;Y1;X8;K\"Cost2\"\nC;Y1;X9;K\"Cost3\"\nC;Y1;X10;K\"Rng1\"\n"
    "C;Y1;X11;K\"Rng3\"\nC;Y1;X12;K\"DataA1\"\nC;Y1;X13;K\"DataA2\"\nC;Y1;X14;K\"DataA3\"\n"
    "C;Y2;X1;K\"AHhb\"\nC;Y2;X2;K\"AHhb\"\nC;Y2;X3;K\"3\"\nC;Y2;X4;K\"air,ground,friend,self\"\n"
    "C;Y2;X5;K\"air,ground,friend,self\"\nC;Y2;X6;K\"air,ground,friend,self\"\nC;Y2;X7;K\"61\"\nC;Y2;X8;K\"62\"\n"
    "C;Y2;X9;K\"63\"\nC;Y2;X10;K\"600\"\nC;Y2;X11;K\"600\"\nC;Y2;X12;K\"210\"\nC;Y2;X13;K\"420\"\nC;Y2;X14;K\"630\"\nE\n";

static char const tm_quilbeast[] =
    "ID;PWXL;N;EBB;Y2;X4\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"hero\"\n"
    "C;Y2;X1;K\"ANsq\"\nC;Y2;X2;K\"ANsq\"\nC;Y2;X3;K\"3\"\nC;Y2;X4;K\"1\"\nE\n";

/* The base's profile texts; Researchart as the stock files spell it, which the game asks as ResearchArt. */
static cstring_t const tm_quilbeast_texts =
    "[ANsq]\nName=Summon Quilbeast\nArt=Quilbeast.blp\nResearchart=LearnQuilbeast.blp\nButtonpos=0,2\n"
    "Researchbuttonpos=0,0\nTip=Quilbeast One,Quilbeast Two,Quilbeast Three\n"
    "Ubertip=\"Summons, once\",\"Twice\",\"Thrice\"\nHotkey=Q\n";

/* Summon Skeletons as Footmen Frenzy's w3a has it: its own name (a war3map.wts string), icons, a tip for two of its
 * three levels, an extended tip for one with a comma in it, a hotkey and a row; Summon Quilbeast moved a column. */
static unitModification_t tm_skel_mods[] = {
    { TM('a','n','a','m'), mod_string, 0, 0, "TRIGSTR_1026" },
    { TM('a','a','r','t'), mod_string, 0, 0, "Skeleton.blp" },
    { TM('a','r','a','r'), mod_string, 0, 0, "LearnSkeleton.blp" },
    { TM('a','t','p','1'), mod_string, 1, 0, "Skeletons One" },
    { TM('a','t','p','1'), mod_string, 3, 0, "Skeletons Three" },
    { TM('a','u','b','1'), mod_string, 2, 0, "Raises two, quickly" },
    { TM('a','h','k','y'), mod_string, 0, 0, "S" },
    { TM('a','b','p','y'), mod_int, 0, 0, &(int32_t){ 1 } },
};
static unitModification_t tm_quil_mods[] = {
    { TM('a','b','p','x'), mod_int, 0, 0, &(int32_t){ 3 } },
};
static unitData_t tm_skel = { TM_QUIL, TM_SKEL, sizeof(tm_skel_mods) / sizeof(*tm_skel_mods), tm_skel_mods };
static unitData_t tm_quil = { TM_QUIL, 0, sizeof(tm_quil_mods) / sizeof(*tm_quil_mods), tm_quil_mods };

/* The map's object data as the game's reader leaves it: the custom ability's record and the changed standard one's. */
static unitModification_t tm_new_mods[] = {
    { TM('a','n','a','m'), mod_string, 0, 0, "Wave Heal" },
    { TM('a','l','e','v'), mod_int, 0, 0, &(int32_t){ 5 } },
    { TM('H','h','b','1'), mod_unreal, 5, 1, &(float){ 777.0f } },
    { TM('a','m','c','s'), mod_int, 5, 0, &(int32_t){ 20 } },
};
static unitModification_t tm_base_mods[] = {
    { TM('H','h','b','1'), mod_unreal, 2, 1, &(float){ 123.0f } },
};
static unitData_t tm_custom = { TM_BASE, TM_NEW, sizeof(tm_new_mods) / sizeof(*tm_new_mods), tm_new_mods };
static unitData_t tm_original = { TM_BASE, 0, sizeof(tm_base_mods) / sizeof(*tm_base_mods), tm_base_mods };

/* An ability as the loaded map plays it (process_map_launch.objects*): its levels, a level's Data A and mana cost,
 * and the ability whose mechanics it has. False when the game has no such ability. */
bool G_TestAbility(uint32_t id, uint32_t at, int32_t *levels, float *data_a, float *cost, uint32_t *code) {
    abilityLevel_t const *lv = G_AbilityData(id)->id == id ? G_AbilityLevel(id, at) : NULL;
    if (!lv) return false;
    *levels = G_AbilityData(id)->levels, *data_a = lv->data[0].number, *cost = lv->cost, *code = G_AbilityCode(id);
    return true;
}

/* One cast of an ability at a level on a wounded friend: what it healed and what it cost, or -1 when the cast was
 * refused. */
static bool tm_cast(uint32_t id, uint32_t rank, cstring_t list, float *healed, float *paid) {
    UnitAbilities_t abilities = { .abilList = list };
    reset_entities(); setup_test_world(); level.time = 1000;
    edict_t *caster = alloc_test_unit(TM('H','p','a','l'), 0, 0), *target = alloc_test_unit(TM('h','f','o','o'), 64, 0);
    caster->data.UnitAbilities = &abilities;
    caster->svflags |= SVF_MONSTER, target->svflags |= SVF_MONSTER;
    caster->s.player = target->s.player = 0;
    target->targtype = TARG_GROUND;
    caster->mana.value = caster->mana.max_value = TM_MANA;
    target->health.value = 1, target->health.max_value = TM_HEALTH;
    caster->unit_state->ranks[0] = (heroability_t){ .code = id, .level = rank };
    bool const cast = S_CastUnitTargetSpell(caster, id, target);
    *healed = target->health.value - 1, *paid = TM_MANA - caster->mana.value;
    return cast;
}

TEST(wc3_ability_map, custom_ability_casts_with_the_maps_levels_data_and_cost) {
    mapInfo_t info = { .num_userCreatedAbilities = 1, .userCreatedAbilities = &tm_custom, .num_originalAbilities = 1,
                       .originalAbilities = &tm_original };
    slkTestData_t *rows = parse_slk_string(tm_abilities), *old;
    float healed = 0, paid = 0;

    reset_entities(); setup_test_world();
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_AbilityData(TM_NEW)->id != TM_NEW); /* no such ability before the map */
    T_ASSERT(tm_cast(TM_BASE, 2, "AHhb", &healed, &paid));
    T_FEQ(healed, 420.0f, 0.01f);
    T_FEQ(paid, 62.0f, 0.01f);

    G_SetMapAbilityOverrides(&info);
    T_EQ(G_AbilityCode(TM_NEW), TM_BASE); /* Holy Light's mechanics */
    T_EQ(G_AbilityData(TM_NEW)->levels, 5);
    T_EQ(G_AbilityData(TM_BASE)->levels, 3);
    /* The fifth level is the map's: Data A by its data pointer, the mana cost by its level. */
    T_ASSERT(tm_cast(TM_NEW, 5, "A000", &healed, &paid));
    T_FEQ(healed, 777.0f, 0.01f);
    T_FEQ(paid, 20.0f, 0.01f);
    /* A level the map leaves alone is the base's, from the table. */
    T_ASSERT(tm_cast(TM_NEW, 3, "A000", &healed, &paid));
    T_FEQ(healed, 630.0f, 0.01f);
    T_FEQ(paid, 63.0f, 0.01f);
    /* Retail 1.29.2 (#2825): the edited standard AHhb heals 123 at level 2, while custom A000 inherits stock 420. */
    T_ASSERT(tm_cast(TM_NEW, 2, "A000", &healed, &paid));
    T_FEQ(healed, 420.0f, 0.01f);
    T_ASSERT(tm_cast(TM_BASE, 2, "AHhb", &healed, &paid));
    T_FEQ(healed, 123.0f, 0.01f);
    T_FEQ(paid, 62.0f, 0.01f);
    T_ASSERT(tm_cast(TM_BASE, 1, "AHhb", &healed, &paid));
    T_FEQ(healed, 210.0f, 0.01f);

    G_SetMapAbilityOverrides(NULL);
    T_ASSERT(G_AbilityData(TM_NEW)->id != TM_NEW);
    T_ASSERT(tm_cast(TM_BASE, 2, "AHhb", &healed, &paid));
    T_FEQ(healed, 420.0f, 0.01f);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_ability_map, custom_ability_shows_the_maps_icon_and_texts_over_its_bases) {
    mapInfo_t info = { .num_userCreatedAbilities = 1, .userCreatedAbilities = &tm_skel, .num_originalAbilities = 1,
                       .originalAbilities = &tm_quil };
    mapTrigStr_t name = { .id = TM_NAME_STRING, .text = "Summon Skeletons" };
    slkTestData_t *rows = parse_slk_string(tm_quilbeast), *old;
    gameCommandButton_t button;
    mapTrigStr_t *strings;
    edict_t *hero;

    reset_entities(); setup_test_world();
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(tm_quilbeast_texts));
    strings = level.mapinfo->strings, ((mapInfo_t *)level.mapinfo)->strings = &name;
    hero = alloc_test_unit(TM('H','p','a','l'), 0, 0);
    hero->unit_state->ranks[0] = (heroability_t){ .code = TM_SKEL, .level = 2 };
    T_ASSERT(!FindConfigValue("A01C", "Art"));
    T_ASSERT(!G_BuildCommandButton(hero, "A01C", false, 0, &button)); /* no icon: the card leaves it out */

    G_SetMapAbilityOverrides(&info);
    T_STREQ(FindConfigValue("A01C", "Art"), "Skeleton.blp");
    T_STREQ(FindConfigValue("A01C", "ResearchArt"), "LearnSkeleton.blp");
    T_STREQ(FindConfigValue("A01C", "Name"), "Summon Skeletons");
    T_STREQ(FindConfigValue("A01C", "Hotkey"), "S");
    /* Each level's own tip, the base's at a level the map leaves alone; an element with a comma keeps its quotes. */
    T_STREQ(FindConfigValue("A01C", "Tip"), "Skeletons One,Quilbeast Two,Skeletons Three");
    T_STREQ(FindConfigValue("A01C", "Ubertip"), "\"Summons, once\",\"Raises two, quickly\",Thrice");
    /* The row is the map's, the column stock Summon Quilbeast's (0, not edited ANsq's 3; retail 1.29.2, #2825). */
    T_STREQ(FindConfigValue("A01C", "Buttonpos"), "0,1");
    T_STREQ(FindConfigValue("A01C", "Researchbuttonpos"), "0,0");
    T_STREQ(FindConfigValue("ANsq", "Buttonpos"), "3,2");
    T_STREQ(FindConfigValue("ANsq", "Art"), "Quilbeast.blp");
    T_ASSERT(G_BuildCommandButton(hero, "A01C", false, 0, &button));
    T_STREQ(button.art, "Skeleton.blp");
    T_STREQ(button.tooltip, "Quilbeast Two"); /* its second level's */
    T_EQ(button.hotkey, 'S');
    T_EQ(button.x, 0);
    T_EQ(button.y, 1);
    T_ASSERT(G_BuildCommandButton(hero, "A01C", true, 3, &button));
    T_STREQ(button.art, "LearnSkeleton.blp");
    T_EQ(button.x, 0);
    T_EQ(button.y, 0);

    G_SetMapAbilityOverrides(NULL);
    T_ASSERT(!FindConfigValue("A01C", "Art"));
    T_STREQ(FindConfigValue("ANsq", "Buttonpos"), "0,2");
    ((mapInfo_t *)level.mapinfo)->strings = strings;
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
