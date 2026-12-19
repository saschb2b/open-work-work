#ifdef BZ_TESTS
/*
 * t_observer_resource_bar.c - an observer's resource bar and upper buttons (issue #556), as 1.29.2 measured them
 * (docs/games/warcraft-3/observers.md): 0/0/0 with the observer's own name while nothing is selected, the selected
 * unit's owner's gold, lumber, food and name once one is, and Quests and Allies disabled. The bar bound each text to
 * the viewer's own stats, so an observer read its own economy whatever it selected and had Allies to press.
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "../player/player_name.h"

void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
bool run_test_jass(cstring_t src);

#define ORB_OBSERVER 2 // player number; the observer, beside players 0 and 1
#define ORB_TEXT 64 // bytes; a resource value, a player's name or a button's click command

/* One console layer as written: gold, lumber, food and upkeep texts (found by their tooltips) and the upper buttons. */
typedef struct {
    struct { uint32_t stat; char text[ORB_TEXT]; } res[4];
    char click[4][ORB_TEXT];
    uint32_t buttons;
} orbLayer_t;

/* The layer being written, and the last one each player's edict was sent with how many sends. */
static struct {
    orbLayer_t cur, sent[ORB_OBSERVER + 1];
    uint32_t unicasts[ORB_OBSERVER + 1];
} orb;

static frameDef_t *orb_frame(uint32_t i) {
    frameDef_t *const frames[4] = { hud.res.ResourceBarGoldText, hud.res.ResourceBarLumberText,
                                    hud.res.ResourceBarSupplyText, hud.res.ResourceBarUpkeepText };
    return frames[i];
}

static void orb_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;

    if (type != PF_UIFRAME || !frame) return;
    if (frame->flags.type == FT_SIMPLEBUTTON && orb.cur.buttons < 4)
        snprintf(orb.cur.click[orb.cur.buttons++], ORB_TEXT, "%s", frame->onclick ? frame->onclick : "");
    /* A written tooltip is the frame's Tip, then a newline and its Ubertip when it has one. */
    FOR_LOOP(i, 4) {
        size_t const len = orb_frame(i)->Tip ? strlen(orb_frame(i)->Tip) : 0;
        if (!len || !frame->tooltip || strncmp(frame->tooltip, orb_frame(i)->Tip, len)) continue;
        if (frame->tooltip[len] && frame->tooltip[len] != '\n') continue;
        orb.cur.res[i].stat = frame->stat;
        snprintf(orb.cur.res[i].text, ORB_TEXT, "%s", frame->text ? frame->text : "");
    }
}

/* A layer's frames precede its unicast, which files them under the recipient. */
static void orb_unicast(edict_t *ent) {
    uint32_t const n = (uint32_t)(ent - g_edicts);
    if (n <= ORB_OBSERVER) orb.sent[n] = orb.cur, orb.unicasts[n]++;
    memset(&orb.cur, 0, sizeof(orb.cur));
}

/* Players 0 and 1 play with their own economies and names, ORB_OBSERVER watches; two humans make Allies live. */
static void orb_seat(void) {
    static char names[3][16] = { "hosty", "guesty", "obsy" };
    mapInfo_t *info;

    reset_entities();
    setup_test_world();
    UI_ResetHud();
    UI_LoadHudConsole();
    info = (mapInfo_t *)level.mapinfo;
    FOR_LOOP(i, MAX_PLAYERS) {
        info->players[i].used = i <= ORB_OBSERVER;
        info->players[i].playerType = kPlayerTypeHuman;
    }
    FOR_LOOP(i, ORB_OBSERVER + 1) {
        gameClient_t *client = game.clients + i;
        g_edicts[i].client = client;
        client->ps.number = i, client->connected = true, client->ps.name = names[i];
        memset(client->ps.stats, 0, sizeof(client->ps.stats));
        client->ps.stats[PLAYERSTATE_OBSERVER] = i == ORB_OBSERVER;
        client->resourcebar.gold = -1;
    }
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 750;
    game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 500;
    game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 150;
    game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 5;
    game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 12;
    /* The observer's own stats are not what it shows: 1.29.2's observer read 0/0/0 with nothing selected. */
    game.clients[ORB_OBSERVER].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 300;
}

static void orb_end(void) {
    FOR_LOOP(i, ORB_OBSERVER + 1) game.clients[i].ps.stats[PLAYERSTATE_OBSERVER] = 0, game.clients[i].ps.name = NULL;
}

/* What `write` sends: the per-frame refresh of every bar (the observer's last, as client slot 2) or player 0's. */
static void orb_capture(void (*write)(void)) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;

    memset(&orb, 0, sizeof(orb));
    gi.Write = orb_write, gi.unicast = orb_unicast;
    write();
    gi.Write = old_write, gi.unicast = old_unicast;
}

static void orb_refresh_all(void) { G_UpdateClientResourceBars(); }
static void orb_write_player0(void) {
    UI_WriteStart(LAYER_CONSOLE);
    UI_WriteConsoleBackdrop(game.clients, 0, 0);
    UI_WriteEnd(&g_edicts[0]);
}

static edict_t *orb_unit(uint32_t player) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 96.0f + 64.0f * player, 96.0f);
    T_NOT_NULL(ent);
    if (ent) ent->s.player = player, ent->health.value = ent->health.max_value = 100.0f;
    return ent;
}

TEST(wc3_observer_resource_bar, an_observer_with_nothing_selected_reads_zeroes_and_its_own_name) {
    color32_t const white = COLOR32_WHITE;
    orbLayer_t const *obs = &orb.sent[ORB_OBSERVER];

    orb_seat();
    orb_capture(orb_refresh_all);
    T_EQ(orb.unicasts[ORB_OBSERVER], 1u);
    FOR_LOOP(i, 3) {
        T_EQ(obs->res[i].stat, 0u);
        T_STREQ(obs->res[i].text, "0");
    }
    T_STREQ(obs->res[3].text, "obsy");
    T_ASSERT(!memcmp(&hud.res.ResourceBarUpkeepText->Font.Color, &white, sizeof(white)));
    orb_end();
}

TEST(wc3_observer_resource_bar, an_observer_reads_the_selected_units_owner) {
    orbLayer_t const *obs = &orb.sent[ORB_OBSERVER];
    edict_t *own0, *own1;

    orb_seat();
    own0 = orb_unit(0), own1 = orb_unit(1);
    if (!own0 || !own1) return orb_end();
    orb_capture(orb_refresh_all);
    G_SelectEntity(&game.clients[ORB_OBSERVER], own1);
    orb_capture(orb_refresh_all);
    T_EQ(orb.unicasts[ORB_OBSERVER], 1u);
    T_STREQ(obs->res[0].text, "500");
    T_STREQ(obs->res[1].text, "150");
    T_STREQ(obs->res[2].text, "5/12");
    T_STREQ(obs->res[3].text, "guesty");
    /* Player 1 earns: the observer's bar follows without a selection change. */
    game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 160;
    orb_capture(orb_refresh_all);
    T_EQ(orb.unicasts[ORB_OBSERVER], 1u);
    T_STREQ(obs->res[1].text, "160");
    /* Another player's unit with the same lumber and food still changes the bar: gold and the name differ. */
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 160;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 5;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 12;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 500;
    G_DeselectEntity(&game.clients[ORB_OBSERVER], own1);
    G_SelectEntity(&game.clients[ORB_OBSERVER], own0);
    orb_capture(orb_refresh_all);
    T_EQ(orb.unicasts[ORB_OBSERVER], 1u);
    T_STREQ(obs->res[3].text, "hosty");
    orb_end();
}

/* A player's bar stays bound to its own replicated stats, and its Quests (a quest exists) and Allies (two humans)
 * stay live; the observer's are disabled. */
TEST(wc3_observer_resource_bar, a_players_bar_keeps_its_own_stats_and_an_observer_has_no_quests_or_allies) {
    orbLayer_t const *obs = &orb.sent[ORB_OBSERVER], *own = &orb.sent[0];

    orb_seat();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n  call CreateQuest()\nendfunction\n"));
    orb_capture(orb_write_player0);
    T_STREQ(own->click[0], hud.upper_cmds[0]);
    T_EQ(own->res[0].stat, (uint32_t)PLAYERSTATE_RESOURCE_GOLD);
    T_EQ(own->res[1].stat, (uint32_t)PLAYERSTATE_RESOURCE_LUMBER);
    T_EQ(own->res[2].stat, (uint32_t)PLAYERSTATE_RESOURCE_FOOD_USED);
    T_EQ(own->buttons, 4u);
    T_STREQ(own->click[2], hud.upper_cmds[2]);
    orb_capture(orb_refresh_all);
    T_EQ(obs->buttons, 4u);
    T_STREQ(obs->click[0], "");
    T_STREQ(obs->click[1], hud.upper_cmds[1]);
    T_STREQ(obs->click[2], "");
    T_STREQ(obs->click[3], hud.upper_cmds[3]);
    orb_end();
}

/* The name the bar shows is the one the map load gives: a lobby observer sits on a slot that spawns nothing (type
 * none), on the map's own row or one past the map's players, and keeps its lobby name; an empty slot is "Player N".
 * A LAN game's observer was "Player 2" when every type-none slot was named so. */
TEST(wc3_observer_resource_bar, a_lobby_observer_keeps_its_lobby_name) {
    mapPlayer_t const on_row = { .used = true, .playerType = kPlayerTypeNone, .lobbyObserver = true };
    mapPlayer_t const past = { .playerType = kPlayerTypeNone, .lobbyObserver = true };
    mapPlayer_t const open = { .used = true, .playerType = kPlayerTypeNone };
    gameClient_t *client = &game.clients[ORB_OBSERVER];
    char expected[64];

    setup_test_world();
    client->ps.number = 1;
    G_PlayerSlotName(client, &on_row, "Guest1");
    T_STREQ(client->jass.name, "Guest1");
    client->ps.number = 6;
    G_PlayerSlotName(client, &past, "obsy");
    T_STREQ(client->jass.name, "obsy");
    G_PlayerSlotName(client, &open, "Open");
    snprintf(expected, sizeof(expected), "%s 7", UI_GetString("PLAYER"));
    T_STREQ(client->jass.name, expected);
    client->ps.number = ORB_OBSERVER, client->jass.name[0] = '\0';
}

#endif
