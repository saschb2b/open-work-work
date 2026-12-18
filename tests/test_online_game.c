/* The public attributes of an Internet game's lobby (common/online_game.c): what a host publishes and a search
 * accepts, without the EOS SDK. */
#include "common/common.h"
#include "common/online.h"
#include "shared/test.h"

static onlineAttribute_t const *online_test_row(cstring_t key) {
    for (onlineAttribute_t const *row = online_attributes; row->key; row++)
        if (!strcmp(row->key, key)) return row;
    return NULL;
}

/* Every copy since internet play began requires these six and nothing else, so lobbies of older and newer copies of
 * one protocol keep listing each other: a new row must be optional. */
TEST(online_game, older_hosts_still_list_because_only_the_first_six_rows_are_required) {
    cstring_t const required[] = { "name", "map", "crc", "speed", "slots", "players" };
    uint32_t rows = 0, needed = 0;
    for (onlineAttribute_t const *row = online_attributes; row->key; row++, rows++) {
        needed += row->required;
        T_ASSERT(row->type == BZ_FIELD_CHAR_ARRAY || row->type == BZ_FIELD_U32);
        for (onlineAttribute_t const *other = row + 1; other->key; other++) T_ASSERT(strcmp(row->key, other->key));
    }
    T_EQ(needed, 6u);
    FOR_LOOP(i, 6) {
        onlineAttribute_t const *row = online_test_row(required[i]);
        T_NOT_NULL(row);
        if (row) T_ASSERT(row->required);
    }
    T_ASSERT(online_test_row("host") && !online_test_row("host")->required);
    T_ASSERT(online_test_row("created") && !online_test_row("created")->required);
    T_ASSERT(rows >= 8);
}

TEST(online_game, attributes_land_in_their_fields_with_the_right_type) {
    onlineGame_t game = {0};
    T_ASSERT(Online_SetAttribute(&game, online_test_row("host"), "Grubby", 0));
    T_STREQ(game.host, "Grubby");
    T_ASSERT(Online_SetAttribute(&game, online_test_row("created"), NULL, 1800000000));
    T_EQ(game.created, 1800000000u);
    T_ASSERT(Online_SetAttribute(&game, online_test_row("crc"), NULL, UINT32_MAX));
    T_EQ(game.crc, UINT32_MAX);
    T_ASSERT(!Online_SetAttribute(&game, online_test_row("crc"), NULL, (int64_t)UINT32_MAX + 1));
    T_ASSERT(!Online_SetAttribute(&game, online_test_row("players"), NULL, -1));
    T_ASSERT(!Online_SetAttribute(&game, online_test_row("players"), "3", 0)); /* a string where an integer belongs */
    T_ASSERT(!Online_SetAttribute(&game, online_test_row("name"), NULL, 3)); /* and the other way round */
    T_EQ(game.crc, UINT32_MAX); /* refused values leave the field alone */
}

/* A remote host's text is refused when it does not fit, never cut, and loses its control characters: a tab or
 * newline in a name would break the browser's columns and lines. */
TEST(online_game, remote_text_is_bounded_and_cannot_break_the_list) {
    onlineGame_t game = {0};
    char longer[sizeof(game.host) + 1];
    memset(longer, 'x', sizeof(longer) - 1); longer[sizeof(longer) - 1] = '\0';
    T_ASSERT(!Online_SetAttribute(&game, online_test_row("host"), longer, 0));
    T_STREQ(game.host, "");
    longer[sizeof(game.host) - 1] = '\0'; /* exactly the field less its terminator */
    T_ASSERT(Online_SetAttribute(&game, online_test_row("host"), longer, 0));
    T_EQ(strlen(game.host), sizeof(game.host) - 1);
    T_ASSERT(Online_SetAttribute(&game, online_test_row("name"), "Tab\there\nand\rthere", 0));
    T_STREQ(game.hostname, "Tab here and there");
}

/* The map browser stores maps as Maps\epicwar\<category>\<map>\<file>, past 80 characters (issue #2910): a room takes
 * every path the engine opens. The field was 80 bytes, so such a map's room was never published. */
TEST(online_game, a_room_carries_the_longest_map_path_the_engine_opens) {
    onlineGame_t game = {0};
    PATHSTR path;
    memset(path, 'm', sizeof(path) - 1); path[sizeof(path) - 1] = '\0';
    memcpy(path, "Maps\\epicwar\\", 13), memcpy(path + sizeof(path) - 5, ".w3x", 4);
    T_ASSERT(Online_SetAttribute(&game, online_test_row("map"), path, 0));
    T_STREQ(game.mapname, path);
}
