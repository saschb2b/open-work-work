#ifdef BZ_TESTS
/*
 * t_hero_death_message.c - Units\CommandStrings.txt's Herodeath line (docs/games/warcraft-3/hero-death-message.md).
 * 1.29.2 printed "<name> the <unit> (level N) has fallen." when a Hero's death time ended, to its owner and to the
 * players with ALLIANCE_HELP_RESPONSE both ways, in each reader's race's words (tools/parity/probes/hero-death-message.j); in Open
 * Work Work Legend Of The Dragon's allied Heroes fell without a word.
 */
#include "test.h"
#include "../g_local.h"
#include "t_utils.h"

#define HDM_PLAYERS 3 // players; the reader 0, its ally 1 and their enemy 2
#define HDM_LINE(words) "|cff0042ffMoriune the Mighty|r  the Paladin (level 3) " words // 0042ff: colour 1, the ally's

#define HDM_ALLY (1u << ALLIANCE_HELP_RESPONSE) // the one setting 1.29.2 asks for, both ways

static char hdm_names[HDM_PLAYERS][8] = { "Reader", "Ally", "Foe" };

/* Three players in player colours with no message on screen; 0 and 1 allied both ways, 2 the enemy of both. */
static void hdm_seat(void) {
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, HDM_PLAYERS) {
        gameClient_t *client = game.clients + i;
        memset(&client->message, 0, sizeof(client->message));
        client->ps.number = i, client->ps.color = i, client->ps.name = hdm_names[i], client->ps.race = kPlayerRaceHuman;
        client->connected = true;
        client->ps.stats[PLAYERSTATE_OBSERVER] = 0;
        client->ps.stats[WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR] = WC3_MINIMAP_ALLY_COLOR_PLAYERS;
    }
    level.alliances[0][1] = level.alliances[1][0] = HDM_ALLY;
}

static void hdm_end(void) {
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, HDM_PLAYERS) game.clients[i].ps.stats[WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR] = 0;
}

/* A level 3 Paladin of `player` named Moriune the Mighty. */
static edict_t *hdm_hero(uint32_t player) {
    edict_t *hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    hero->s.player = player, hero->svflags |= SVF_MONSTER, hero->stand = unit_stand;
    hero->health.value = hero->health.max_value = 650.0f;
    G_InitUnitState(hero);
    G_RenameUnit(hero, &hero->unit_state->proper_name, "Moriune the Mighty");
    G_RenameUnit(hero, &hero->unit_state->name, "Paladin");
    hero->unit_state->hero.level = 3;
    return hero;
}

/* The blow, then the end of the Death clip: the test unit has no model, so the test ends the clip as the clip's end
 * callback would. */
static void hdm_die(edict_t *hero) {
    unit_die(hero, NULL);
    unit_begin_decay(hero);
}

/* The player's newest game message, "" when none. */
static cstring_t hdm_line(uint32_t player) {
    messageLine_t const *line = &game.clients[player].message.lines[0];
    return line->inuse ? line->text : "";
}

/* 1.29.2 showed the line about 1.5 s after an allied Paladin's blow, its death time, to the ally and the owner, and in
 * the owner's player colour; the enemy read nothing. */
TEST(wc3_hero_death_message, an_allied_heros_line_comes_when_its_death_clip_ends) {
    edict_t *hero;
    hdm_seat();
    hero = hdm_hero(1);
    unit_die(hero, NULL);
    T_STREQ(hdm_line(0), "");
    unit_begin_decay(hero);
    T_STREQ(hdm_line(0), HDM_LINE("has fallen."));
    T_STREQ(hdm_line(1), HDM_LINE("has fallen."));
    T_STREQ(hdm_line(2), "");
    hdm_end();
}

/* The same death read by an Orc, an Undead and a Night Elf player: 1.29.2's four variants follow the reader's race. */
TEST(wc3_hero_death_message, each_reader_reads_its_own_races_words) {
    static struct { uint32_t race; cstring_t line; } const cases[] = {
        { kPlayerRaceOrc, HDM_LINE("has been slain.") },
        { kPlayerRaceUndead, HDM_LINE("has been killed.") },
        { kPlayerRaceNightElf, HDM_LINE("has fallen.") },
    };
    hdm_seat();
    FOR_LOOP(i, sizeof(cases) / sizeof(cases[0])) {
        game.clients[0].ps.race = cases[i].race;
        hdm_die(hdm_hero(1));
        T_STREQ(hdm_line(0), cases[i].line);
        T_STREQ(hdm_line(1), HDM_LINE("has fallen."));
    }
    hdm_end();
}

/* 1.29.2 printed nothing for an ally of one way only (either way), an enemy's Hero or a creep's; nor does an
 * illusion's end, which is no Hero's death. */
TEST(wc3_hero_death_message, one_way_allies_enemies_creeps_and_illusions_print_nothing) {
    edict_t *illusion;
    hdm_seat();
    level.alliances[1][0] = 0;
    hdm_die(hdm_hero(1));
    T_STREQ(hdm_line(0), "");
    level.alliances[1][0] = HDM_ALLY, level.alliances[0][1] = 0;
    hdm_die(hdm_hero(1));
    T_STREQ(hdm_line(0), "");
    T_STREQ(hdm_line(1), HDM_LINE("has fallen.")); /* its owner reads it whatever its alliances */
    level.alliances[0][1] = HDM_ALLY;
    memset(&game.clients[1].message, 0, sizeof(game.clients[1].message));
    hdm_die(hdm_hero(2));
    hdm_die(hdm_hero(PLAYER_NEUTRAL_AGGRESSIVE));
    illusion = hdm_hero(1);
    illusion->aiflags |= AI_ILLUSION;
    hdm_die(illusion);
    T_STREQ(hdm_line(0), "");
    T_STREQ(hdm_line(1), "");
    hdm_end();
}

/* 1.29.2 printed the line for a player whose one setting was ALLIANCE_HELP_RESPONSE, and for none of the six others
 * (tools/parity/probes/hero-death-message-neutral.j, phase C). */
TEST(wc3_hero_death_message, only_help_response_makes_a_reader) {
    FOR_LOOP(flag, ALLIANCE_SHARED_CONTROL + 1) {
        hdm_seat();
        level.alliances[0][1] = level.alliances[1][0] = 1u << flag;
        hdm_die(hdm_hero(1));
        T_STREQ(hdm_line(0), flag == ALLIANCE_HELP_RESPONSE ? HDM_LINE("has fallen.") : "");
        T_STREQ(hdm_line(1), HDM_LINE("has fallen."));
    }
    hdm_end();
}

/* Neutral Passive is at peace with everyone, and its Heroes fell in silence in 1.29.2 as those of the other neutral
 * owners did; Open Work Work named them (#2916). A map that allies a neutral owner fully has its lines. */
TEST(wc3_hero_death_message, a_neutral_owners_hero_is_named_only_for_its_allies) {
    for (uint32_t owner = PLAYER_NEUTRAL_AGGRESSIVE; owner < MAX_PLAYERS; owner++) {
        hdm_seat();
        G_InitPlayerAlliances(NULL);
        hdm_die(hdm_hero(owner));
        T_STREQ(hdm_line(0), "");
        level.alliances[0][owner] |= HDM_ALLY, level.alliances[owner][0] |= HDM_ALLY;
        hdm_die(hdm_hero(owner));
        T_ASSERT(strstr(hdm_line(0), "Moriune the Mighty") && strstr(hdm_line(0), "the Paladin (level 3) has fallen."));
        T_STREQ(hdm_line(1), "");
    }
    hdm_end();
}

/* UnitUI's hideHeroDeathMsg (TFT's "Hide Hero Death Message") silences the Hero type for everyone. */
TEST(wc3_hero_death_message, hide_hero_death_msg_keeps_the_hero_silent) {
    edict_t *hero;
    UnitUI_t ui;
    hdm_seat();
    hero = hdm_hero(1);
    T_ASSERT(hero->data.UnitUI);
    ui = *hero->data.UnitUI, ui.hideHeroDeathMsg = true, hero->data.UnitUI = &ui;
    hdm_die(hero);
    T_STREQ(hdm_line(0), "");
    T_STREQ(hdm_line(1), "");
    hero->data.UnitUI = G_UnitUI(hero->class_id);
    hdm_end();
}

/* A map's war3mapSkin.txt [Errors] Herodeath replaces the words; one with a conversion the line has no value for is
 * refused (and logged) instead of becoming a C format string. */
TEST(wc3_hero_death_message, a_map_skin_line_is_filled_but_never_formatted) {
    stbIniCache_t old_skin = game.config.map_skin, skin = { 0 };
    hdm_seat();
    T_ASSERT(Stb_IniCacheLoadBuffer(&skin, "[Errors]\nHerodeath=%s fell as %s at level %d (100%%)\n"));
    game.config.map_skin = skin;
    hdm_die(hdm_hero(1));
    T_STREQ(hdm_line(0), "|cff0042ffMoriune the Mighty|r fell as Paladin at level 3 (100%)");
    Stb_IniCacheFree(&skin), skin = (stbIniCache_t){ 0 };
    T_ASSERT(Stb_IniCacheLoadBuffer(&skin, "[Errors]\nHerodeath=%s fell at %x %n\n"));
    game.config.map_skin = skin;
    memset(&game.clients[0].message, 0, sizeof(game.clients[0].message));
    hdm_die(hdm_hero(1));
    T_STREQ(hdm_line(0), "");
    game.config.map_skin = old_skin;
    Stb_IniCacheFree(&skin);
    hdm_end();
}
#endif
