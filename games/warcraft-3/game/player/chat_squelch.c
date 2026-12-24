/*
 * chat_squelch.c — the chat commands with which a player hides another (#2969, docs/games/warcraft-3/chat.md#squelch).
 *
 * 1.29.2 reads them as the line is entered, so the line is sent to no one. A squelch lasts as long as the game and
 * counts for the one who typed it alone: the other player's chat lines and minimap signals stay off that screen, and
 * nobody is told. The lines still stand in the Messaging dialog's history, and a map's chat triggers still run, because
 * a map takes its commands from chat too.
 */
#include "player/chat_squelch.h"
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

/* A name nobody has, or one squelched already, is swallowed without a word, as in 1.29.2. */
static void chat_set_squelch(edict_t *ent, cstring_t name, bool on) {
    gameClient_t const *target = chat_target(ent->client, name);
    uint32_t const bit = target ? 1u << target->ps.number : 0;
    char line[128];
    if (!target || on == !!(ent->client->chat.squelched & bit)) return;
    ent->client->chat.squelched ^= bit;
    UI_EnsureFDF("UI\\FrameDef\\GlobalStrings.fdf");
    cstring_t const format = UI_GetString(on ? "SQUELCH_PLAYER_NOTIFY" : "UNSQUELCH_PLAYER_NOTIFY"), at = strstr(format, "%s");
    if (at) snprintf(line, sizeof(line), "%.*s%s%s", (int)(at - format), format, target->ps.name, at + 2);
    else strlcpy(line, format, sizeof(line));
    UI_ShowChatLine(ent, line, false);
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

bool G_ChatSquelched(gameClient_t const *viewer, gameClient_t const *sender) {
    return sender->ps.number < MAX_PLAYERS && (viewer->chat.squelched & (1u << sender->ps.number));
}

bool G_SignalsHidden(gameClient_t const *viewer, gameClient_t const *sender) {
    return viewer != sender && (viewer->chat.hides_signals || G_ChatSquelched(viewer, sender));
}
