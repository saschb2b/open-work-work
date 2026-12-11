#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define AD(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AD_MISC(value) "[Misc]\nIllusionsGetAutocast=" value "\n" /* MiscGame.txt with only the illusion constant */

/* UnitAbilities.slk as 1.29.2 ships it: `auto` holds the base rawcode, also where abilList carries a creep alias of
 * it (Kobold Geomancer). The Priest's row sits on the Footman, the one of these classes the fixture archive has a
 * model for, so an illusion of it can spawn; `n0sl` is a map's unit whose own alias no stock table knows. */
static char const ad_units[] =
    "ID;PWXL;N;E\nB;X3;Y5;D0\n"
    "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"auto\"\nC;X3;K\"abilList\"\n"
    "C;X1;Y2;K\"nkog\"\nC;X2;K\"Aslo\"\nC;X3;K\"ACsw,ACdm\"\n"
    "C;X1;Y3;K\"oshm\"\nC;X2;K\"Ablo\"\nC;X3;K\"Ablo,Alsh,Apg2,Aion\"\n"
    "C;X1;Y4;K\"hfoo\"\nC;X2;K\"Ahea\"\nC;X3;K\"Ahea,Ainf,Adis,Aihn\"\n"
    "C;X1;Y5;K\"n0sl\"\nC;X2;K\"Aslo\"\nC;X3;K\"A0sl\"\n"
    "E\n";

/* The aliases' `code` cells, Bloodlust's research dependency, and Item Illusions' stock row for the Wand. */
static char const ad_abilities[] =
    "ID;PWXL;N;E\nB;X9;Y9;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"checkDep\"\nC;X4;K\"targs1\"\nC;X5;K\"Dur1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataB1\"\nC;X8;K\"BuffID1\"\nC;X9;K\"Rng1\"\n"
    "C;X1;Y2;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K1\n"
    "C;X1;Y3;K\"ACsw\"\nC;X2;K\"Aslo\"\nC;X3;K0\n"
    "C;X1;Y4;K\"ACdm\"\nC;X2;K\"Aadm\"\nC;X3;K0\n"
    "C;X1;Y5;K\"A0sl\"\nC;X2;K\"Aslo\"\nC;X3;K0\n"
    "C;X1;Y6;K\"Ablo\"\nC;X2;K\"Ablo\"\nC;X3;K1\n"
    "C;X1;Y7;K\"Alsh\"\nC;X2;K\"Alsh\"\nC;X3;K1\n"
    "C;X1;Y8;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\n"
    "C;X1;Y9;K\"AIil\"\nC;X2;K\"AIil\"\nC;X3;K0\nC;X4;K\"ground,air,friend,self\"\nC;X5;K60\nC;X6;K0\n"
    "C;X7;K2\nC;X8;K\"BIil\"\nC;X9;K500\n"
    "E\n";

static char const ad_upgrades[] =
    "ID;PWXL;N;E\nB;X2;Y2;D0\n"
    "C;X1;Y1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\n"
    "C;X1;Y2;K\"Rost\"\nC;X2;K2\n"
    "E\n";

/* The three tables a test swaps in, and what they replaced. */
typedef struct { slkTestData_t *units, *abils, *upgs, *old_units, *old_abils, *old_upgs; } adRows_t;

static adRows_t ad_install(void) {
    adRows_t r = { parse_slk_string(ad_units), parse_slk_string(ad_abilities), parse_slk_string(ad_upgrades) };
    reset_entities();
    setup_test_world();
    r.old_units = G_SetSLKRows("UnitAbilities", r.units);
    r.old_abils = G_SetSLKRows("AbilityData", r.abils);
    r.old_upgs = G_SetSLKRows("UpgradeData", r.upgs);
    return r;
}

static void ad_restore(adRows_t r) {
    G_SetSLKRows("UpgradeData", r.old_upgs);
    G_SetSLKRows("AbilityData", r.old_abils);
    G_SetSLKRows("UnitAbilities", r.old_units);
    free_slk_rows(r.upgs);
    free_slk_rows(r.abils);
    free_slk_rows(r.units);
}

/* A unit of `class_id` for `player` through the ordinary unit spawn, which is where the default is applied. */
static edict_t *ad_spawn(uint32_t class_id, uint32_t player, UnitBalance_t const *balance) {
    edict_t *unit = alloc_test_unit(class_id, 0, 0);
    unit->s.player = player;
    if (balance) unit->data.UnitBalance = balance;
    SP_SpawnUnit(unit);
    return unit;
}

/* Kobold Geomancer: `auto=Aslo`, but the Slow it carries is the creep alias ACsw (`code=Aslo`). The alias is what
 * gets switched on, so its own cost and range are what the autocast casts with. */
TEST(wc3_autocast_default, creep_alias_of_the_default_is_on_at_spawn) {
    adRows_t rows = ad_install();
    edict_t *kobold = ad_spawn(AD('n','k','o','g'), 12, NULL);
    T_EQ(kobold->unit_state->autocast, AD('A','C','s','w'));
    T_ASSERT(kobold->aiflags & AI_AUTOCAST_ACTIVE);
    T_ASSERT(G_UnitAutocastIsOn(kobold, AD('A','C','s','w')));
    T_ASSERT(!G_UnitAutocastIsOn(kobold, AD('A','s','l','o')));
    ad_restore(rows);
}

/* A map's own alias is found the same way, through its `code` cell: nothing in the engine names A0sl. */
TEST(wc3_autocast_default, map_alias_of_the_default_is_on_at_spawn) {
    adRows_t rows = ad_install();
    edict_t *unit = ad_spawn(AD('n','0','s','l'), 12, NULL);
    T_EQ(unit->unit_state->autocast, AD('A','0','s','l'));
    T_ASSERT(G_UnitAutocastIsOn(unit, AD('A','0','s','l')));
    ad_restore(rows);
}

/* Shaman: `auto=Ablo`, and Bloodlust needs Shaman Master Training (Rost level 2). One trained before the research
 * has Bloodlust off and gets it on when the research completes; one trained afterwards has it on at once. */
TEST(wc3_autocast_default, default_waits_for_its_research) {
    static UnitBalance_t const balance = { .upgrades = "Rost,Ropm,Rguv" };
    uint32_t const rost = AD('R','o','s','t'), ablo = AD('A','b','l','o');
    adRows_t rows = ad_install();
    gameClient_t *client = &game.clients[0];
    edict_t *early, *late;
    client->ps.number = 0;
    memset(client->tech, 0, sizeof(client->tech));
    early = ad_spawn(AD('o','s','h','m'), 0, &balance);
    T_ASSERT(!G_UnitAbilityResearchAvailable(early, ablo));
    T_ASSERT(!G_UnitAutocastIsOn(early, ablo));
    T_ASSERT(!G_TryUnitAutocast(early));
    G_SetPlayerTechResearched(client, rost, 1);
    T_ASSERT(!G_UnitAutocastIsOn(early, ablo));
    G_SetPlayerTechResearched(client, rost, 2);
    T_ASSERT(G_UnitAutocastIsOn(early, ablo));
    late = ad_spawn(AD('o','s','h','m'), 0, &balance);
    T_ASSERT(G_UnitAutocastIsOn(late, ablo));
    memset(client->tech, 0, sizeof(client->tech));
    ad_restore(rows);
}

/* The player's own toggle wins over the default: switched off, Bloodlust stays off through a later research, and
 * a Shaman whose default was switched off before the research does not get it back when the research completes. */
TEST(wc3_autocast_default, a_toggle_wins_over_the_default) {
    static UnitBalance_t const balance = { .upgrades = "Rost,Ropm,Rguv" };
    uint32_t const rost = AD('R','o','s','t'), ablo = AD('A','b','l','o');
    adRows_t rows = ad_install();
    gameClient_t *client = &game.clients[0];
    edict_t *early, *late;
    client->ps.number = 0;
    memset(client->tech, 0, sizeof(client->tech));
    early = ad_spawn(AD('o','s','h','m'), 0, &balance);
    T_ASSERT(G_SetUnitAutocast(early, ablo, false));
    G_SetPlayerTechResearched(client, rost, 2);
    T_ASSERT(!G_UnitAutocastIsOn(early, ablo));
    late = ad_spawn(AD('o','s','h','m'), 0, &balance);
    T_ASSERT(G_UnitAutocastIsOn(late, ablo));
    T_ASSERT(G_SetUnitAutocast(late, ablo, false));
    G_SetPlayerTechResearched(client, rost, 1);
    G_SetPlayerTechResearched(client, rost, 2);
    T_ASSERT(!G_UnitAutocastIsOn(late, ablo));
    T_ASSERT(!(late->aiflags & AI_AUTOCAST_ACTIVE));
    memset(client->tech, 0, sizeof(client->tech));
    ad_restore(rows);
}

/* A Wand of Illusion copy of `of`, made by a caster of the same player. */
static edict_t *ad_illusion(edict_t *of) {
    abilityitem_t item = S_AbilityItem(AD('A','I','i','l'));
    spellTarget_t st = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = of);
    abilityCall_t call = MAKE(abilityCall_t, .item = &item, .target = &st);
    edict_t *caster = alloc_test_unit(AD('h','f','o','o'), 64, 0);
    uint32_t const before = globals.num_edicts;
    caster->s.player = of->s.player;
    caster->svflags |= SVF_MONSTER;
    if (!item.ability || !S_AbilityMessage(caster, A_EXECUTE, &call)) return NULL;
    for (uint32_t i = globals.num_edicts; i-- > before;)
        if (globals.edicts[i].inuse && (globals.edicts[i].aiflags & AI_ILLUSION)) return globals.edicts + i;
    return NULL;
}

/* MiscGame.txt `IllusionsGetAutocast=0` (stock): the copy of a unit whose Heal is on by default has no autocast.
 * With the constant set to 1 the copy keeps its type's default, so the constant is what decides. */
TEST(wc3_autocast_default, illusion_gets_no_autocast_unless_misc_says_so) {
    stbIniCache_t const misc = game.config.misc;
    FOR_LOOP(allowed, 2) {
        adRows_t rows = ad_install();
        edict_t *priest, *image;
        game.config.misc = (stbIniCache_t){0};
        T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc, allowed ? AD_MISC("1") : AD_MISC("0")));
        priest = ad_spawn(AD('h','f','o','o'), 0, NULL);
        priest->svflags |= SVF_MONSTER;
        T_ASSERT(G_UnitAutocastIsOn(priest, AD('A','h','e','a')));
        image = ad_illusion(priest);
        T_NOT_NULL(image);
        if (image) {
            T_EQ(G_UnitAutocastIsOn(image, AD('A','h','e','a')), allowed != 0);
            T_EQ(image->unit_state->autocast, allowed ? AD('A','h','e','a') : 0u);
            T_EQ((image->aiflags & AI_AUTOCAST_ACTIVE) != 0, allowed != 0);
        }
        T_ASSERT(G_UnitAutocastIsOn(priest, AD('A','h','e','a')));
        Stb_IniCacheFree(&game.config.misc);
        ad_restore(rows);
    }
    game.config.misc = misc;
}
#endif
