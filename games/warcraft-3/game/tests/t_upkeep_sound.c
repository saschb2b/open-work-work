#ifdef BZ_TESTS
#include "t_utils.h"
#include "../hud/hud_local.h"

enum { UPKEEP_TEST_CUE = 41 };
static unsigned upkeep_plays[2];
static unsigned upkeep_wrong_recipient;

static char const upkeep_test_script[] =
    "function ChangeFood takes integer seat, integer food returns nothing\n"
    "    call SetPlayerState(Player(seat), PLAYER_STATE_RESOURCE_FOOD_USED, food)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n";

static int upkeep_sound_index(cstring_t path, cstring_t alias) {
    return !strcmp(path, "TestUI\\Sounds\\upkeep.wav") && !strcmp(alias, "UpkeepLevel#0") ? UPKEEP_TEST_CUE : 0;
}

static void upkeep_emit(vec3_t const *origin, edict_t *ent, int channel, int index, float gain, float attenuation,
                        float offset, soundPolicy_t const *policy) {
    if (index != UPKEEP_TEST_CUE) return;
    if (origin || attenuation || channel != (CHAN_OWNER | CHAN_RELIABLE) || !ent || !ent->client ||
        ent->client->ps.number >= 2) {
        upkeep_wrong_recipient++;
        return;
    }
    upkeep_plays[ent->client->ps.number]++;
}

static void upkeep_test_set_food(int seat, int food) {
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "ChangeFood"));
    jass_pushinteger(level.vm, seat);
    jass_pushinteger(level.vm, food);
    jass_call(level.vm, 2);
}

static void upkeep_test_settle_food(int seat, int food) {
    upkeep_test_set_food(seat, food);
    G_UpdateClientResourceBars();
}

TEST(wc3_upkeep_sound, tier_edges_ring_for_only_the_affected_player) {
    gameTestMedia_t const media = game_test_media;
    slkTestData_t *rows = parse_slk_string(
        "C;Y1;X1;K\"SoundLabel\"\nC;X2;K\"FileNames\"\nC;X3;K\"DirectoryBase\"\nC;X4;K\"Volume\"\n"
        "C;Y2;X1;K\"UpkeepLevel\"\nC;X2;K\"upkeep.wav\"\nC;X3;K\"TestUI\\Sounds\\\"\nC;X4;K80\nE\n");
    slkTestData_t *previous = G_SetSLKRows("UISounds", rows);
    reset_entities();
    setup_test_world();
    UI_ResetHud();
    game.clients[0].connected = game.clients[1].connected = true;
    game_test_media.SoundIndexAlias = upkeep_sound_index;
    game_test_media.SoundPolicy = upkeep_emit;
    upkeep_plays[0] = upkeep_plays[1] = upkeep_wrong_recipient = 0;
    T_ASSERT(run_test_jass(upkeep_test_script));

    upkeep_test_set_food(0, 49);
    upkeep_test_settle_food(0, 50);
    T_EQ(upkeep_plays[0], 0u);
    upkeep_test_settle_food(0, 51);
    T_EQ(upkeep_plays[0], 1u);
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_GOLD_UPKEEP_RATE], 70u);
    upkeep_test_settle_food(0, 80);
    T_EQ(upkeep_plays[0], 1u);
    upkeep_test_settle_food(0, 81);
    T_EQ(upkeep_plays[0], 2u);
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_GOLD_UPKEEP_RATE], 40u);
    upkeep_test_settle_food(0, 81);
    T_EQ(upkeep_plays[0], 2u);
    upkeep_test_settle_food(0, 80);
    T_EQ(upkeep_plays[0], 3u);
    upkeep_test_settle_food(0, 50);
    T_EQ(upkeep_plays[0], 4u);
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_GOLD_UPKEEP_RATE], 100u);
    T_EQ(upkeep_plays[1], 0u);

    upkeep_test_settle_food(1, 51);
    T_EQ(upkeep_plays[0], 4u);
    T_EQ(upkeep_plays[1], 1u);
    edict_t *worker = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0.0f, 0.0f);
    worker->s.player = 0;
    G_SetUnitFoodUsed(worker, 1);
    G_SetUnitFoodUsed(worker, 1);
    G_UpdateClientResourceBars();
    T_EQ(upkeep_plays[0], 5u);
    G_ClearUnitFood(worker);
    G_UpdateClientResourceBars();
    T_EQ(upkeep_plays[0], 6u);
    T_EQ(upkeep_plays[1], 1u);
    T_EQ(upkeep_wrong_recipient, 0u);

    upkeep_test_set_food(0, 51);
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_GOLD_UPKEEP_RATE], 70u);
    upkeep_test_set_food(0, 50);
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_GOLD_UPKEEP_RATE], 100u);
    G_UpdateClientResourceBars();
    T_EQ(upkeep_plays[0], 7u);
    G_UpdateClientResourceBars();
    T_EQ(upkeep_plays[0], 7u);

    game_test_media = media;
    G_SetSLKRows("UISounds", previous);
    free_slk_rows(rows);
}

static char upkeep_notice_written[64];
static char upkeep_notice_by_player[2][64];
static uint8_t upkeep_notice_alpha;
static uint8_t upkeep_notice_alpha_by_player[2];
static unsigned upkeep_notice_count;
static int upkeep_layer;
static bool upkeep_layer_next;

static void upkeep_notice_write(pfWriteType_t type, void const *data) {
    if (type == PF_BYTE && upkeep_layer_next) {
        upkeep_layer = *(int32_t const *)data;
        upkeep_layer_next = false;
        return;
    }
    if (type == PF_BYTE && *(int32_t const *)data == svc_layout) {
        upkeep_layer_next = true;
        upkeep_notice_written[0] = '\0';
        upkeep_notice_count = 0;
        upkeep_notice_alpha = 0;
        return;
    }
    if (type != PF_UIFRAME || upkeep_layer != LAYER_CONSOLE) return;
    uiFrame_t const *frame = data;
    if (frame->flags.type != FT_STRING || frame->size.width != UI_BASE_WIDTH || !frame->text) return;
    strlcpy(upkeep_notice_written, frame->text, sizeof(upkeep_notice_written));
    upkeep_notice_alpha = frame->color.a;
    upkeep_notice_count++;
}

static void upkeep_notice_unicast(edict_t *ent) {
    if (upkeep_layer == LAYER_CONSOLE && ent && ent->client && ent->client->ps.number < 2) {
        T_ASSERT(upkeep_notice_count <= 1);
        strlcpy(upkeep_notice_by_player[ent->client->ps.number], upkeep_notice_written, sizeof(upkeep_notice_written));
        upkeep_notice_alpha_by_player[ent->client->ps.number] = upkeep_notice_alpha;
    }
    upkeep_layer = -1;
    upkeep_layer_next = false;
}

TEST(wc3_upkeep_sound, localized_notice_replaces_and_expires_independently_of_chat) {
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.unicast) const unicast = gi.unicast;
    stbIniCache_t const previous_skin = game.config.map_skin;
    stbIniCache_t skin = {0};
    T_ASSERT(Stb_IniCacheLoadBuffer(&skin,
        "[FrameDef]\nUPKEEP_LOW=|Cffffff00Niedrige Kosten\nUPKEEP_HIGH=|Cffff0000Hohe Kosten\n"));
    game.config.map_skin = skin;
    reset_entities();
    setup_test_world();
    UI_ResetHud();
    UI_LoadHudConsole();
    game.clients[0].connected = game.clients[1].connected = true;
    memset(upkeep_notice_by_player, 0, sizeof(upkeep_notice_by_player));
    upkeep_layer = -1;
    gi.Write = upkeep_notice_write;
    gi.unicast = upkeep_notice_unicast;
    T_ASSERT(run_test_jass(upkeep_test_script));

    level.time = 1000;
    upkeep_test_settle_food(0, 51);
    T_STREQ(upkeep_notice_by_player[0], "|Cffffff00Niedrige Kosten");
    T_STREQ(upkeep_notice_by_player[1], "");
    level.time += 1500;
    upkeep_test_settle_food(0, 81);
    T_STREQ(upkeep_notice_by_player[0], "|Cffff0000Hohe Kosten");
    UI_ShowText(&g_edicts[0], NULL, "Plain text, one line", 4.0f);
    level.time += 1500;
    upkeep_test_settle_food(0, 82);
    T_STREQ(upkeep_notice_by_player[0], "|Cffff0000Hohe Kosten");
    T_STREQ(game.clients[0].message.lines[0].text, "Plain text, one line");
    upkeep_test_settle_food(1, 51);
    T_STREQ(upkeep_notice_by_player[0], "|Cffff0000Hohe Kosten");
    T_STREQ(upkeep_notice_by_player[1], "|Cffffff00Niedrige Kosten");
    level.time = 12500; /* The high notice began at 2500. */
    G_UpdateClientResourceBars();
    T_EQ(upkeep_notice_alpha_by_player[0], 255u);
    level.time = 14000;
    G_UpdateClientResourceBars();
    T_EQ(upkeep_notice_alpha_by_player[0], 127u);
    T_EQ(upkeep_notice_alpha_by_player[1], 255u);
    level.time = 15500;
    G_UpdateClientResourceBars();
    T_STREQ(upkeep_notice_by_player[0], "");
    T_STREQ(upkeep_notice_by_player[1], "|Cffffff00Niedrige Kosten");
    level.time = 17000;
    G_UpdateClientResourceBars();
    T_STREQ(upkeep_notice_by_player[0], "");
    T_STREQ(upkeep_notice_by_player[1], "");

    gi.Write = write;
    gi.unicast = unicast;
    UI_ResetHud();
    game.config.map_skin = previous_skin;
    Stb_IniCacheFree(&skin);
}
#endif
