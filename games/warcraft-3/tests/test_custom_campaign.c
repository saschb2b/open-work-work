/*
 * test_custom_campaign.c — a custom campaign (.w3n, #575) played through SV_Map in the engine binary.
 *
 * Campaigns/Duo.w3n comes from tools/wc3fixturegen.py (kind campaign) and lies in the data folder as a player's
 * Campaigns folder holds it: war3campaign.w3f with two buttons, the first shown and the second hidden at first,
 * war3campaign.w3u giving the Footman 444 hit points, and the maps One.w3m and Two.w3m, neither with object data of
 * its own. One places a Footman, reads both buttons, shows the second, puts what it saw into player 0's gold and
 * names "Two.w3m" as its next level; Two puts what it sees into the gold. docs/games/warcraft-3/file-docs/w3n.md.
 *
 * The process_ prefix keeps it out of `*` runs: a launch replaces the game state the in-engine wc3_* tests share.
 */
#include "client/client.h"
#include "server/server.h"
#include "server/game.h"
#include "shared/test.h"
#include "games/warcraft-3/common/w3_campaign.h"

uint32_t G_TestUnits(uint32_t class_id, float *health, float *max);
bool G_TestLaunchedGold(uint32_t number, uint32_t *gold);

/* The engine's own user folder, which test_home.c makes this process's: the per-test reset leaves the game only a
 * save-slot hook (t_utils.c), and the buttons a campaign's maps unlock are kept in the user folder. */
static bool campaign_user_storage(gameStorageKind_t kind, gameStorageAccess_t access, cstring_t name, string_t out,
                                  uint32_t size) {
    if (kind != GAME_STORAGE_USER || access == GAME_STORAGE_PROBE || !out || !size) return false;
    FS_UserPath(name, out, size);
    return out[0] != '\0';
}

TEST(process_custom_campaign, plays_its_maps_with_its_objects_and_keeps_what_they_unlock) {
    PATHSTR file;
    w3nButtons_t buttons;
    sessionRequest_t next = { 0 };
    float health = 0, max = 0;
    uint32_t gold = 0;

    __typeof__(gi.StoragePath) old_storage = gi.StoragePath;
    FS_UserPath("campaign-Duo.w3n.txt", file, sizeof(file));
    remove(file); /* a campaign never played */
    gi.StoragePath = campaign_user_storage;
    Cvar_Set("wc3_load_units_from_map_data", "1");
    SV_Map("Campaigns\\Duo.w3n\\One.w3m");
    Cvar_Set("wc3_load_units_from_map_data", "0");
    T_EQ(sv.state, ss_game);
    /* the campaign's object data under the map's, which has none */
    T_EQ(G_TestUnits(MAKEFOURCC('h', 'f', 'o', 'o'), &health, &max), 1u);
    T_ASSERT(max == 444 && health == 444);
    /* 1000, +1 button 0 shown as authored, +4 button 1 shown once the script showed it; never +2: hidden before */
    T_ASSERT(G_TestLaunchedGold(0, &gold));
    T_EQ(gold, 1005u);
    T_ASSERT(W3N_LoadButtons(file, &buttons));
    T_EQ(buttons.state[1], W3N_BUTTON_SHOWN);
    T_EQ(buttons.state[0], W3N_BUTTON_AUTHORED);
    /* ChangeLevel("Two.w3m") is the campaign's second map, not a map of that name outside it */
    T_ASSERT(SV_TakeSessionTransition(&next));
    T_EQ(next.type, SESSION_LEVEL);
    T_STREQ(next.arg, "Campaigns\\Duo.w3n\\Two.w3m");
    SV_Map(next.arg);
    T_EQ(sv.state, ss_game);
    /* 2000, +1 button 0, +2 button 1: what map one unlocked is still there, read back from the player's folder */
    T_ASSERT(G_TestLaunchedGold(0, &gold));
    T_EQ(gold, 2003u);
    gi.StoragePath = old_storage;
}
