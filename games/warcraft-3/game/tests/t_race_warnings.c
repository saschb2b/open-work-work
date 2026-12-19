#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_skills.h"

extern float HARVEST_GOLD_CAPACITY;

enum {
    WARNING_HERO,
    WARNING_ALLY_HERO,
    WARNING_MINE_LOW,
    WARNING_MINE_COLLAPSE,
    WARNING_INDEX_BASE = 70,
    WARNING_WORLD = 74,
};

static unsigned warning_plays[3][4];
static unsigned warning_bad_delivery;

typedef struct {
    gameTestMedia_t media;
    stbIniCache_t theme;
    slkTestData_t *sounds, *previous_sounds;
} warningFixture_t;

static int warning_test_index(cstring_t path, cstring_t alias) {
    static cstring_t const aliases[] = { "TestHero#0", "TestAllyHero#0", "TestMineLow#0", "TestMineCollapse#0" };
    FOR_LOOP(i, sizeof(aliases) / sizeof(*aliases))
        if (!strcmp(alias, aliases[i])) return WARNING_INDEX_BASE + i;
    return 0;
}

static void warning_test_emit(vec3_t const *origin, edict_t *ent, int channel, int index, float gain, float attenuation,
                              float offset, soundPolicy_t const *policy) {
    if (index < WARNING_INDEX_BASE || index >= WARNING_WORLD) return;
    if (origin || attenuation || channel != (CHAN_OWNER | CHAN_RELIABLE) || !ent || !ent->client ||
        ent->client->ps.number >= 3) {
        warning_bad_delivery++;
        return;
    }
    warning_plays[ent->client->ps.number][index - WARNING_INDEX_BASE]++;
}

static warningFixture_t warning_test_begin(void) {
    warningFixture_t fixture = { .media = game_test_media, .theme = game.config.theme };
    static char const sounds[] =
        "C;Y1;X1;K\"SoundLabel\"\nC;X2;K\"FileNames\"\nC;X3;K\"DirectoryBase\"\nC;X4;K\"Volume\"\n"
        "C;Y2;X1;K\"TestHero\"\nC;X2;K\"hero.wav\"\nC;X3;K\"TestUI\\Sounds\\\"\nC;X4;K105\n"
        "C;Y3;X1;K\"TestAllyHero\"\nC;X2;K\"ally.wav\"\nC;X3;K\"TestUI\\Sounds\\\"\nC;X4;K105\n"
        "C;Y4;X1;K\"TestMineLow\"\nC;X2;K\"low.wav\"\nC;X3;K\"TestUI\\Sounds\\\"\nC;X4;K105\n"
        "C;Y5;X1;K\"TestMineCollapse\"\nC;X2;K\"collapse.wav\"\nC;X3;K\"TestUI\\Sounds\\\"\nC;X4;K127\nE\n";

    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 3) {
        game.clients[i].connected = true;
        game.clients[i].ps.race = kPlayerRaceHuman;
    }
    fixture.sounds = parse_slk_string(sounds);
    fixture.previous_sounds = G_SetSLKRows("UISounds", fixture.sounds);
    game.config.theme = (stbIniCache_t){0};
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.theme,
        "[Human]\nHeroDiesSound=TestHero\nAllyHeroDiesSound=TestAllyHero\n"
        "GoldMineLowSound=TestMineLow\nGoldMineCollapseSound=TestMineCollapse\n"));
    game_test_media.SoundIndexAlias = warning_test_index;
    game_test_media.SoundPolicy = warning_test_emit;
    memset(warning_plays, 0, sizeof(warning_plays));
    warning_bad_delivery = 0;
    return fixture;
}

static void warning_test_end(warningFixture_t *fixture) {
    G_SetSLKRows("UISounds", fixture->previous_sounds);
    free_slk_rows(fixture->sounds);
    game_test_media = fixture->media;
    Stb_IniCacheFree(&game.config.theme);
    game.config.theme = fixture->theme;
}

static edict_t *warning_hero(void) {
    edict_t *hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 300.0f, 0.0f);
    hero->s.player = 1;
    hero->svflags |= SVF_MONSTER;
    hero->stand = unit_stand;
    hero->health.value = hero->health.max_value = 650.0f;
    G_InitUnitState(hero);
    G_InitSounds(hero);
    hero->sound->death = WARNING_WORLD;
    return hero;
}

TEST(wc3_race_warnings, hero_voice_is_separate_from_local_death_sound_and_text) {
    warningFixture_t fixture = warning_test_begin();
    edict_t *hero = warning_hero();
    level.alliances[1][0] = level.alliances[0][1] = 1u << ALLIANCE_PASSIVE;

    unit_die(hero, NULL);
    T_EQ(hero->sound->world_pending, WARNING_WORLD);
    T_EQ(warning_plays[1][WARNING_HERO], 0u);
    unit_begin_decay(hero);
    T_EQ(hero->sound->world_pending, WARNING_WORLD);
    T_EQ(warning_plays[1][WARNING_HERO], 1u);
    T_EQ(warning_plays[0][WARNING_ALLY_HERO], 0u);
    T_ASSERT(!game.clients[0].message.lines[0].inuse); /* passive alone: no line in 1.29.2 (hero-death-message-neutral.j) */

    hero = warning_hero();
    level.alliances[1][0] = 1u << ALLIANCE_HELP_RESPONSE;
    level.alliances[0][1] = 0;
    unit_die(hero, NULL);
    unit_begin_decay(hero);
    T_EQ(warning_plays[1][WARNING_HERO], 2u);
    T_EQ(warning_plays[0][WARNING_ALLY_HERO], 0u);

    hero = warning_hero();
    level.alliances[0][1] = 1u << ALLIANCE_HELP_RESPONSE;
    memset(game.clients[0].message.lines, 0, sizeof(game.clients[0].message.lines));
    unit_die(hero, NULL);
    unit_begin_decay(hero);
    T_EQ(warning_plays[1][WARNING_HERO], 3u);
    T_EQ(warning_plays[0][WARNING_ALLY_HERO], 1u);
    T_EQ(warning_plays[2][WARNING_ALLY_HERO], 0u);
    T_ASSERT(game.clients[0].message.lines[0].inuse); /* help response both ways: the voice and the line */

    hero = warning_hero();
    UnitUI_t hidden = *hero->data.UnitUI;
    hidden.hideHeroDeathMsg = true;
    hero->data.UnitUI = &hidden;
    memset(game.clients[1].message.lines, 0, sizeof(game.clients[1].message.lines));
    unit_die(hero, NULL);
    unit_begin_decay(hero);
    T_EQ(hero->sound->world_pending, WARNING_WORLD);
    T_EQ(warning_plays[1][WARNING_HERO], 3u);
    T_EQ(warning_plays[0][WARNING_ALLY_HERO], 1u);
    T_ASSERT(!game.clients[1].message.lines[0].inuse);
    hero->data.UnitUI = G_UnitUI(hero->class_id);

    T_EQ(warning_bad_delivery, 0u);
    warning_test_end(&fixture);
}

static void warning_test_extract(edict_t *worker, edict_t *mine) {
    S_SetCarriedResource(worker, RETURN_RESOURCE_GOLD, 0);
    worker->goalentity = mine;
    harvestgold_minegold(worker);
    T_ASSERT(S_GoldMineWorkerIsInside(worker));
    harvestgold_walkback(worker);
}

TEST(wc3_race_warnings, ordinary_extraction_crosses_low_and_collapse_independently) {
    static UnitAbilities_t mine_abilities = { .abilList = "Agld" };
    float const previous_capacity = HARVEST_GOLD_CAPACITY;
    warningFixture_t fixture = warning_test_begin();
    slkTestData_t *abilities = parse_slk_string(
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\n"
        "C;Y2;X1;K\"Agld\"\nC;X2;K\"Agld\"\nC;X3;K12500\nC;X4;K1\nC;X5;K5\nE\n");
    slkTestData_t *previous = G_SetSLKRows("AbilityData", abilities);
    edict_t *mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 300.0f, 0.0f);
    edict_t *worker = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 250.0f, 0.0f);
    mine->data.UnitAbilities = &mine_abilities;
    mine->s.player = PLAYER_NEUTRAL_PASSIVE;
    mine->health.value = mine->health.max_value = 1500.0f;
    mine->die = unit_die;
    G_InitSounds(mine);
    mine->sound->death = WARNING_WORLD;
    worker->s.player = 1;
    worker->stand = unit_stand;
    HARVEST_GOLD_CAPACITY = 10.0f;
    level.alliances[1][0] = (1u << ALLIANCE_PASSIVE) | (1u << ALLIANCE_SHARED_ADVANCED_CONTROL);
    level.alliances[0][1] = 1u << ALLIANCE_PASSIVE;

    mine->resources = 1520;
    warning_test_extract(worker, mine);
    T_EQ(mine->resources, 1510u);
    T_EQ(warning_plays[1][WARNING_MINE_LOW], 0u);
    warning_test_extract(worker, mine);
    T_EQ(mine->resources, 1500u);
    T_EQ(warning_plays[1][WARNING_MINE_LOW], 1u);
    T_EQ(warning_plays[0][WARNING_MINE_LOW], 1u);
    warning_test_extract(worker, mine);
    T_EQ(mine->resources, 1490u);
    T_EQ(warning_plays[1][WARNING_MINE_LOW], 1u);
    level.alliances[1][0] = 1u << ALLIANCE_PASSIVE;
    level.alliances[0][1] |= 1u << ALLIANCE_SHARED_ADVANCED_CONTROL;
    mine->resources = 1510;
    warning_test_extract(worker, mine);
    T_EQ(warning_plays[1][WARNING_MINE_LOW], 2u);
    T_EQ(warning_plays[0][WARNING_MINE_LOW], 1u);
    level.alliances[1][0] = 1u << ALLIANCE_SHARED_ADVANCED_CONTROL;
    level.alliances[0][1] = 0;
    mine->resources = 10;
    warning_test_extract(worker, mine);
    T_EQ(mine->resources, 0u);
    T_ASSERT(M_IsDead(mine));
    T_EQ(mine->sound->world_pending, WARNING_WORLD);
    T_EQ(warning_plays[1][WARNING_MINE_LOW], 2u);
    T_EQ(warning_plays[1][WARNING_MINE_COLLAPSE], 1u);
    T_EQ(warning_plays[0][WARNING_MINE_COLLAPSE], 1u);
    harvestgold_walkback(worker);
    edict_t *destroyed = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 500.0f, 0.0f);
    destroyed->s.player = PLAYER_NEUTRAL_PASSIVE;
    destroyed->resources = 100;
    unit_die(destroyed, worker);
    T_EQ(warning_plays[1][WARNING_MINE_COLLAPSE], 1u);
    T_EQ(warning_plays[2][WARNING_MINE_LOW], 0u);
    T_EQ(warning_plays[2][WARNING_MINE_COLLAPSE], 0u);
    T_EQ(warning_bad_delivery, 0u);

    G_SetSLKRows("AbilityData", previous);
    HARVEST_GOLD_CAPACITY = previous_capacity;
    free_slk_rows(abilities);
    warning_test_end(&fixture);
}
#include "t_shared_mine.inc"
#endif
