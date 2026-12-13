#ifdef BZ_TESTS
/*
 * t_chat_dialog.c — the Messaging dialog (F12, the Chat button) of a LAN game, as 1.29.2 shows it
 * (docs/games/warcraft-3/chat.md, issue #571): a radio button for each target with Enter's checked, each running
 * `chatto`; the Send to Player popup listing the other humans who play; the chat history; an observer's dialog taking
 * only the observers; and the Message Log instead in a single-player game.
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

#define CD_PLAYERS 5 // players; host 0 and ally 1 against human 2 and computer 3, observer 4 watching
#define CD_OBSERVER 4 // player number; the lobby's observer
#define CD_HOST "|cfff80402Host|r" // Host's chat name: player 0 in the default palette's red

static mapInfo_t const *cd_saved_mapinfo;
static mapInfo_t cd_info;
static char cd_names[CD_PLAYERS][16] = { "Host", "Ally", "Foe", "Computer", "Obs" };
static uint32_t cd_state, cd_window, cd_flags;
static __typeof__(gi.Write) cd_old_write;
static __typeof__(gi.unicast) cd_old_unicast;

/* The last svc_window open's id and flags (byte svc_window, byte UI_WINDOW_OPEN, long id, long class, long flags). */
static void cd_write(pfWriteType_t type, void const *data) {
    int32_t const value = type == PF_BYTE || type == PF_LONG ? *(int32_t const *)data : -1;
    if (cd_state == 0) cd_state = type == PF_BYTE && value == svc_window;
    else if (cd_state == 1) cd_state = type == PF_BYTE && value == UI_WINDOW_OPEN ? 2 : 0;
    else if (cd_state == 2) cd_window = (uint32_t)value, cd_state = 3;
    else if (cd_state == 3) cd_state = 4;
    else cd_flags = (uint32_t)value, cd_state = 0;
}
static void cd_unicast(edict_t *ent) { (void)ent; }

/* A LAN 2v2 (host and a human ally against a human and its computer ally) with an observer, or with `single` a
 * single-player game: the host against computers. */
static void cd_seat(bool single) {
    setup_test_world();
    cd_saved_mapinfo = level.mapinfo;
    memset(&cd_info, 0, sizeof(cd_info));
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, CD_PLAYERS) {
        gameClient_t *client = game.clients + i;
        mapPlayer_t *slot = cd_info.players + i;
        bool const human = i == 0 || (!single && (i == 1 || i == 2));
        slot->used = !single || i != CD_OBSERVER;
        slot->lobbyObserver = !single && i == CD_OBSERVER;
        slot->playerType = human ? kPlayerTypeHuman : slot->lobbyObserver ? kPlayerTypeNone : kPlayerTypeComputer;
        memset(&client->message, 0, sizeof(client->message));
        memset(&client->message_log, 0, sizeof(client->message_log));
        client->mapplayer = cd_info.players + i;
        client->ps.number = i, client->ps.color = i, client->ps.name = cd_names[i];
        client->connected = human || slot->lobbyObserver;
        client->chat.to = CHAT_TO_UNSET, client->chat.player = 0;
        client->ps.stats[PLAYERSTATE_OBSERVER] = slot->lobbyObserver;
    }
    level.mapinfo = &cd_info;
    FOR_LOOP(a, 4) FOR_LOOP(b, 4) if (a != b && (a < 2) == (b < 2)) level.alliances[a][b] |= 1u << ALLIANCE_PASSIVE;
    cd_old_write = gi.Write, cd_old_unicast = gi.unicast;
    gi.Write = cd_write, gi.unicast = cd_unicast;
    cd_state = cd_window = cd_flags = 0;
}

static void cd_end(void) {
    gi.Write = cd_old_write, gi.unicast = cd_old_unicast;
    level.mapinfo = cd_saved_mapinfo;
    FOR_LOOP(i, CD_PLAYERS) {
        gameClient_t *client = game.clients + i;
        client->ps.stats[PLAYERSTATE_OBSERVER] = 0, client->mapplayer = NULL, client->chat.to = CHAT_TO_UNSET;
    }
    memset(level.alliances, 0, sizeof(level.alliances));
}

static void cd_command(uint32_t player, uint32_t argc, cstring_t argv[]) {
    G_ClientCommand(G_GetPlayerEntityByNumber(player), argc, argv);
}

static cstring_t cd_title(void) { return UI_PopupTitleTextFrame(hud.chat.ChatPlayerMenu)->Text; }

/* The Chat button (its "log" command, F12's) opens the Messaging dialog with Enter's target checked. Each radio button
 * runs chatto; Send to Player's names the player its popup shows, the popup lists the other humans who play (never
 * the computer, never the observer) with each row's player number after a tab, and a pick runs `chatto player N`. */
TEST(wc3_chat_dialog, chat_button_opens_messaging_with_enter_target_checked) {
    frameDef_t *menu;
    cd_seat(false);
    cd_command(0, 1, (cstring_t[]){ "log" });
    T_EQ(cd_window, BZ_WC3_WINDOW_CHAT);
    T_ASSERT(cd_flags & UI_WINDOW_MODAL);
    T_ASSERT(cd_flags & UI_WINDOW_NO_PAUSE);
    T_ASSERT(!hud.chat.ChatPlayerRadioButton->CheckBox.Checked);
    T_ASSERT(hud.chat.ChatAlliesRadioButton->CheckBox.Checked);
    T_ASSERT(!hud.chat.ChatObserversRadioButton->CheckBox.Checked);
    T_ASSERT(!hud.chat.ChatEveryoneRadioButton->CheckBox.Checked);
    T_STREQ(hud.chat.ChatPlayerRadioButton->OnClick, "chatto player 1");
    T_STREQ(hud.chat.ChatAlliesRadioButton->OnClick, "chatto allies");
    T_STREQ(hud.chat.ChatObserversRadioButton->OnClick, "chatto observers");
    T_STREQ(hud.chat.ChatEveryoneRadioButton->OnClick, "chatto all");
    menu = UI_PopupMenuFrame(hud.chat.ChatPlayerMenu);
    T_NOT_NULL(menu);
    T_EQ(menu->Menu.ItemCount, 2u);
    T_STREQ(menu->Menu.Items[0].text, "Ally\t1");
    T_STREQ(menu->Menu.Items[1].text, "Foe\t2");
    T_STREQ(hud.chat.ChatPlayerMenu->OnClick, UI_WINDOW_COMMAND_POPUP_PREFIX "chatto player");
    T_STREQ(cd_title(), "Ally");
    T_STREQ(hud.chat.ChatAcceptButton->OnClick, UI_WINDOW_CLOSE_NOTIFY_ACTION);
    cd_end();
}

/* A pick sets Enter's target and authors the open dialog again (a refresh, dropped by a client without it open). */
TEST(wc3_chat_dialog, a_pick_sets_enter_target_and_refreshes_the_dialog) {
    cd_seat(false);
    cd_command(0, 1, (cstring_t[]){ "log" });
    cd_window = cd_flags = 0;
    cd_command(0, 3, (cstring_t[]){ "chatto", "player", "2" });
    T_EQ(game.clients[0].chat.to, (uint8_t)CHAT_TO_PLAYER);
    T_EQ(cd_window, BZ_WC3_WINDOW_CHAT);
    T_ASSERT(cd_flags & UI_WINDOW_REFRESH);
    T_ASSERT(hud.chat.ChatPlayerRadioButton->CheckBox.Checked);
    T_ASSERT(!hud.chat.ChatAlliesRadioButton->CheckBox.Checked);
    T_STREQ(hud.chat.ChatPlayerRadioButton->OnClick, "chatto player 2");
    T_STREQ(cd_title(), "Foe");
    cd_command(0, 2, (cstring_t[]){ "chatto", "all" });
    T_ASSERT(hud.chat.ChatEveryoneRadioButton->CheckBox.Checked);
    T_ASSERT(!hud.chat.ChatPlayerRadioButton->CheckBox.Checked);
    cd_end();
}

/* An observer's dialog takes only the observers: the other buttons and the popup are disabled and run nothing. */
TEST(wc3_chat_dialog, an_observer_may_only_pick_the_observers) {
    cd_seat(false);
    cd_command(CD_OBSERVER, 1, (cstring_t[]){ "log" });
    T_EQ(cd_window, BZ_WC3_WINDOW_CHAT);
    T_ASSERT(hud.chat.ChatObserversRadioButton->CheckBox.Checked);
    T_STREQ(hud.chat.ChatObserversRadioButton->OnClick, "chatto observers");
    T_ASSERT(!hud.chat.ChatObserversRadioButton->disabled);
    T_STREQ(hud.chat.ChatPlayerRadioButton->OnClick, "");
    T_STREQ(hud.chat.ChatAlliesRadioButton->OnClick, "");
    T_STREQ(hud.chat.ChatEveryoneRadioButton->OnClick, "");
    T_STREQ(hud.chat.ChatPlayerMenu->OnClick, "");
    T_ASSERT(hud.chat.ChatAlliesRadioButton->disabled);
    T_ASSERT(hud.chat.ChatPlayerMenu->disabled);
    cd_end();
}

/* 1.29.2's host against a computer with an observer watching: no other human plays, so Send to Player and its empty
 * popup are greyed while Allies, Observers and Everyone stay enabled, Everyone checked (no ally). */
TEST(wc3_chat_dialog, no_other_human_greys_send_to_player) {
    cd_seat(false);
    cd_info.players[1].playerType = cd_info.players[2].playerType = kPlayerTypeComputer;
    game.clients[1].connected = game.clients[2].connected = false;
    memset(level.alliances, 0, sizeof(level.alliances));
    T_ASSERT(!G_IsSinglePlayer());
    cd_command(0, 1, (cstring_t[]){ "log" });
    T_EQ(cd_window, BZ_WC3_WINDOW_CHAT);
    T_ASSERT(hud.chat.ChatEveryoneRadioButton->CheckBox.Checked);
    T_ASSERT(hud.chat.ChatPlayerRadioButton->disabled);
    T_ASSERT(hud.chat.ChatPlayerMenu->disabled);
    T_EQ(UI_PopupMenuFrame(hud.chat.ChatPlayerMenu)->Menu.ItemCount, 0u);
    T_ASSERT(!hud.chat.ChatAlliesRadioButton->disabled);
    T_ASSERT(!hud.chat.ChatObserversRadioButton->disabled);
    T_ASSERT(!hud.chat.ChatEveryoneRadioButton->disabled);
    cd_end();
}

/* The history shows what the player was told, oldest first, one line each; a single-player game opens the Log. */
TEST(wc3_chat_dialog, history_lists_the_lines_and_single_player_keeps_the_log) {
    cd_seat(false);
    cd_command(0, 2, (cstring_t[]){ "say", "push mid" });
    cd_command(0, 2, (cstring_t[]){ "say_all", "gg" });
    cd_command(0, 1, (cstring_t[]){ "log" });
    T_STREQ(hud.chat.ChatHistoryDisplay->Text,
            "[Fixture Allies] " CD_HOST ": push mid|n[Fixture All] " CD_HOST ": gg");
    cd_end();

    /* The fixture has no LogDialog.fdf, so the Log writes nothing here; what matters is no Messaging dialog. */
    cd_seat(true);
    T_ASSERT(G_IsSinglePlayer());
    cd_command(0, 1, (cstring_t[]){ "log" });
    T_NE(cd_window, BZ_WC3_WINDOW_CHAT);
    cd_command(0, 2, (cstring_t[]){ "chatto", "all" });
    T_NE(cd_window, BZ_WC3_WINDOW_CHAT);
    cd_end();
}
#endif
