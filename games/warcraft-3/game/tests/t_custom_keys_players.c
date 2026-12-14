#ifdef BZ_TESTS
/* Each player's own CustomKeys.txt (#724). In 1.29.2 every machine read its own file, so a LAN guest's card followed
 * the guest's file. Here the host's game authors every card: each client sends its file before begin (clc_user_text,
 * client/cl_user_text.c) and the game keeps one set per player. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t source);

#define CKP_HALL MAKEFOURCC('h','t','o','w')

typedef struct {
    gameClient_t *ui_client;
    edict_t *halls[2]; /* player 0's and player 1's Town Hall */
} ckpFix_t;

/* Two players, each with a Town Hall and a client; neither has sent a file. */
static ckpFix_t CKP_Setup(void) {
    ckpFix_t f = { .ui_client = ui_current_client };
    reset_entities(); setup_test_world();
    G_ResetCustomKeys();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "    call CreateUnit(Player(0), 'htow', 0.0, 0.0, 270.0)\n"
                           "    call CreateUnit(Player(1), 'htow', 1024.0, 0.0, 270.0)\n"
                           "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == CKP_HALL) f.halls[ent->s.player == 1] = ent;
    T_ASSERT(f.halls[0] && f.halls[1]);
    FOR_LOOP(i, 2) g_edicts[i].client = &game.clients[i], game.clients[i].ps.number = i;
    return f;
}

static void CKP_Teardown(ckpFix_t const *f) {
    ui_current_client = f->ui_client;
    G_ResetCustomKeys();
    FOR_LOOP(i, 2) g_edicts[i].client = NULL;
    reset_entities(); setup_test_world();
}

/* The Peasant button of a player's own Town Hall, as that player's card shows it. */
static gameCommandButton_t CKP_Peasant(ckpFix_t const *f, uint32_t player) {
    gameCommandButton_t button = { 0 };
    ui_current_client = &game.clients[player];
    T_ASSERT(f->halls[player] && G_BuildCommandButton(f->halls[player], "hpea", false, 0, &button));
    return button;
}

TEST(wc3_custom_keys_players, each_player_sees_their_own_file) {
    ckpFix_t f = CKP_Setup();
    gameCommandButton_t b;
    if (f.halls[0] && f.halls[1]) {
        globals.ClientUserText(&g_edicts[0], "[hpea]\nHotkey=Z\n");
        globals.ClientUserText(&g_edicts[1], "[hpea]\nHotkey=Y\nButtonpos=0,2\n");
        b = CKP_Peasant(&f, 0);
        T_EQ(b.hotkey, 'Z');
        b = CKP_Peasant(&f, 1);
        T_EQ(b.hotkey, 'Y'); T_EQ(b.x, 0); T_EQ(b.y, 2);
    }
    CKP_Teardown(&f);
}

/* A client whose option is off sends nothing, one whose option is on without a file an empty text: both cards keep the
 * data's, and the in-game Options row says Off and On. */
TEST(wc3_custom_keys_players, a_player_without_a_file_keeps_the_data) {
    ckpFix_t f = CKP_Setup();
    if (f.halls[0] && f.halls[1]) {
        gameCommandButton_t const data = CKP_Peasant(&f, 1);
        gameCommandButton_t now;
        globals.ClientUserText(&g_edicts[0], "[hpea]\nHotkey=Z\n");
        now = CKP_Peasant(&f, 1);
        T_EQ(now.hotkey, data.hotkey); T_EQ(now.x, data.x); T_EQ(now.y, data.y);
        T_ASSERT(G_CustomKeysOn(&game.clients[0]));
        T_ASSERT(!G_CustomKeysOn(&game.clients[1]));
        globals.ClientUserText(&g_edicts[1], "");
        now = CKP_Peasant(&f, 1);
        T_EQ(now.hotkey, data.hotkey);
        T_ASSERT(G_CustomKeysOn(&game.clients[1]));
    }
    CKP_Teardown(&f);
}

/* A map load forgets every player's file: each client sends its own again before begin. */
TEST(wc3_custom_keys_players, a_map_load_forgets_every_players_file) {
    ckpFix_t f = CKP_Setup();
    if (f.halls[0]) {
        gameCommandButton_t const data = CKP_Peasant(&f, 0);
        globals.ClientUserText(&g_edicts[0], "[hpea]\nHotkey=Z\n");
        T_EQ(CKP_Peasant(&f, 0).hotkey, 'Z');
        G_ResetCustomKeys();
        T_EQ(CKP_Peasant(&f, 0).hotkey, data.hotkey);
        T_ASSERT(!G_CustomKeysOn(&game.clients[0]));
    }
    CKP_Teardown(&f);
}

#endif
