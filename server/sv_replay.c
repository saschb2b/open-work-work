/*
 * sv_replay.c — the replay recorder (docs/architecture/replays.md).
 *
 * Quake 2 recorded demos from what the server sent. Here the server records, for every player who plays from a
 * client, everything that client receives except its snapshots (a netchan tap: HUD layouts, fog of war, sounds,
 * configstrings, chat) and builds that player's snapshots again for the file, twice: with the player's own vision and
 * with full vision. The file's snapshots delta against the previous one of the same view, never against what a lossy
 * link acknowledged, and every BZ_REPLAY_KEYFRAME_MSEC each view is written in full, so the viewer seeks by decoding
 * from the nearest keyframe without simulating anything.
 *
 * The recorder runs on the server thread. It writes <home>/replays/LastReplay.owr.part and renames it to
 * LastReplay.owr when the game ends (SV_ReplayStop from SV_Map and SV_Shutdown).
 */
#include <time.h>

#include "server.h"

#define SV_REPLAY_CHUNK (MAX_MSGLEN / 2) // bytes; a signon or begin record is cut into records of at most this much

/* One recorded player. */
typedef struct {
    client_t *view[REPLAY_NUM_VIEWS];      /* recorder clients that build this player's snapshots (MemAlloc'd) */
    uint8_t datagram[MAX_GAME_DATAGRAM_SIZE]; /* the game datagram the player's client got last, reused by the views */
    uint32_t datagram_size;
    bool has_datagram;                     /* datagram is this frame's, not yet written into the views */
    uint32_t player;                       /* player number its snapshots are built for */
    uint32_t next_keyframe;                /* game time from which both views are written in full again */
} svReplayPerspective_t;

/* The recorder's state; all of it belongs to the server thread. */
static struct {
    bool armed;                            /* SV_Map started a game: clients are tapped, the file opens at the first data */
    bool active, failed;                   /* recording; or the file could not be opened for this game */
    bool saved;                            /* this game's recording is complete as LastReplay.owr */
    replayWriter_t writer;
    replayHeader_t header;
    uint32_t tick_frame;                   /* sv.framenum of the last TICK written */
    bool ticked;                           /* a TICK has been written */
    uint32_t framed;                       /* sv.framenum whose snapshots were written */
    uint32_t playing[MAX_CLIENTS];         /* svs.clients index -> perspective + 1 while it plays, 0 otherwise */
    svReplayPerspective_t persp[BZ_REPLAY_MAX_PERSPECTIVES];
    PATHSTR part, path;
    sizeBuf_t work;
    uint8_t work_buf[MAX_MSGLEN];          /* signon and begin records are composed here */
} sv_replay;

bool SV_ReplayRecording(void) { return sv_replay.active; }

static void SV_ReplayTap(struct netchan *chan, uint8_t const *data, uint32_t size, bool reliable);

/* A new server frame starts a TICK record; every record after it carries its game time. */
static void SV_ReplayTick(void) {
    if (sv_replay.ticked && sv.framenum == sv_replay.tick_frame) return;
    uint32_t const tick[2] = { sv.time, sv.framenum };
    if (!sv_replay.ticked) sv_replay.header.start = sv.time;
    sv_replay.ticked = true, sv_replay.tick_frame = sv.framenum;
    sv_replay.header.ticks++, sv_replay.header.duration = sv.time - sv_replay.header.start;
    Replay_Write(&sv_replay.writer, REPLAY_REC_TICK, 0, 0, tick, sizeof(tick));
}

/* Write the work buffer as one record and start it again. */
static void SV_ReplayFlushWork(replayRecord_t type, uint32_t perspective) {
    if (sv_replay.work.cursize) Replay_Write(&sv_replay.writer, type, perspective, 0, sv_replay.work.data, sv_replay.work.cursize);
    SZ_Clear(&sv_replay.work);
}

/* Every configstring, cut into records of SV_REPLAY_CHUNK. The first record is `first`, the rest `rest`, so a begin
 * stays one BEGIN however large its table. */
static void SV_ReplayConfigStrings(replayRecord_t first, replayRecord_t rest, uint32_t perspective) {
    replayRecord_t type = first;
    FOR_LOOP(i, MAX_CONFIGSTRINGS) {
        if (!*sv.configstrings[i]) continue;
        if (sv_replay.work.cursize + SV_ConfigStringWireSize(i) > SV_REPLAY_CHUNK) SV_ReplayFlushWork(type, perspective), type = rest;
        SV_AppendConfigString(&sv_replay.work, i);
    }
    SV_ReplayFlushWork(type, perspective);
}

/* The signon every perspective starts from, as a connecting client gets it: configstrings, the loading screen
 * (SV_SendLoadingScreen; a client registers the map only under it), then each entity's baseline (SV_Baselines_f). */
static void SV_ReplaySignon(void) {
    entityState_t empty = { 0 }, base;
    SV_ReplayConfigStrings(REPLAY_REC_SIGNON, REPLAY_REC_SIGNON, 0);
    if (!sv.loading.cursize) fprintf(stderr, "SV_Replay: no loading screen to record; a viewer cannot load this game\n");
    for (uint32_t pos = 0, size; pos < sv.loading.cursize; pos += size) {
        size = MIN(sv.loading.cursize - pos, SV_REPLAY_CHUNK - BZ_LOADING_HEADER_SIZE);
        MSG_WriteByte(&sv_replay.work, svc_loading_screen);
        MSG_WriteLong(&sv_replay.work, (int)sv.loading.cursize);
        MSG_WriteLong(&sv_replay.work, (int)pos);
        MSG_WriteLong(&sv_replay.work, (int)size);
        MSG_Write(&sv_replay.work, sv.loading.data + pos, size);
        SV_ReplayFlushWork(REPLAY_REC_SIGNON, 0);
    }
    for (int i = 0; sv.baselines && i < ge->num_edicts; i++) {
        if (EDICT_NUM(i)->svflags & SVF_NOCLIENT) continue;
        if (sv_replay.work.cursize + 128 > SV_REPLAY_CHUNK) SV_ReplayFlushWork(REPLAY_REC_SIGNON, 0);
        base = sv.baselines[i], base.number = i;
        MSG_WriteByte(&sv_replay.work, svc_spawnbaseline);
        MSG_WriteDeltaEntity(&sv_replay.work, &empty, &base, true);
    }
    SV_ReplayFlushWork(REPLAY_REC_SIGNON, 0);
}

/* The lobby's rows for the replay list; a game started without a lobby (+map) lists none. */
static void SV_ReplayPlayers(replayHeader_t *hdr) {
    if (!svs.lobby.active) return;
    snprintf(hdr->map_name, sizeof(hdr->map_name), "%s", svs.lobby.map_name);
    FOR_LOOP(i, MIN(svs.lobby.slot_count, BZ_REPLAY_MAX_PLAYERS)) {
        lobbySlot_t const *slot = &svs.lobby.slots[i];
        if (!slot->visible || (slot->type != LOBBY_SLOT_COMPUTER && !(slot->type == LOBBY_SLOT_HUMAN && slot->occupied)))
            continue;
        replayPlayer_t *pl = &hdr->players[hdr->num_players++];
        *pl = (replayPlayer_t){ .type = slot->type, .race = slot->race, .team = slot->team, .color = slot->color,
                                .map_player = slot->map_player };
        snprintf(pl->name, sizeof(pl->name), "%s", slot->name);
    }
}

/* Open LastReplay.owr.part and write the signon. A file that cannot be opened is not retried until the next game. */
static void SV_ReplayStart(void) {
    PATHSTR dir;
    FS_UserPath(BZ_REPLAY_DIR, dir, sizeof(dir));
    FS_CreateDirectoryPath(dir);
    /* A home folder too long for the file names is refused, not truncated into another file's name. */
    if (snprintf(sv_replay.path, sizeof(sv_replay.path), "%s/%s", dir, BZ_REPLAY_LAST) >= (int)sizeof(sv_replay.path) ||
        snprintf(sv_replay.part, sizeof(sv_replay.part), "%s.part", sv_replay.path) >= (int)sizeof(sv_replay.part)) {
        fprintf(stderr, "SV_Replay: %s is too long a folder for replays; this game is not recorded\n", dir);
        sv_replay.failed = true;
        return;
    }
    sv_replay.header = (replayHeader_t){ .version = BZ_REPLAY_VERSION, .protocol = BZ_PROTOCOL_VERSION,
                                         .date = (int64_t)time(NULL) };
    snprintf(sv_replay.header.map, sizeof(sv_replay.header.map), "%s", sv.configstrings[CS_WORLD]);
    SV_ReplayPlayers(&sv_replay.header);
    if (!Replay_Create(&sv_replay.writer, sv_replay.part, &sv_replay.header)) {
        sv_replay.failed = true;
        return;
    }
    fprintf(stderr, "SV_Replay: recording %s to %s\n", sv_replay.header.map, sv_replay.path);
    sv_replay.active = true, sv_replay.ticked = false, sv_replay.framed = UINT32_MAX;
    memset(sv_replay.playing, 0, sizeof(sv_replay.playing));
    SZ_Init(&sv_replay.work, sv_replay.work_buf, sizeof(sv_replay.work_buf));
    SV_ReplaySignon();
}

static client_t *SV_ReplayNewView(edict_t *edict, bool full_vision) {
    client_t *view = MemAlloc(sizeof(client_t));
    memset(view, 0, sizeof(*view));
    *view = (client_t){ .state = cs_spawned, .edict = edict, .lastframe = (uint32_t)-1, .full_vision = full_vision };
    view->netchan.remote_address.type = NA_LOOPBACK; /* lossless: each snapshot deltas against the one before it */
    SZ_Init(&view->netchan.message, view->netchan.message_buf, MAX_MSGLEN);
    return view;
}

/* The perspective of a playing client, begun (BEGIN record) the first time it sends after `begin`. A player who
 * rejoins keeps the perspective of their player number. Returns BZ_REPLAY_MAX_PERSPECTIVES when there is none. */
static uint32_t SV_ReplayPerspective(client_t *cl) {
    uint32_t const index = (uint32_t)(cl - svs.clients), player = cl->edict->client->ps.number;
    uint32_t p = 0;
    if (sv_replay.playing[index]) return sv_replay.playing[index] - 1;
    while (p < sv_replay.header.num_perspectives && sv_replay.persp[p].player != player) p++;
    if (p == BZ_REPLAY_MAX_PERSPECTIVES) return p;
    if (p == sv_replay.header.num_perspectives) {
        sv_replay.header.perspectives[sv_replay.header.num_perspectives++] = (replayPerspective_t){ .player = player };
        snprintf(sv_replay.header.perspectives[p].name, sizeof(UINAME), "%s", cl->name);
        FOR_LOOP(v, REPLAY_NUM_VIEWS) sv_replay.persp[p].view[v] = SV_ReplayNewView(cl->edict, v == REPLAY_VIEW_FULL);
        sv_replay.persp[p].player = player;
    }
    FOR_LOOP(v, REPLAY_NUM_VIEWS) SV_ResetDeltaBase(sv_replay.persp[p].view[v]); /* the next snapshots are keyframes */
    sv_replay.persp[p].has_datagram = false, sv_replay.persp[p].next_keyframe = 0;
    sv_replay.playing[index] = p + 1;
    SV_ReplayTick();
    SV_ReplayConfigStrings(REPLAY_REC_BEGIN, REPLAY_REC_EVENTS, p);
    return p;
}

/* The netchan tap on every client: what a playing client receives, its snapshot cut out, is its perspective's events.
 * The recorder opens its file at the first data a playing client is sent, so the first begin is recorded whole. */
static void SV_ReplayTap(struct netchan *chan, uint8_t const *data, uint32_t size, bool reliable) {
    client_t *cl = (client_t *)((uint8_t *)chan - offsetof(client_t, netchan));
    if (!sv_replay.armed || cl->state != cs_spawned || !cl->edict || !cl->edict->client) return;
    if (!sv_replay.active && !sv_replay.failed) SV_ReplayStart();
    uint32_t const p = sv_replay.active ? SV_ReplayPerspective(cl) : BZ_REPLAY_MAX_PERSPECTIVES;
    if (p == BZ_REPLAY_MAX_PERSPECTIVES) return;
    /* The snapshot SV_QueueFrameWithDatagram put into this message, if it is still the message it was queued in. */
    bool const snap = !reliable && cl->queued_frame.start < cl->queued_frame.end && cl->queued_frame.end <= size &&
                      data[cl->queued_frame.start] == svc_frame;
    uint32_t const start = snap ? cl->queued_frame.start : size, end = snap ? cl->queued_frame.end : size;
    if (!reliable) cl->queued_frame.start = cl->queued_frame.end = 0;
    SV_ReplayTick();
    if (start) Replay_Write(&sv_replay.writer, REPLAY_REC_EVENTS, p, 0, data, start);
    if (end < size) Replay_Write(&sv_replay.writer, REPLAY_REC_EVENTS, p, 0, data + end, size - end);
}

void SV_ReplayDatagram(client_t const *client, uint8_t const *data, uint32_t size) {
    uint32_t const index = (uint32_t)(client - svs.clients);
    if (!sv_replay.active || client < svs.clients || index >= MAX_CLIENTS || !sv_replay.playing[index]) return;
    svReplayPerspective_t *persp = &sv_replay.persp[sv_replay.playing[index] - 1];
    memcpy(persp->datagram, data, size);
    persp->datagram_size = size, persp->has_datagram = true;
}

/* A leaving client's perspective ends before the server tells it so: svc_disconnect is not an event of the replay. */
void SV_ReplayDropClient(client_t const *client) {
    uint32_t const index = (uint32_t)(client - svs.clients);
    if (client >= svs.clients && index < MAX_CLIENTS) sv_replay.playing[index] = 0;
    if (client >= svs.clients && index < MAX_CLIENTS) svs.clients[index].netchan.tap = NULL;
}

/* Build and write both views of one perspective with the datagram its client got this frame; true for keyframes. A
 * client whose link skipped its snapshot (sequenced UDP, SV_ClientLinkBusy) skips the views too: the game datagram is
 * never sent twice, and the next views delta against the last ones written. */
static bool SV_ReplayWriteViews(uint32_t p) {
    svReplayPerspective_t *persp = &sv_replay.persp[p];
    bool const keyframe = sv.time >= persp->next_keyframe;
    if (keyframe) persp->next_keyframe = sv.time + BZ_REPLAY_KEYFRAME_MSEC;
    persp->has_datagram = false;
    FOR_LOOP(v, REPLAY_NUM_VIEWS) {
        client_t *view = persp->view[v];
        int32_t base;
        if (keyframe) SV_ResetDeltaBase(view);
        SV_BuildClientFrame(view);
        SV_QueueFrameWithDatagram(view, persp->datagram, persp->datagram_size);
        memcpy(&base, view->netchan.message.data + 9, sizeof(base)); /* svc_frame, frame, time, then the base */
        Replay_Write(&sv_replay.writer, base == -1 ? REPLAY_REC_KEYFRAME : REPLAY_REC_FRAME, p, v,
                     view->netchan.message.data, view->netchan.message.cursize);
        SZ_Clear(&view->netchan.message);
    }
    return keyframe;
}

/* SV_Map started a game: record it unless sv_replay is 0. Every game starts here, loaded saves included. */
void SV_ReplayArm(void) {
    SV_ReplayStop();
    sv_replay.saved = false;
    sv_replay.armed = Cvar_Integer("sv_replay", 1) != 0;
}

/* Once per SV_SendClientMessages: tap every client, and on a new server frame write each playing perspective's
 * snapshots. A server no longer in its game ends the recording. */
void SV_ReplayFrame(void) {
    if (!sv_replay.armed) return;
    if (!svs.initialized || sv.state != ss_game) {
        SV_ReplayStop();
        return;
    }
    FOR_LOOP(i, svs.num_clients) {
        client_t *cl = &svs.clients[i];
        cl->netchan.tap = cl->state == cs_connected || cl->state == cs_spawned ? SV_ReplayTap : NULL;
        if (sv_replay.playing[i] && cl->state != cs_spawned) sv_replay.playing[i] = 0;
    }
    if (!sv_replay.active || sv.loading_hold || sv.framenum == sv_replay.framed) return;
    bool flush = false;
    SV_ReplayTick();
    FOR_LOOP(i, svs.num_clients) {
        uint32_t const p = sv_replay.playing[i];
        if (p && sv_replay.persp[p - 1].has_datagram) flush |= SV_ReplayWriteViews(p - 1);
    }
    sv_replay.framed = sv.framenum;
    if (flush) Replay_Flush(&sv_replay.writer); /* a crash keeps everything up to the last keyframe */
}

/* Automatically Save Replays (sv_replay_autosave, Options' Gameplay page): a copy of the finished replay where 1.29.2
 * keeps one, Replay\Autosaved\Custom for a game on this computer and ...\Multiplayer for a LAN game (one whose server
 * opened the network port), named Replay_YYYY_MM_DD_HHMM by when it is saved, not when the game began (measured:
 * games that began a minute earlier were named by the minute they ended). */
static void SV_ReplayAutosave(void) {
    time_t const date = time(NULL);
    char stamp[32], rel[64];
    PATHSTR dir, copy;
    if (!Cvar_Integer("sv_replay_autosave", 0)) return;
    strftime(stamp, sizeof(stamp), "Replay_%Y_%m_%d_%H%M", localtime(&date));
    snprintf(rel, sizeof(rel), "%s/Autosaved/%s", BZ_REPLAY_DIR, NET_IsConfigured(NS_SERVER) ? "Multiplayer" : "Custom");
    FS_UserPath(rel, dir, sizeof(dir));
    if (!FS_CreateDirectoryPath(dir) ||
        snprintf(copy, sizeof(copy), "%s/%s%s", dir, stamp, BZ_REPLAY_EXTENSION) >= (int)sizeof(copy)) {
        fprintf(stderr, "SV_Replay: no autosaved copy: cannot make %s or a file in it\n", dir);
        return;
    }
    if (Replay_Copy(sv_replay.path, copy)) fprintf(stderr, "SV_Replay: autosaved %s\n", copy);
}

/* Close the recording and make it LastReplay.owr; called before the server tells its clients the game is over. */
void SV_ReplayStop(void) {
    bool const was = sv_replay.active;
    FOR_LOOP(i, MAX_CLIENTS) svs.clients[i].netchan.tap = NULL;
    sv_replay.armed = sv_replay.failed = false;
    if (!was) return;
    sv_replay.active = false;
    sv_replay.header.flags |= REPLAY_FLAG_COMPLETE;
    if (Replay_Close(&sv_replay.writer, &sv_replay.header)) {
        remove(sv_replay.path); /* rename does not replace an existing file on Windows */
        if (rename(sv_replay.part, sv_replay.path)) {
            fprintf(stderr, "SV_Replay: cannot rename %s to %s\n", sv_replay.part, sv_replay.path);
        } else {
            fprintf(stderr, "SV_Replay: saved %s (%u s)\n", sv_replay.path, sv_replay.header.duration / 1000);
            sv_replay.saved = true;
            SV_ReplayAutosave();
        }
    } else {
        fprintf(stderr, "SV_Replay: the replay of %s could not be written\n", sv_replay.header.map);
        remove(sv_replay.part);
    }
    FOR_LOOP(p, BZ_REPLAY_MAX_PERSPECTIVES) FOR_LOOP(v, REPLAY_NUM_VIEWS) SAFE_DELETE(sv_replay.persp[p].view[v], MemFree);
    memset(sv_replay.playing, 0, sizeof(sv_replay.playing));
}

/* The game is over and its score screen sent (the game's FinishReplay, issue #843): the replay ends with what the
 * players were sent, so the Save Replay button and panel that follow are not in it and a replay's own score screen
 * offers OK only, as 1.29.2's; and LastReplay.owr (with its autosaved copy) is complete while the score screen shows,
 * as 1.29.2's autosaved copy was. A reliable message still queued, the score screen's, is recorded as if it went on
 * the wire now; nothing is recorded after. True when this game's replay was saved. */
bool SV_ReplayFinish(void) {
    if (sv_replay.active) {
        FOR_LOOP(i, svs.num_clients) {
            client_t *cl = &svs.clients[i];
            sizeBuf_t const *queued = Netchan_Reliable(&cl->netchan);
            if (cl->netchan.tap && queued->cursize) cl->netchan.tap(&cl->netchan, queued->data, queued->cursize, true);
        }
        SV_ReplayStop();
    }
    return sv_replay.saved;
}
