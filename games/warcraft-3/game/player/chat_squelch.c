/*
 * chat_squelch.c — what a player hides of the others' chat (docs/games/warcraft-3/chat.md#squelch).
 *
 * 1.29.2 has chat commands for it (#2969). It reads them as the line is entered, so the line is sent to no one. A squelch
 * lasts as long as the game and counts for the one who typed it alone: the other player's chat lines and minimap signals
 * stay off that screen, and nobody is told. The lines still stand in the Messaging dialog's history, and a map's chat
 * triggers still run, because a map takes its commands from chat too.
 *
 * Two things are ours and keep to the same rules (#2970): the client's list of names that are muted for good, which sets
 * the squelch in each game anew, and the Options row that says whose chat lines a machine shows.
 */
#include "player/chat_squelch.h"
#include "common/mute_list.h"
#include "core/machine.h"
#include "hud/chat_lines.h"

typedef enum { CHAT_SQUELCH, CHAT_UNSQUELCH, CHAT_HIDE_SIGNALS, CHAT_SHOW_SIGNALS } chatCommand_t;

/* 1.29.2 knows them in small letters only: "/SQUELCH anna" went out as a line. */
static struct { cstring_t word; chatCommand_t command; } const chat_commands[] = {
    { "/squelch", CHAT_SQUELCH },
    { "/ignore", CHAT_SQUELCH },
    { "/unsquelch", CHAT_UNSQUELCH },
    { "/unignore", CHAT_UNSQUELCH },
    { "/hideminimapsignals", CHAT_HIDE_SIGNALS },
    { "/showminimapsignals", CHAT_SHOW_SIGNALS },
};

#define CHAT_BLANKS " \t" // characters; what parts a chat command's words in 1.29.2

/* The other player of that name, compared whole and without case. */
static gameClient_t *chat_named(gameClient_t const *client, cstring_t name, size_t length) {
    FOR_LOOP(i, game.max_clients) {
        gameClient_t *other = game.clients + i;
        if (other == client || other->ps.number >= PLAYER_NEUTRAL_AGGRESSIVE || !other->ps.name) continue;
        if (length && strlen(other->ps.name) == length && !strncasecmp(other->ps.name, name, length)) return other;
    }
    return NULL;
}

/* One word names the player in 1.29.2, whatever follows it, so a name with a blank could not be squelched there. Here
 * the whole rest of the line counts first. */
static gameClient_t *chat_target(gameClient_t const *client, cstring_t name) {
    size_t length = strlen(name);
    while (length && strchr(CHAT_BLANKS, name[length - 1])) length--;
    gameClient_t *const whole = chat_named(client, name, length);
    return whole ? whole : chat_named(client, name, strcspn(name, CHAT_BLANKS));
}

/* A name nobody has, or one squelched already, is swallowed without a word, as in 1.29.2. Returns whether somebody has
 * it. */
static bool chat_set_squelch(edict_t *ent, cstring_t name, bool on) {
    gameClient_t const *target = chat_target(ent->client, name);
    uint32_t const bit = target ? 1u << target->ps.number : 0;
    char line[128];
    if (!target || on == !!(ent->client->chat.squelched & bit)) return target != NULL;
    ent->client->chat.squelched ^= bit;
    UI_EnsureFDF("UI\\FrameDef\\GlobalStrings.fdf");
    cstring_t const format = UI_GetString(on ? "SQUELCH_PLAYER_NOTIFY" : "UNSQUELCH_PLAYER_NOTIFY"), at = strstr(format, "%s");
    if (at) snprintf(line, sizeof(line), "%.*s%s%s", (int)(at - format), format, target->ps.name, at + 2);
    else strlcpy(line, format, sizeof(line));
    UI_ShowChatLine(ent, line, false);
    return true;
}

bool G_ChatSlashCommand(edict_t *ent, cstring_t text) {
    size_t const length = strcspn(text, CHAT_BLANKS);
    cstring_t const rest = text + length + strspn(text + length, CHAT_BLANKS);
    FOR_LOOP(i, sizeof(chat_commands) / sizeof(*chat_commands)) {
        if (strlen(chat_commands[i].word) != length || strncmp(text, chat_commands[i].word, length)) continue;
        chatCommand_t const command = chat_commands[i].command;
        if (command == CHAT_HIDE_SIGNALS || command == CHAT_SHOW_SIGNALS)
            ent->client->chat.hides_signals = command == CHAT_HIDE_SIGNALS;
        else chat_set_squelch(ent, rest, command == CHAT_SQUELCH);
        return true;
    }
    return false;
}

static bool chat_squelched(gameClient_t const *viewer, gameClient_t const *sender) {
    return sender->ps.number < MAX_PLAYERS && (viewer->chat.squelched & (1u << sender->ps.number));
}

bool G_SignalsHidden(gameClient_t const *viewer, gameClient_t const *sender) {
    return viewer != sender && (viewer->chat.hides_signals || chat_squelched(viewer, sender));
}

/* "mute <player> <0|1> <name>": the client keeps the names its player mutes with /mute (client/cl_mute.c) and says who
 * of them plays here, before begin and as one is typed. The player is a number, "-" for a name on that list which the
 * client's lobby does not have, or "?" for one that neither has: a map can rename its players, and such a name is good
 * for this game alone, as /squelch takes it. A mute is this game's squelch, set anew in each. The player reads what
 * became of it each time, at the start of a game too: it goes by the name alone, which somebody else may have taken. */
void G_ChatMuteCommand(edict_t *ent, uint32_t argc, cstring_t argv[]) {
    char line[2 * MAX_PATHLEN + 64];
    if (!ent || !ent->client || argc < 3) return;
    bool const on = atoi(argv[2]) != 0, asks = *argv[1] == '?';
    cstring_t const name = argc > 3 ? argv[3] : "";
    if (asks && chat_set_squelch(ent, name, on)) return;
    if (!asks) {
        uint32_t const player = (uint32_t)atoi(argv[1]);
        gameClient_t const *target = *argv[1] == '-' ? chat_named(ent->client, name, strlen(name)) : G_GetPlayerClientByNumber(player);
        if (*argv[1] != '-' && target->ps.number != player) return; /* this game has no such player */
        uint32_t const bit = target && target != ent->client && target->ps.number < MAX_PLAYERS ? 1u << target->ps.number : 0;
        ent->client->chat.squelched = on ? ent->client->chat.squelched | bit : ent->client->chat.squelched & ~bit;
    }
    MuteList_Answer(line, sizeof(line), asks ? BZ_MUTE_NOBODY : on ? BZ_MUTE_ON : BZ_MUTE_OFF, name);
    UI_ShowChatLine(ent, line, false);
}

/* Whose chat lines each machine shows, everyone's until its player says otherwise. By machine (core/machine.h), as two
 * co-op players choose for themselves, and never saved: the client sends it again before each begin. */
static uint8_t chat_from[MAX_PEERS];

/* "userinfo cl_chat_from <chatFrom_t>". */
void G_SetChatFrom(edict_t const *clent, int32_t from) {
    chat_from[G_ClientMachine(clent->client)] = (uint8_t)MAX(CHAT_FROM_ALL, MIN(from, CHAT_FROM_NOBODY));
}

/* The machines of `viewer` (G_ClientViewBit) that do not show a line of `sender`. Who wrote it decides, not to whom: a
 * private line from an enemy is the shortest way to an insult, and one from an ally is an ally's. One's own lines always
 * show, a co-op partner's on the same player too. */
uint32_t G_ChatHiddenMachines(gameClient_t const *viewer, gameClient_t const *sender) {
    uint32_t const machines = G_ClientSelectionMask(viewer);
    bool const ally = viewer->ps.stats[PLAYERSTATE_OBSERVER] ? sender->ps.stats[PLAYERSTATE_OBSERVER] != 0
                                                             : G_PlayerTreatsPlayerAsAlly(viewer->ps.number, sender->ps.number);
    uint32_t hidden = 0;
    if (viewer == sender) return 0;
    if (chat_squelched(viewer, sender)) return machines;
    FOR_LOOP(i, MAX_PEERS) {
        bool const shows = chat_from[i] == CHAT_FROM_ALL || (chat_from[i] == CHAT_FROM_ALLIES && ally);
        if (!shows) hidden |= machines & (1u << i);
    }
    return hidden;
}
