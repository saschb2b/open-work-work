#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "../units/ability_ranks.h"
#include "../hud/hud_local.h"
#include "../script/game_cache.h"
#include "t_utils.h"

/* Issue #3238: a custom Hero map fills a Hero's slots with picked skills. Each pick adds a Spell Book of 0 to 5 spells
 * that holds one Engineering Upgrade, sets the upgrade's level to the slot and forbids the book. 1.29.2 measured by
 * tools/parity/probes/input-book-picks.j. */

#define PICK_BOOK(n) MAKEFOURCC('A','0','0','0' + (n)) // rawcode; the Spell Book of pick n, 1 to 4
#define PICK_UPGRADE(n) MAKEFOURCC('A','0','1','0' + (n)) // rawcode; the Engineering Upgrade in it
#define PICK_COUNT_BOOK MAKEFOURCC('A','0','2','0') // rawcode; the Spell Book whose list and counts a case authors
#define PICK_LEVEL_BOOK MAKEFOURCC('A','0','2','1') // rawcode; a Spell Book of Roar and Devotion Aura
#define PICK_ROAR MAKEFOURCC('A','0','2','2') // rawcode; a Roar of two levels
#define PICK_AURA MAKEFOURCC('A','H','a','d') // rawcode; Devotion Aura, a Hero's third slot too
#define PICK_SHIELD MAKEFOURCC('A','0','2','3') // rawcode; an Arcanite Shield ability of two levels
#define PICK_SAMPLES 60 // units; per Spell Book, as many as the scene gives each in 1.29.2

static uint32_t const pick_slots[4] = {
    MAKEFOURCC('A','H','h','b'), MAKEFOURCC('A','H','d','s'), PICK_AURA, MAKEFOURCC('A','H','r','e')
};
static uint32_t const pick_skills[4] = {
    MAKEFOURCC('A','H','t','b'), MAKEFOURCC('A','O','s','h'), MAKEFOURCC('A','O','c','l'), MAKEFOURCC('A','H','a','v')
};

static char const pick_cfg[] =
    "[AHtb]\nArt=BTNStormBolt.blp\nButtonpos=0,2\nTip=Storm Bolt\nOrder=thunderbolt\n"
    "[AOsh]\nArt=BTNShockWave.blp\nButtonpos=1,2\nTip=Shockwave\nOrder=shockwave\n"
    "[AOcl]\nArt=BTNChainLightning.blp\nButtonpos=2,2\nTip=Chain Lightning\nOrder=chainlightning\n"
    "[AHav]\nArt=BTNAvatar.blp\nButtonpos=3,2\nTip=Avatar\nOrder=avatar\n"
    "[A011]\nArt=PASBTNEngineeringUpgrade.blp\nButtonpos=0,2\nTip=Upgrade 1\n"
    "[A012]\nArt=PASBTNEngineeringUpgrade.blp\nButtonpos=0,2\nTip=Upgrade 2\n"
    "[A013]\nArt=PASBTNEngineeringUpgrade.blp\nButtonpos=0,2\nTip=Upgrade 3\n"
    "[A014]\nArt=PASBTNEngineeringUpgrade.blp\nButtonpos=0,2\nTip=Upgrade 4\n"
    "[A021]\nArt=BTNSpellBookBLS.blp\nButtonpos=3,1\nTip=Book\n"
    "[A022]\nArt=BTNBattleRoar.blp\nButtonpos=2,2\nTip=Roar\nOrder=roar\n";

static UnitBalance_t const pick_hero_bal = {
    .id = MAKEFOURCC('H','p','a','l'), .speed = 290, .maxHealth = 650, .maxMana = 900,
    .strength = 22, .agility = 13, .intelligence = 17, .primaryAttribute = "STR"
};
static UnitAbilities_t const pick_hero_abils = { .id = MAKEFOURCC('H','p','a','l'), .heroAbilList = "AHhb,AHds,AHad,AHre" };

typedef struct {
    slkTestData_t *rows, *prev;
} pickFixture_t;

static void pick_row(string_t out, uint32_t size, uint32_t *y, cstring_t cells) {
    uint32_t used = (uint32_t)strlen(out), x = 0;
    (*y)++;
    PARSE_LIST(cells, cell, parse_segment) {
        char text[64];
        x++;
        if (!strcmp(cell, "~")) continue;
        strlcpy(text, cell, sizeof(text));
        for (string_t c = text; *c; c++) if (*c == '+') *c = ','; /* a list inside a cell */
        used += (uint32_t)snprintf(out + used, size - used, "C;Y%u;X%u;K\"%s\"\n", *y, x, text);
    }
}

/* The ability table of the scene's map; `counted` is the list, minimum and maximum of PICK_COUNT_BOOK's row. */
static pickFixture_t pick_begin(cstring_t counted) {
    static char slk[8192];
    char cells[256];
    uint32_t y = 0;
    strcpy(slk, "ID;PWXL;N;EBB;Y24;X14\n");
    pick_row(slk, sizeof(slk), &y, "alias,code,hero,levels,reqLevel,levelSkip,DataA1,DataC1,DataD1,DataA2,DataC2,DataC3,DataC4,DataA3");
    FOR_LOOP(i, 4) {
        snprintf(cells, sizeof(cells), "%.4s,%.4s,1,3,1,1", (cstring_t)&pick_slots[i], (cstring_t)&pick_slots[i]);
        pick_row(slk, sizeof(slk), &y, i == 2 ? "AHad,AHad,1,3,1,1,1.5,~,~,3,~,~,~,4.5" : cells);
    }
    FOR_LOOP(i, 4) {
        cstring_t const to = (cstring_t)&pick_skills[i];
        uint32_t const book = PICK_BOOK(i + 1), upgrade = PICK_UPGRADE(i + 1);
        snprintf(cells, sizeof(cells), "%.4s,%.4s,1,3,1,1", to, to);
        pick_row(slk, sizeof(slk), &y, cells);
        snprintf(cells, sizeof(cells), "%.4s,Aspb,1,1,~,~,%.4s,0,5", (cstring_t)&book, (cstring_t)&upgrade);
        pick_row(slk, sizeof(slk), &y, cells);
        snprintf(cells, sizeof(cells), "%.4s,ANeg,1,4,~,~,~,AHhb+%.4s,~,~,AHds+%.4s,AHad+%.4s,AHre+%.4s", (cstring_t)&upgrade, to, to, to, to);
        pick_row(slk, sizeof(slk), &y, cells);
    }
    if (counted) {
        snprintf(cells, sizeof(cells), "A020,Aspb,0,1,~,~,%s", counted);
        pick_row(slk, sizeof(slk), &y, cells);
    }
    pick_row(slk, sizeof(slk), &y, "A021,Aspb,0,1,~,~,A022+AHad,2,2");
    pick_row(slk, sizeof(slk), &y, "A022,Aroa,0,2,~,~,0.25,~,~,0.5");
    pick_row(slk, sizeof(slk), &y, "A023,AIdd,0,2,~,~,0.7,~,~,0.5");
    pick_row(slk, sizeof(slk), &y, "AIdd,AIdd,0,1,~,~,0.7");
    pick_row(slk, sizeof(slk), &y, "Aspb,Aspb,0,1,~,~,~,3,3");
    strlcat(slk, "E\n", sizeof(slk));
    pickFixture_t fx = { .rows = parse_slk_string(slk) };
    fx.prev = G_SetSLKRows("AbilityData", fx.rows);
    T_ASSERT(G_TestPushAbilityConfig(pick_cfg));
    reset_entities(), setup_test_world(), level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    return fx;
}

static void pick_end(pickFixture_t *fx) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fx->prev), free_slk_rows(fx->rows);
}

static edict_t *pick_hero(void) {
    edict_t *hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0.0f, 0.0f);
    hero->svflags |= SVF_MONSTER, hero->s.player = 0, hero->targtype = TARG_GROUND, hero->spawn_time = G_Time();
    hero->data.UnitBalance = &pick_hero_bal, hero->data.UnitAbilities = &pick_hero_abils;
    hero->health.max_value = hero->health.value = 650.0f, hero->mana.max_value = hero->mana.value = 900.0f;
    G_HeroInitializeProgression(hero);
    hero->unit_state->hero.level = hero->unit_state->hero.skillpoints = 10;
    G_RecomputeHeroStats(hero);
    return hero;
}

static void pick_four(edict_t *hero) {
    FOR_LOOP(i, 4) {
        T_ASSERT(G_ActorAddSkill(hero, PICK_BOOK(i + 1)));
        T_EQ(G_UnitSetAbilityLevel(hero, PICK_UPGRADE(i + 1), (int32_t)i + 1), i + 1);
        G_SetPlayerAbilityAvailable(G_GetPlayerClientByNumber(0), PICK_BOOK(i + 1), false);
    }
}

static bool pick_on_card(edict_t *unit, uint32_t code) {
    gameCommandButton_t btns[COMMAND_CARD_CELLS];
    uint8_t const count = G_GetCommandButtons(unit, btns, COMMAND_CARD_CELLS);
    FOR_LOOP(i, count) if (!memcmp(btns[i].command, &code, 4)) return true;
    return false;
}

/* How many spells a book holds, and that the counts above the minimum all come up. Each row is one book of the scene. */
TEST(wc3_hero_picks, spell_book_holds_the_counts_of_retail) {
    static struct { cstring_t row; uint32_t least, most, first; } const cases[] = {
        { "AHhb,0,5", 1, 1, 1 },
        { "AHhb+AHds+AHad,0,5", 1, 3, 0 },
        { "AHhb+AHds+AHad+AHre,1,2", 2, 2, 0 },
        { "AHhb+AHds+AHad+AHre,0,2", 1, 2, 0 },
        { "AHhb+AHds+AHad+AHre,2,2", 2, 2, 3 },
        { "AHhb+AHds+AHad+AHre,5,1", 1, 1, 1 },
        { "AHhb+AHds+AHad+AHre,0,0", 0, 0, 0 },
        { "AHhb+AHds+AHad+AHre,2,4", 3, 4, 0 },
        { "AHhb+AHds+AHad+AHre,3,11", 4, 4, 15 },
        { "AHhb+AHds+AHad+AHre,0,1", 1, 1, 0 },
    };
    FOR_LOOP(c, sizeof(cases) / sizeof(cases[0])) {
        pickFixture_t fx = pick_begin(cases[c].row);
        uint32_t least = 4, most = 0;
        FOR_LOOP(n, PICK_SAMPLES) {
            edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0.0f, 0.0f);
            uint32_t held = 0, mask = 0;
            G_InitUnitState(unit);
            T_ASSERT(G_ActorAddSkill(unit, PICK_COUNT_BOOK));
            FOR_LOOP(i, 4) if (G_UnitAbilityLevel(unit, pick_slots[i])) held++, mask |= 1u << i;
            least = MIN(least, held), most = MAX(most, held);
            if (cases[c].first) T_EQ(mask, cases[c].first);
            G_FreeEdict(unit);
        }
        T_EQ(least, cases[c].least);
        T_EQ(most, cases[c].most);
        pick_end(&fx);
    }
}

/* The Hero learns all four picked skills, and the upgrades that brought them have no buttons on his card. */
TEST(wc3_hero_picks, four_picks_fill_the_slots_and_can_be_learned) {
    pickFixture_t fx = pick_begin(NULL);
    edict_t *hero = pick_hero();
    pick_four(hero);
    FOR_LOOP(i, 4) {
        T_EQ(G_UnitAbilityLevel(hero, PICK_UPGRADE(i + 1)), i + 1);
        T_ASSERT(!pick_on_card(hero, PICK_UPGRADE(i + 1)));
        T_ASSERT(!G_HeroLearnSkill(hero, pick_slots[i]));
        T_ASSERT(G_HeroLearnSkill(hero, pick_skills[i]));
        T_ASSERT(G_HeroLearnSkill(hero, pick_skills[i]));
    }
    FOR_LOOP(i, 4) {
        T_EQ(G_UnitAbilityLevel(hero, pick_skills[i]), 2u);
        T_ASSERT(pick_on_card(hero, pick_skills[i]));
        T_ASSERT(!pick_on_card(hero, PICK_UPGRADE(i + 1)));
        T_ASSERT(!pick_on_card(hero, PICK_BOOK(i + 1)));
    }
    T_EQ(hero->unit_state->hero.skillpoints, 2u);
    T_EQ(G_HeroSpentPoints(hero), 8u); /* the levels 1 to 4 of the upgrades cost none */
    pick_end(&fx);
}

/* A level set on a spell of a book neither puts it on the card nor lets a script order it. */
TEST(wc3_hero_picks, levelled_spell_stays_in_its_book) {
    pickFixture_t fx = pick_begin(NULL);
    edict_t *hero = pick_hero();
    T_ASSERT(G_ActorAddSkill(hero, PICK_LEVEL_BOOK));
    T_EQ(S_UnitAbilityForOrder(hero, "roar", false), 0u);
    T_EQ(G_UnitSetAbilityLevel(hero, PICK_ROAR, 2), 2u);
    T_EQ(G_UnitAbilityLevel(hero, PICK_ROAR), 2u);
    T_ASSERT(pick_on_card(hero, PICK_LEVEL_BOOK));
    T_ASSERT(!pick_on_card(hero, PICK_ROAR));
    T_EQ(S_UnitAbilityForOrder(hero, "roar", false), 0u);
    /* Added to the unit itself it is both. */
    T_ASSERT(G_ActorAddSkill(hero, PICK_ROAR));
    T_ASSERT(pick_on_card(hero, PICK_ROAR));
    T_EQ(S_UnitAbilityForOrder(hero, "roar", false), PICK_ROAR);
    pick_end(&fx);
}

/* An aura a script added works at the level the script set, the map's armour modifier of the creeps. */
TEST(wc3_hero_picks, added_aura_works_at_its_set_level) {
    pickFixture_t fx = pick_begin(NULL);
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0.0f, 0.0f);
    G_InitUnitState(unit);
    T_ASSERT(G_ActorAddSkill(unit, PICK_AURA));
    T_EQ(S_ResolveAbilityAlias(unit, PICK_AURA).level, 1u);
    T_EQ(G_UnitSetAbilityLevel(unit, PICK_AURA, 3), 3u);
    T_EQ(S_ResolveAbilityAlias(unit, PICK_AURA).level, 3u);
    pick_end(&fx);
}

/* An added shield ability whose level a script set leaves its own share of a Piercing hit, once. */
TEST(wc3_hero_picks, levelled_shield_counts_once) {
    pickFixture_t fx = pick_begin(NULL);
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0.0f, 0.0f);
    G_InitUnitState(unit);
    T_ASSERT(G_ActorAddSkill(unit, PICK_SHIELD));
    T_FEQ(S_DamageTaken(unit, ATK_PIERCE, 100.0f), 70.0f, 0.1f);
    T_EQ(G_UnitSetAbilityLevel(unit, PICK_SHIELD, 2), 2u);
    T_FEQ(S_DamageTaken(unit, ATK_PIERCE, 100.0f), 50.0f, 0.1f);
    pick_end(&fx);
}

/* The levels past the fifth come back from a save. */
TEST(wc3_hero_picks, a_save_keeps_the_levels) {
    pickFixture_t fx = pick_begin(NULL);
    cstring_t const file = Test_TempPath("hero-picks.bin");
    edict_t *hero = pick_hero();
    long const index = hero - g_edicts;
    pick_four(hero);
    FOR_LOOP(i, 4) T_ASSERT(G_HeroLearnSkill(hero, pick_skills[i]));
    T_ASSERT(WriteGame(file));
    memset(hero->unit_state->ranks, 0, sizeof(hero->unit_state->ranks));
    T_ASSERT(ReadGame(file));
    hero = g_edicts + index;
    FOR_LOOP(i, 4) {
        T_EQ(hero->unit_state->ranks[i].level, i + 1);
        T_EQ(hero->unit_state->ranks[i + 4].code, pick_slots[i]);
    }
    remove(file);
    pick_end(&fx);
}

/* The game cache file holds five levels: the Hero's own skills, learned after the upgrades, are among them. */
TEST(wc3_hero_picks, game_cache_keeps_the_learned_skills) {
    pickFixture_t fx = pick_begin(NULL);
    edict_t *hero = pick_hero();
    gameCache_t *cache = gi.MemAlloc(sizeof(*cache));
    G_GameCacheInit(cache, "heropicks");
    pick_four(hero);
    FOR_LOOP(i, 4) T_ASSERT(G_HeroLearnSkill(hero, pick_skills[i]));
    T_ASSERT(G_GameCacheStoreUnit(cache, "m", "k", hero));
    FOR_LOOP(i, 4) T_EQ(cache->entries[0].value.unit.abilities[i].code, pick_slots[i]);
    gi.MemFree(cache);
    pick_end(&fx);
}
#endif
