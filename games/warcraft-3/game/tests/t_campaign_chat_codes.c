#ifdef BZ_TESTS
/* #623. Use the same chat path as Enter, including the absence of chat and confirmations for silent codes. */
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);
void G_TestResetScoreTransition(void);
extern player_t *currentplayer;

static void ccc_say(cstring_t line) {
    G_ClientCommand(G_GetPlayerEntityByNumber(0), 2, (cstring_t[]){ "say", line });
}

static gameClient_t *ccc_host(void) {
    setup_test_world();
    level.mapinfo = NULL;
    gameClient_t *client = G_GetPlayerEntityByNumber(0)->client;
    client->connected = true;
    client->ps.name = "Host";
    client->chat.to = CHAT_TO_UNSET;
    client->chat_cheats = 0;
    memset(&client->message, 0, sizeof(client->message));
    return client;
}

TEST(wc3_campaign_codes, toggle_and_song_have_different_confirmations) {
    mapInfo_t const *saved = level.mapinfo;
    player_t *previous = currentplayer;
    gameClient_t *client = ccc_host();
    wc3MusicState_t music = client->music;
    currentplayer = &client->ps;
    memset(&client->music, 0, sizeof(client->music));
    ccc_say("TenthLevelTaurenChieftain");
    T_ASSERT(!client->message.lines[0].inuse);
    T_STREQ(client->music.current_name, "Sound\\Music\\mp3Music\\PH1.mp3");
    T_EQ(client->music.current_source, WC3_MUSIC_SOURCE_EXPLICIT);
    ccc_say("WhoIsJohnGalt");
    T_NOT_NULL(strstr(client->message.lines[0].text, "Fixture Cheat enabled!"));
    cstring_t path = Test_TempPath("wc3-galt.sav");
    T_ASSERT(WriteGame(path));
    client->chat_cheats = 0;
    T_ASSERT(ReadGame(path));
    remove(path);
    ccc_say("whoisjohngalt");
    T_NOT_NULL(strstr(client->message.lines[0].text, "Fixture Cheat disabled!"));
    client->music = music;
    currentplayer = previous;
    level.mapinfo = saved;
}

static PATHSTR ccc_target;

static void ccc_request(sessionAction_t action, cstring_t arg) {
    T_EQ(action, SESSION_LEVEL);
    strlcpy(ccc_target, arg, sizeof(ccc_target));
}

static bool ccc_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    static char const rows[] =
        "[NightElf]\nMission3=\"Four\",\"Other\",\"Maps\\Campaign\\Other.w3m\"\n"
        "[Human]\nMission3=\"Secret\",\"Crossing\",\"Maps\\Campaign\\Secret.w3m\"\n"
        "Mission4=\"Interlude\",\"Dusts\",\"Maps\\Campaign\\Story.w3m\"\n"
        "Mission5=\"Finale\",\"Movie\",\"Movies\\End.mdl\"\n";
    (void)path;
    if (mode != GAME_ASSET_READ) return false;
    io->size = sizeof(rows) - 1;
    io->bytes = malloc(sizeof(rows));
    memcpy(io->bytes, rows, sizeof(rows));
    return true;
}

TEST(wc3_campaign_codes, motherland_counts_secret_and_interlude_rows_in_a_campaign_only) {
    __typeof__(gi) imports = gi;
    __typeof__(level.setup) setup = level.setup;
    mapInfo_t const *saved = level.mapinfo;
    PATHSTR old_map;
    strlcpy(old_map, level.map_path, sizeof(old_map));
    gameClient_t *client = ccc_host();
    G_TestResetScoreTransition();
    G_ResetScriptSave();
    gi.ResolveMap = NULL;
    gi.RequestSession = ccc_request;
    gi.AccessAsset = ccc_asset;
    gi.MemFree = free;
    ccc_target[0] = 0;
    level.setup.campaign_session = false;
    strlcpy(level.map_path, "Maps\\Custom.w3m", sizeof(level.map_path));
    ccc_say("motherland human 4");
    T_ASSERT(!client->message.lines[0].inuse);
    T_STREQ(ccc_target, "");
    level.setup.campaign_session = true;
    strlcpy(level.map_path, "Maps\\Campaign\\NightElf01.w3m", sizeof(level.map_path));
    ccc_say("motherland human 0");
    ccc_say("motherland human 6");
    ccc_say("motherland unknown 1");
    T_STREQ(ccc_target, "");
    ccc_say("motherland human 4");
    T_STREQ(ccc_target, "Maps\\Campaign\\Secret.w3m");
    G_TestResetScoreTransition();
    ccc_say("motherland Human 5");
    T_STREQ(ccc_target, "Maps\\Campaign\\Story.w3m");
    T_ASSERT(!client->message.lines[0].inuse);
    G_TestResetScoreTransition();
    gi = imports;
    level.setup = setup;
    level.mapinfo = saved;
    strlcpy(level.map_path, old_map, sizeof(level.map_path));
}

TEST(wc3_campaign_codes, multiplayer_passes_all_three_lines_to_chat) {
    mapInfo_t const *saved = level.mapinfo;
    mapInfo_t map = { 0 };
    setup_test_world();
    FOR_LOOP(i, 2) {
        map.players[i].used = true;
        map.players[i].playerType = kPlayerTypeHuman;
    }
    level.mapinfo = &map;
    edict_t *ent = G_GetPlayerEntityByNumber(0);
    T_ASSERT(!G_ChatCheat(ent, "motherland human 4"));
    T_ASSERT(!G_ChatCheat(ent, "whoisjohngalt"));
    T_ASSERT(!G_ChatCheat(ent, "tenthleveltaurenchieftain"));
    level.mapinfo = saved;
}
#endif
