/*
 * cl_mute.c — the players this player has muted for good, by name (#2970, docs/games/warcraft-3/chat.md#mute).
 *
 * What the game itself hides (Warcraft III's /squelch) ends with the game. "/mute NAME", typed into the chat of a game
 * or a lobby, or "mute NAME" at the console, also keeps the name here, in cl_muted_players, and every later game starts
 * with the player of that name hidden. The list stays on this machine: the server's game writes the chat each machine
 * shows, so it is told whom to hide, but only of those who play. On a LAN nothing but the name tells players apart, so
 * whoever takes a muted name is hidden, and one who takes another is heard again.
 */
#include "client.h"
#include "cl_replay.h"
#include "common/mute_list.h"

/* Whether the lobby's slot is another player of that name: a human who is there, or a computer. Not a co-op partner on
 * one's own map player: the game hides a map player's lines, and one's own would go with them. */
static bool mute_plays(lobbyState_t const *lobby, uint32_t i, cstring_t name, size_t length) {
    lobbySlot_t const *slot = &lobby->slots[i];
    bool const there = slot->type == LOBBY_SLOT_COMPUTER || (slot->type == LOBBY_SLOT_HUMAN && slot->occupied);
    if (!there || i == lobby->local_slot || strlen(slot->name) != length || strncasecmp(slot->name, name, length)) return false;
    return lobby->local_slot >= lobby->slot_count || slot->map_player != lobby->slots[lobby->local_slot].map_player;
}

/* The first slot from `i` on with a player of the name, as two may share one; MAX_PLAYERS without one or a lobby. */
static uint32_t mute_next(uint32_t i, cstring_t name, size_t length) {
    lobbyState_t const *lobby = CL_RecordedLobby();
    for (; lobby->active && i < lobby->slot_count; i++) if (mute_plays(lobby, i, name, length)) return i;
    return MAX_PLAYERS;
}

/* "mute <player> <0|1> <name>" for each player of the name. It goes by the number, since a map's script may have renamed
 * them. Returns whether there was one. */
static bool mute_tell(cstring_t name, size_t length, bool on) {
    bool told = false;
    for (uint32_t i = 0; (i = mute_next(i, name, length)) < MAX_PLAYERS; i++, told = true) {
        uint32_t const player = CL_RecordedLobby()->slots[i].map_player;
        MSG_WriteByte(&cls.netchan.message, clc_stringcmd);
        SZ_Printf(&cls.netchan.message, "mute %u %u \"%.*s\"", (unsigned)player, on, (int)length, name);
    }
    return told;
}

/* The player reads what became of the command. In a game the game says it, as it writes all chat there: it is told "-"
 * for a name on the list that the lobby does not have, and "?" for one that neither has, but maybe the game, whose
 * script can rename players. Elsewhere it goes to the console and into the lobby's chat. */
static void mute_answer(bool known, bool on, cstring_t name) {
    char line[2 * MAX_PATHLEN + 64];
    if (cls.state == ca_active) {
        if (!known || !mute_tell(name, strlen(name), on)) {
            MSG_WriteByte(&cls.netchan.message, clc_stringcmd);
            SZ_Printf(&cls.netchan.message, "mute %c %u \"%s\"", known ? '-' : '?', on, name);
        }
        Netchan_MessageToReliable(&cls.netchan); /* sent once, a lost packet would leave an insulter on the screen */
        return;
    }
    MuteList_Answer(line, sizeof(line), !known ? BZ_MUTE_NOBODY : on ? BZ_MUTE_ON : BZ_MUTE_OFF, name);
    CON_printf("%s\n", line);
    if (CL_RecordedLobby()->active) menu.LobbyChat(line, true);
}

/* With a lobby or a game around, a name has to be somebody's there or on the list: one with a wrong letter would stay on
 * the list unseen. */
static bool mute_known(PATHSTR list, cstring_t name) {
    return *name && (!CL_RecordedLobby()->active || MuteList_Find(list, name) || mute_next(0, name, strlen(name)) < MAX_PLAYERS);
}

/* Mutes the player of the name, or ends it. The name is all that was typed, or its first word when nobody has that, as
 * /squelch reads one. */
static void mute_name(cstring_t typed, bool on) {
    PATHSTR list, name, word;
    strlcpy(list, Cvar_String(BZ_MUTE_LIST, ""), sizeof(list));
    strlcpy(name, typed + strspn(typed, " \t"), sizeof(name));
    for (char *p = name; *p; p++) if (*p == '\\' || *p == '"' || *p == '\t') *p = ' '; /* as SV_LobbySanitizeText does in a name */
    for (size_t n = strlen(name); n && name[n - 1] == ' ';) name[--n] = '\0';
    strlcpy(word, name, sizeof(word));
    word[strcspn(word, " ")] = '\0';
    if (!mute_known(list, name) && mute_known(list, word)) strlcpy(name, word, sizeof(name));
    bool const known = mute_known(list, name);
    if (known) {
        string_t const at = MuteList_Find(list, name);
        if (on) MuteList_Add(list, name);
        else if (at) MuteList_Cut(list, at);
        Cvar_Set(BZ_MUTE_LIST, list);
    }
    mute_answer(known, on, name);
}

/* A new game knows of no mute, so before begin it hears who of the list plays. No other name of the list goes out: it is
 * nobody else's business. */
void CL_SendMutes(void) {
    PATHSTR list;
    strlcpy(list, Cvar_String(BZ_MUTE_LIST, ""), sizeof(list));
    for (cstring_t at = list; *at; at = MuteList_Next(at)) mute_tell(at, strcspn(at, BZ_MUTE_GAP), true);
}

/* The server writes a line of the lobby's chat as "NAME: text" and its own notices without a name before them. */
bool CL_MutedLobbyLine(cstring_t text) {
    PATHSTR list;
    strlcpy(list, Cvar_String(BZ_MUTE_LIST, ""), sizeof(list));
    for (cstring_t at = list; *at; at = MuteList_Next(at)) {
        size_t const n = strcspn(at, BZ_MUTE_GAP);
        if (n && !strncasecmp(text, at, n) && !strncmp(text + n, ": ", 2)) return true;
    }
    return false;
}

bool CL_ChatMute(cstring_t text) {
    bool on;
    cstring_t const name = MuteList_Command(text, &on);
    if (name) mute_name(name, on);
    return name != NULL;
}

static void CL_Mute_f(void) { mute_name(Cmd_ArgsFrom(1), true); }
static void CL_Unmute_f(void) { mute_name(Cmd_ArgsFrom(1), false); }

void CL_InitMute(void) {
    Cmd_AddCommand("mute", CL_Mute_f);
    Cmd_AddCommand("unmute", CL_Unmute_f);
}

#ifdef BZ_TESTS
#include "test.h"

/* What the tests change, put back at each one's end. */
static struct {
    struct client_static cls;
    menuExport_t menu;
    PATHSTR list;
    uint8_t data[1024];
    char lobby[256]; /* the last line put into the lobby's chat */
} cmu;

static void cmu_lobby_chat(cstring_t text, bool own) { snprintf(cmu.lobby, sizeof(cmu.lobby), "%s%s", own ? "" : "not own: ", text); }

/* A lobby of Anna, who sits at this machine, Foe and a computer; Foe plays the map player `foe`. */
static void cmu_seat(uint32_t foe) {
    CL_RecordLobby(&(lobbyState_t){ .active = true, .slot_count = 4, .local_slot = 0, .slots = {
        { .visible = true, .occupied = true, .type = LOBBY_SLOT_HUMAN, .map_player = 1, .name = "Anna" },
        { .visible = true, .type = LOBBY_SLOT_OPEN, .map_player = 5, .name = "Open" },
        { .visible = true, .occupied = true, .type = LOBBY_SLOT_HUMAN, .map_player = foe, .name = "Foe" },
        { .visible = true, .occupied = true, .type = LOBBY_SLOT_COMPUTER, .map_player = 3, .name = "Computer (Easy)" } } });
}

static void cmu_begin(connstate_t state) {
    cmu.cls = cls, cmu.menu = menu, cmu.lobby[0] = '\0';
    strlcpy(cmu.list, Cvar_String(BZ_MUTE_LIST, ""), sizeof(cmu.list));
    Cvar_Set(BZ_MUTE_LIST, "");
    SZ_Init(&cls.netchan.message, cmu.data, sizeof(cmu.data));
    cls.netchan.remote_address.type = NA_LOOPBACK, cls.state = state;
    menu.LobbyChat = cmu_lobby_chat;
    cmu_seat(2);
}

static void cmu_end(void) {
    CL_RecordLobby(&(lobbyState_t){ 0 });
    Cvar_Set(BZ_MUTE_LIST, cmu.list);
    cls = cmu.cls, menu = cmu.menu;
}

/* The commands the server was sent since the last call, '|' after each. */
static cstring_t cmu_sent(void) {
    static char sent[1024];
    sizeBuf_t *msg = &cls.netchan.message;
    uint32_t used = 0;
    FOR_LOOP(i, msg->cursize) if (msg->data[i] != clc_stringcmd) sent[used++] = msg->data[i] ? (char)msg->data[i] : '|';
    sent[used] = '\0';
    SZ_Clear(msg);
    return sent;
}

/* The name goes on the list and the game hears which player it is. The line itself is sent to nobody. */
TEST(client_mute, a_name_is_kept_and_the_game_told_who_it_is) {
    cmu_begin(ca_active);
    T_ASSERT(CL_ChatMute("/mute foe"));
    T_STREQ(Cvar_String(BZ_MUTE_LIST, ""), "foe");
    T_STREQ(cmu_sent(), "mute 2 1 \"foe\"|");
    T_ASSERT(CL_ChatMute("/Mute Foe and more")); /* the first word, when nobody is called all of it; and no second entry */
    T_STREQ(Cvar_String(BZ_MUTE_LIST, ""), "foe");
    T_STREQ(cmu_sent(), "mute 2 1 \"Foe\"|");
    T_ASSERT(CL_ChatMute("/mute  computer (easy) ")); /* the whole rest first */
    T_STREQ(Cvar_String(BZ_MUTE_LIST, ""), "foe\\computer (easy)");
    T_STREQ(cmu_sent(), "mute 3 1 \"computer (easy)\"|");
    T_ASSERT(CL_ChatMute("/unmute FOE"));
    T_STREQ(Cvar_String(BZ_MUTE_LIST, ""), "computer (easy)");
    T_STREQ(cmu_sent(), "mute 2 0 \"FOE\"|");
    T_ASSERT(!CL_ChatMute("/muted foe") && !CL_ChatMute("mute foe") && !CL_ChatMute("/squelch foe") && !CL_ChatMute(""));
    T_STREQ(cmu_sent(), "");
    cmu_end();
}

/* A name that nobody in the lobby has does not go on the list: one's own, an open slot's, one with a wrong letter. The
 * game is asked, as a map may have given a player that name. */
TEST(client_mute, a_name_nobody_has_is_not_kept) {
    static cstring_t const names[] = { "Fo", "Anna", "Open", "Foes" };
    char line[64], want[64];
    cmu_begin(ca_active);
    FOR_LOOP(i, sizeof(names) / sizeof(*names)) FOR_LOOP(on, 2) {
        snprintf(line, sizeof(line), "%s %s", on ? "/mute" : "/unmute", names[i]);
        snprintf(want, sizeof(want), "mute ? %u \"%s\"|", (unsigned)on, names[i]);
        T_ASSERT(CL_ChatMute(line));
        T_STREQ(cmu_sent(), want);
    }
    T_ASSERT(CL_ChatMute("/mute"));
    T_STREQ(cmu_sent(), "mute ? 1 \"\"|");
    T_STREQ(Cvar_String(BZ_MUTE_LIST, ""), "");
    cmu_end();
}

/* The next game seats the muted player elsewhere, and is told that number before begin. Of a name that does not play it
 * hears nothing, and neither does a game without a lobby. */
TEST(client_mute, a_muted_player_who_comes_back_is_muted) {
    cmu_begin(ca_connected);
    Cvar_Set(BZ_MUTE_LIST, "Bob\\foe\\Zoe");
    cmu_seat(7);
    CL_SendMutes();
    T_STREQ(cmu_sent(), "mute 7 1 \"foe\"|");
    cls.state = ca_active;
    T_ASSERT(CL_ChatMute("/unmute Bob")); /* one who is not here */
    T_STREQ(Cvar_String(BZ_MUTE_LIST, ""), "foe\\Zoe");
    T_STREQ(cmu_sent(), "mute - 0 \"Bob\"|");
    CL_RecordLobby(&(lobbyState_t){ 0 });
    CL_SendMutes();
    T_STREQ(cmu_sent(), "");
    cmu_end();
}

/* In the lobby the answer stands in its chat. A muted player's lines there stay off it, not the server's own notices. */
TEST(client_mute, a_lobby_hides_a_muted_player_s_lines) {
    cmu_begin(ca_connected);
    T_ASSERT(!CL_MutedLobbyLine("Foe: an insult"));
    T_ASSERT(CL_ChatMute("/mute foe"));
    T_STREQ(cmu.lobby, "Anyone called foe is muted until you type /unmute foe.");
    T_STREQ(cmu_sent(), "");
    T_ASSERT(CL_MutedLobbyLine("Foe: an insult"));
    T_ASSERT(!CL_MutedLobbyLine("Foe has left the game."));
    T_ASSERT(!CL_MutedLobbyLine("Foe2: hello") && !CL_MutedLobbyLine("Anna: Foe: hello"));
    T_ASSERT(CL_ChatMute("/mute fo"));
    T_STREQ(cmu.lobby, "Nobody called fo is here or muted.");
    T_ASSERT(CL_ChatMute("/unmute Foe"));
    T_STREQ(cmu.lobby, "Foe is no longer muted.");
    T_ASSERT(!CL_MutedLobbyLine("Foe: hello"));
    cmu_end();
}

/* Over a lossy network the command goes on the stream that is sent again until it arrives. */
TEST(client_mute, the_command_is_not_lost_with_a_packet) {
    static uint8_t stream[256];
    cmu_begin(ca_active);
    SZ_Init(&cls.netchan.reliable, stream, sizeof(stream));
    cls.netchan.remote_address.type = NA_IP;
    T_ASSERT(CL_ChatMute("/mute foe"));
    T_EQ(cls.netchan.message.cursize, 0u);
    T_STREQ((char const *)stream + 1, "mute 2 1 \"foe\"");
    cmu_end();
}

/* A full list loses the names muted first: by number, and by bytes, since Options keeps a setting in a PATHSTR. */
TEST(client_mute, a_full_list_takes_a_new_name) {
    PATHSTR list = "";
    char name[128];
    uint32_t count = 0;
    FOR_LOOP(i, BZ_MUTE_NAMES + 1) snprintf(name, sizeof(name), "N%u", (unsigned)i), MuteList_Add(list, name);
    for (cstring_t at = list; *at; at = MuteList_Next(at)) count++;
    T_EQ(count, BZ_MUTE_NAMES);
    T_NULL(MuteList_Find(list, "N0"));
    T_NOT_NULL(MuteList_Find(list, "N1"));
    T_NOT_NULL(MuteList_Find(list, "n32"));
    MuteList_Cut(list, MuteList_Find(list, "N32"));
    T_STREQ(list + strlen(list) - 4, "\\N31");
    memset(name, 'x', 100), name[100] = '\0';
    list[0] = '\0', MuteList_Add(list, "First"), MuteList_Add(list, name), name[0] = 'y', MuteList_Add(list, name);
    T_NOT_NULL(MuteList_Find(list, "First"));
    name[0] = 'z', MuteList_Add(list, name);
    T_NULL(MuteList_Find(list, "First"));
    T_EQ(strlen(list), 201u); /* two of 100 letters and the gap */
    MuteList_Cut(list, list), MuteList_Cut(list, list);
    T_STREQ(list, "");
}
#endif
