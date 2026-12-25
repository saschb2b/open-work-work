/*
 * replay_record.c — a recording in progress (replay.h, docs/architecture/replays.md): LastReplay.owr.part under
 * <home>/replays, its TICK, signon and configstring records, and closing it into LastReplay.owr with the copy
 * Automatically Save Replays keeps. The server's recorder (server/sv_replay.c) records every player of its game and a
 * guest's client (client/cl_replay_record.c) what the host sent it; both write these parts alike.
 */
#include <time.h>

#include "common.h"
#include "replay.h"

#define REPLAY_NAME_SIDES 80 // bytes; four names of average length, what a line of a file manager shows; more are counted
#define REPLAY_NAME_SIZE 192 // bytes; day, map (at most a UINAME) and players, below the 255 every file system takes
#define REPLAY_NAME_COPIES 999 // games of one name; the next one replaces the last, as a rematch did the first

/* The lobby's rows for the replay list; a game started without a lobby (+map) lists none. */
void Replay_LobbyPlayers(replayHeader_t *hdr, lobbyState_t const *lobby) {
    if (!lobby->active) return;
    snprintf(hdr->map_name, sizeof(hdr->map_name), "%s", lobby->map_name);
    FOR_LOOP(i, MIN(lobby->slot_count, BZ_REPLAY_MAX_PLAYERS)) {
        lobbySlot_t const *slot = &lobby->slots[i];
        if (!slot->visible || (slot->type != LOBBY_SLOT_COMPUTER && !(slot->type == LOBBY_SLOT_HUMAN && slot->occupied)))
            continue;
        replayPlayer_t *pl = &hdr->players[hdr->num_players++];
        *pl = (replayPlayer_t){ .type = slot->type, .race = slot->race, .team = slot->team, .color = slot->color,
                                .map_player = slot->map_player };
        snprintf(pl->name, sizeof(pl->name), "%s", slot->name);
    }
}

/* Open LastReplay.owr.part with hdr, its version, protocol and date stamped here. False when it cannot be written;
 * the owner does not try again until the next game. */
bool Replay_Begin(replayRecording_t *rec, replayHeader_t const *hdr) {
    PATHSTR dir;
    FS_UserPath(BZ_REPLAY_DIR, dir, sizeof(dir));
    FS_CreateDirectoryPath(dir);
    /* A home folder too long for the file names is refused, not truncated into another file's name. */
    if (snprintf(rec->path, sizeof(rec->path), "%s/%s", dir, BZ_REPLAY_LAST) >= (int)sizeof(rec->path) ||
        snprintf(rec->part, sizeof(rec->part), "%s.part", rec->path) >= (int)sizeof(rec->part)) {
        fprintf(stderr, "Replay: %s is too long a folder for replays; this game is not recorded\n", dir);
        return false;
    }
    rec->header = *hdr;
    rec->header.version = BZ_REPLAY_VERSION, rec->header.protocol = BZ_PROTOCOL_VERSION;
    rec->header.date = (int64_t)time(NULL);
    if (!Replay_Create(&rec->writer, rec->part, &rec->header)) return false;
    if (!(hdr->flags & REPLAY_FLAG_GUEST)) Replay_StartOutput(&rec->writer);
    fprintf(stderr, "Replay: recording %s to %s\n", rec->header.map, rec->path);
    rec->ticked = false;
    SZ_Init(&rec->work, rec->work_buf, sizeof(rec->work_buf));
    return true;
}

/* A new server frame starts a TICK record; every record after it carries its game time. */
void Replay_Tick(replayRecording_t *rec, uint32_t time, uint32_t framenum) {
    if (rec->ticked && framenum == rec->tick_frame) return;
    uint32_t const tick[2] = { time, framenum };
    if (!rec->ticked) rec->header.start = time;
    rec->ticked = true, rec->tick_frame = framenum;
    rec->header.ticks++, rec->header.duration = time - rec->header.start;
    Replay_Write(&rec->writer, REPLAY_REC_TICK, 0, 0, tick, sizeof(tick));
}

/* Write the work buffer as one record and start it again. */
void Replay_WriteWork(replayRecording_t *rec, replayRecord_t type, uint32_t perspective) {
    if (rec->work.cursize) Replay_Write(&rec->writer, type, perspective, 0, rec->work.data, rec->work.cursize);
    SZ_Clear(&rec->work);
}

/* The configstrings of a signon, a begin or a state, cut into records of BZ_REPLAY_CHUNK. The signon has them all and the
 * others those set since, for a reader applies the signon first (Replay_Seek); each player's begin repeated the whole
 * table, which now names all that a map can bring. A begin has the world's name in any case, so that there is one, and
 * goes on as events where it is cut, so that there is only one. */
void Replay_WriteConfigStrings(replayRecording_t *rec, replayRecord_t type, uint32_t perspective) {
    bool const all = type == REPLAY_REC_SIGNON, begin = type == REPLAY_REC_BEGIN;
    FOR_LOOP(i, MAX_CONFIGSTRINGS) {
        bool const changed = rec->changed[i / 8] & (1u << (i % 8));
        if (!changed && !all && !(begin && i == CS_WORLD)) continue;
        cstring_t const value = rec->configstring(i);
        if (!changed && !*value) continue;
        if (rec->work.cursize + MSG_ConfigStringWireSize(i, value) > BZ_REPLAY_CHUNK)
            Replay_WriteWork(rec, type, perspective), type = begin ? REPLAY_REC_EVENTS : type;
        MSG_WriteConfigString(&rec->work, rec->number(i), value);
    }
    Replay_WriteWork(rec, type, perspective);
}

/* The signon every perspective starts from, as a connecting client gets it: configstrings, the loading screen (a
 * client registers the map only under it; SV_SendLoadingScreen's chunks), then each entity's baseline. */
void Replay_WriteSignon(replayRecording_t *rec, sizeBuf_t const *loading, uint32_t num_entities) {
    entityState_t const empty = { 0 };
    memset(rec->changed, 0, sizeof(rec->changed));
    Replay_WriteConfigStrings(rec, REPLAY_REC_SIGNON, 0);
    if (!loading->cursize) fprintf(stderr, "Replay: no loading screen to record; a viewer cannot load this game\n");
    for (uint32_t pos = 0, size; pos < loading->cursize; pos += size) {
        size = MIN(loading->cursize - pos, BZ_REPLAY_CHUNK - BZ_LOADING_HEADER_SIZE);
        MSG_WriteByte(&rec->work, svc_loading_screen);
        MSG_WriteLong(&rec->work, (int)loading->cursize);
        MSG_WriteLong(&rec->work, (int)pos);
        MSG_WriteLong(&rec->work, (int)size);
        MSG_Write(&rec->work, loading->data + pos, size);
        Replay_WriteWork(rec, REPLAY_REC_SIGNON, 0);
    }
    FOR_LOOP(i, num_entities) {
        entityState_t const *base = rec->baseline(i);
        if (!base) continue;
        entityState_t numbered = *base;
        if (rec->work.cursize + 128 > BZ_REPLAY_CHUNK) Replay_WriteWork(rec, REPLAY_REC_SIGNON, 0);
        numbered.number = (int)i;
        MSG_WriteByte(&rec->work, svc_spawnbaseline);
        MSG_WriteDeltaEntity(&rec->work, &empty, &numbered, true);
    }
    Replay_WriteWork(rec, REPLAY_REC_SIGNON, 0);
}

/* text as a file's name can hold it on every system, or `other` when nothing of it is left: a space for control
 * characters, '/' and what Windows refuses, never two spaces or two dots in a row (a ".." is refused as a way out of
 * the replays folder), and no colour codes, which maps and players put in their names. */
static void replay_name_part(cstring_t text, cstring_t other, string_t out, size_t size) {
    size_t n = 0;
    while (*text && n + 1 < size) {
        bool const code = *text == '|' && text[1] != '\0';
        if (code && strchr("cC", text[1]) && strspn(text + 2, "0123456789abcdefABCDEF") >= 8) text += 10;
        else if (code && strchr("rRnN", text[1])) text += 2;
        else {
            char const c = (unsigned char)*text < ' ' || strchr("\"*/:<>?\\|", *text) ? ' ' : *text;
            if ((c != ' ' && c != '.') || (n && out[n - 1] != ' ' && out[n - 1] != '.')) out[n++] = c;
            text++;
        }
    }
    if (((unsigned char)*text & 0xC0) == 0x80) { /* cut inside a UTF-8 letter: without its first bytes too */
        while (n && ((unsigned char)out[n - 1] & 0xC0) == 0x80) n--;
        if (n) n--;
    }
    while (n && (out[n - 1] == ' ' || out[n - 1] == '.')) n--;
    out[n] = '\0';
    if (!n) snprintf(out, size, "%s", other);
}

/* The team a player's row stands on. One who shares another's player in a co-op game stands with them. */
static uint32_t replay_side(replayHeader_t const *hdr, uint32_t row) {
    replayPlayer_t const *const pl = &hdr->players[row];
    if (pl->team == LOBBY_TEAM_SHARED)
        FOR_LOOP(i, MIN(hdr->num_players, BZ_REPLAY_MAX_PLAYERS))
            if (hdr->players[i].team != LOBBY_TEAM_SHARED && hdr->players[i].map_player == pl->map_player)
                return hdr->players[i].team;
    return pl->team;
}

/* A recorded game for a file's name, by its map and its sides: "Twisted Meadows, Anna and Ben vs Cora". Those who only
 * watched are left out, and more names than REPLAY_NAME_SIDES are counted: "Twisted Meadows, 12 players". */
void Replay_GameName(replayHeader_t const *hdr, string_t out, size_t size) {
    uint32_t const count = MIN(hdr->num_players, BZ_REPLAY_MAX_PLAYERS);
    char map[sizeof(hdr->map_name)], text[sizeof(hdr->map)], other[sizeof("Player 4294967295")];
    char sides[BZ_REPLAY_MAX_PLAYERS * (sizeof(UINAME) + 5)] = ""; /* every name with " and " before it */
    size_t used = 0;
    uint32_t playing = 0;
    Replay_MapName(hdr, text, sizeof(text));
    replay_name_part(text, "Unnamed map", map, sizeof(map));
    FOR_LOOP(i, count) {
        uint32_t const side = replay_side(hdr, i);
        uint32_t mates = 0, named = 0, before = 0;
        if (side == LOBBY_TEAM_OBSERVER) continue;
        playing++;
        FOR_LOOP(j, count) if (replay_side(hdr, j) == side) mates++, before += j < i;
        if (before) continue; /* written with the side's first player */
        FOR_LOOP(j, count) {
            if (replay_side(hdr, j) != side) continue;
            snprintf(other, sizeof(other), "Player %u", j + 1);
            replay_name_part(hdr->players[j].name, other, text, sizeof(UINAME));
            used += (size_t)snprintf(sides + used, sizeof(sides) - used, "%s%s",
                                     named ? (named + 1 < mates ? ", " : " and ") : used ? " vs " : "", text);
            named++;
        }
    }
    if (used > REPLAY_NAME_SIDES) snprintf(sides, sizeof(sides), "%u players", playing);
    snprintf(out, size, "%s%s%s", map, sides[0] ? ", " : "", sides);
}

static bool replay_exists(cstring_t path) {
    FILE *const file = fopen(path, "rb");
    return file && !fclose(file);
}

/* Automatically Save Replays (sv_replay_autosave, Options' Gameplay page and the View Replay screen): a copy of the
 * finished replay where 1.29.2 keeps one, Replay\Autosaved\Custom for a game on this computer and ...\Multiplayer for
 * a network game, named Replay_YYYY_MM_DD_HHMM by when it is saved, not when the game began (measured: games that
 * began a minute earlier were named by the minute they ended), or by its map and players when the player chose that
 * (#2971). A second game of the same name, two in one minute or a rematch the same day, gets " (2)": it used to take
 * the first one's file. */
static void Replay_Autosave(replayRecording_t const *rec, bool multiplayer) {
    int32_t const kept = Cvar_Integer("sv_replay_autosave", REPLAY_AUTOSAVE_OFF);
    time_t const date = time(NULL);
    char name[REPLAY_NAME_SIZE], rel[64], number[16] = "";
    PATHSTR dir, copy;
    if (kept == REPLAY_AUTOSAVE_OFF) return;
    strftime(name, sizeof(name), kept == REPLAY_AUTOSAVE_GAME ? "%Y-%m-%d " : "Replay_%Y_%m_%d_%H%M", localtime(&date));
    if (kept == REPLAY_AUTOSAVE_GAME) Replay_GameName(&rec->header, name + strlen(name), sizeof(name) - strlen(name));
    snprintf(rel, sizeof(rel), "%s/Autosaved/%s", BZ_REPLAY_DIR, multiplayer ? "Multiplayer" : "Custom");
    FS_UserPath(rel, dir, sizeof(dir));
    bool fits = FS_CreateDirectoryPath(dir);
    for (uint32_t n = 1; fits && n <= REPLAY_NAME_COPIES; n++) {
        if (n > 1) snprintf(number, sizeof(number), " (%u)", n);
        fits = snprintf(copy, sizeof(copy), "%s/%s%s%s", dir, name, number, BZ_REPLAY_EXTENSION) < (int)sizeof(copy);
        if (!fits || !replay_exists(copy)) break;
    }
    if (!fits) fprintf(stderr, "Replay: no autosaved copy: cannot make %s or a file in it\n", dir);
    else if (Replay_Copy(rec->path, copy)) fprintf(stderr, "Replay: autosaved %s\n", copy);
}

/* Close the recording and make it LastReplay.owr, with its autosaved copy; true when it was saved. */
bool Replay_End(replayRecording_t *rec, bool multiplayer) {
    rec->header.flags |= REPLAY_FLAG_COMPLETE;
    if (!Replay_Close(&rec->writer, &rec->header)) {
        fprintf(stderr, "Replay: the replay of %s could not be written\n", rec->header.map);
        remove(rec->part);
        return false;
    }
    remove(rec->path); /* rename does not replace an existing file on Windows */
    if (rename(rec->part, rec->path)) {
        fprintf(stderr, "Replay: cannot rename %s to %s\n", rec->part, rec->path);
        return false;
    }
    fprintf(stderr, "Replay: saved %s (%u s)\n", rec->path, rec->header.duration / 1000);
    Replay_Autosave(rec, multiplayer);
    return true;
}
