#ifdef BZ_TESTS
/*
 * t_chat_ally_colors.c — a chat line's name in each viewer's Ally Color Mode (issue #571), as 1.29.2 measured it
 * (docs/games/warcraft-3/chat.md): with ally colours in the world (mode 2) a line that arrives names its sender in
 * MiscData's TeamColorFilter colour for the viewer itself, an ally or an enemy; the minimap-only mode and player
 * colours keep the sender's own colour; a line already shown keeps the colour it came with.
 */
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);

#define CAC_PLAYERS 4 // players; host 0 and ally 1 against foe 2, observer 3 watching
#define CAC_OBSERVER 3 // player number; the lobby's observer
#define CAC_GREEN "20c000" // RGB; colour 6, the host's player colour in the default (Classic) palette
#define CAC_BLUE "0042ff" // RGB; colour 1, retail's ColorIndexPlayer
#define CAC_TEAL "1ce6b9" // RGB; colour 2, retail's ColorIndexAlly
#define CAC_RED "ff0303" // RGB; colour 0, retail's ColorIndexEnemy

static mapInfo_t const *cac_saved_mapinfo;
static stbIniCache_t cac_saved_misc;
static mapInfo_t cac_info;
static char cac_names[CAC_PLAYERS][16] = { "Host", "Ally", "Foe", "Obs" };

/* A LAN 2v1 with an observer; the host's colour is green, so no TeamColorFilter colour is its own. `filter` is
 * MiscData's [TeamColorFilter] section. */
static void cac_seat(cstring_t filter) {
    setup_test_world();
    cac_saved_mapinfo = level.mapinfo, cac_saved_misc = game.config.misc;
    game.config.misc = (stbIniCache_t){0};
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc, filter));
    memset(&cac_info, 0, sizeof(cac_info));
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, CAC_PLAYERS) {
        gameClient_t *client = game.clients + i;
        mapPlayer_t *slot = cac_info.players + i;
        slot->used = i != CAC_OBSERVER, slot->lobbyObserver = i == CAC_OBSERVER;
        slot->playerType = i == CAC_OBSERVER ? kPlayerTypeNone : kPlayerTypeHuman;
        memset(&client->message, 0, sizeof(client->message));
        client->mapplayer = cac_info.players + i;
        client->ps.number = i, client->ps.color = i ? 3 + i : 6, client->ps.name = cac_names[i];
        client->connected = true, client->chat.to = CHAT_TO_UNSET;
        client->ps.stats[PLAYERSTATE_OBSERVER] = i == CAC_OBSERVER;
        client->ps.stats[WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR] = WC3_MINIMAP_ALLY_COLOR_PLAYERS;
    }
    level.mapinfo = &cac_info;
    level.alliances[0][1] = level.alliances[1][0] = 1u << ALLIANCE_PASSIVE;
}

static void cac_end(void) {
    level.mapinfo = cac_saved_mapinfo;
    Stb_IniCacheFree(&game.config.misc), game.config.misc = cac_saved_misc;
    FOR_LOOP(i, CAC_PLAYERS) {
        gameClient_t *client = game.clients + i;
        client->ps.stats[PLAYERSTATE_OBSERVER] = client->ps.stats[WC3_PLAYERSTAT_MINIMAP_ALLY_COLOR] = 0;
        client->mapplayer = NULL;
    }
    memset(level.alliances, 0, sizeof(level.alliances));
}

/* The player's newest (0) or an older game message, "" when none. */
static cstring_t cac_line(uint32_t player, uint32_t age) {
    messageLine_t const *line = &game.clients[player].message.lines[age];
    return line->inuse ? line->text : "";
}

static void cac_mode(uint32_t player, uint32_t mode) { G_SetMinimapAllyColor(&game.clients[player], mode); }

static void cac_say_all(cstring_t text) {
    G_ClientCommand(G_GetPlayerEntityByNumber(0), 2, (cstring_t[]){ "say_all", text });
}

#define CAC_RETAIL "[TeamColorFilter]\nColorIndexPlayer=1\nColorIndexAlly=2\nColorIndexCreep=12\nColorIndexEnemy=0\n"
#define CAC_HOST(rgb, text) "[Fixture All] |cff" rgb "Host|r: " text

/* 1.29.2's host in mode 2 saw its own name blue; an ally sees the sender teal, an enemy red, each by its own mode. */
TEST(wc3_chat_ally_colors, world_mode_names_the_sender_as_self_ally_or_enemy) {
    cac_seat(CAC_RETAIL);
    FOR_LOOP(i, 3) cac_mode(i, WC3_MINIMAP_ALLY_COLOR_WORLD);
    cac_say_all("gg");
    T_STREQ(cac_line(0, 0), CAC_HOST(CAC_BLUE, "gg"));
    T_STREQ(cac_line(1, 0), CAC_HOST(CAC_TEAL, "gg"));
    T_STREQ(cac_line(2, 0), CAC_HOST(CAC_RED, "gg"));
    /* An observer has no allies or enemies: it keeps player colours (not measured in 1.29.2). */
    cac_mode(CAC_OBSERVER, WC3_MINIMAP_ALLY_COLOR_WORLD);
    cac_say_all("wp");
    T_STREQ(cac_line(CAC_OBSERVER, 0), CAC_HOST(CAC_GREEN, "wp"));
    cac_end();
}

/* The colours are MiscData's indices, not retail's numbers in code. */
TEST(wc3_chat_ally_colors, the_colours_are_team_color_filter_indices) {
    cac_seat("[TeamColorFilter]\nColorIndexPlayer=9\nColorIndexAlly=7\nColorIndexEnemy=4\n");
    FOR_LOOP(i, 3) cac_mode(i, WC3_MINIMAP_ALLY_COLOR_WORLD);
    cac_say_all("gg");
    T_STREQ(cac_line(0, 0), CAC_HOST("7ebff1", "gg"));
    T_STREQ(cac_line(1, 0), CAC_HOST("e55bb0", "gg"));
    T_STREQ(cac_line(2, 0), CAC_HOST("fffc00", "gg"));
    cac_end();
}

/* Ally colours on the minimap only left 1.29.2's name in its player colour; a line already shown keeps its colour
 * when the mode changes, and the next line takes the new one. */
TEST(wc3_chat_ally_colors, minimap_mode_and_shown_lines_keep_player_colours) {
    cac_seat(CAC_RETAIL);
    cac_mode(0, WC3_MINIMAP_ALLY_COLOR_MINIMAP);
    cac_say_all("minimap");
    T_STREQ(cac_line(0, 0), CAC_HOST(CAC_GREEN, "minimap"));
    cac_mode(0, WC3_MINIMAP_ALLY_COLOR_WORLD);
    cac_say_all("world");
    T_STREQ(cac_line(0, 0), CAC_HOST(CAC_BLUE, "world"));
    T_STREQ(cac_line(0, 1), CAC_HOST(CAC_GREEN, "minimap"));
    T_STREQ(cac_line(1, 0), CAC_HOST(CAC_GREEN, "world"));
    cac_end();
}
#endif
