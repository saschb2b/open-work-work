/*
 * sv_ents.c — Server-side entity snapshot and synchronization.
 *
 * Each frame the server collects the set of entities visible to each client
 * (SV_BuildClientFrame), compares it to the previous frame, and sends only
 * the changed fields using delta compression (SV_EmitPacketEntities).
 *
 * The result is an svc_frame message containing svc_playerinfo (camera /
 * player state) followed by svc_packetentities (entity deltas).  The client
 * applies these deltas in cl_parse.c to keep its local entity table up to
 * date.
 */
#include <stdlib.h>

#include "server.h"
#include <limits.h>

#define VISUAL_DISTANCE 1500
#define SNAPSHOT_NEAR_ENTITY_DISTANCE 256 // world units; nearby world presentation outranks distant contacts under saturation
/* Merge sentinel for an exhausted old or new entity list: above every real entity number. It was 9999 while
 * entities went up to MAX_GAME_ENTITIES (16000), which hung or crashed the delta once numbers passed it. */
#define HIGH_NUMBER INT_MAX
_Static_assert(MAX_GAME_ENTITIES < HIGH_NUMBER, "the delta merge sentinel must exceed every entity number");
/* A full snapshot (no delta base) of MAX_PACKET_ENTITIES must fit one message with room for the header, player state
 * and game datagram; an entity delta never exceeds its state plus the change mask and number. */
_Static_assert((sizeof(entityState_t) + 8) * MAX_PACKET_ENTITIES + 16 * 1024 <= MAX_MSGLEN,
               "a full snapshot of MAX_PACKET_ENTITIES must fit MAX_MSGLEN");
/* The camera's view, roughly: what lies within this box of the view origin is on screen and ranks first. */
#define SNAPSHOT_VIEW_HALF_WIDTH 2048.0f // world units
#define SNAPSHOT_VIEW_HALF_DEPTH 1536.0f // world units

typedef struct {
    edict_t *edict;
    float score;
    bool priority;
    uint8_t tier;
} visibleEntityCandidate_t;

/* When more entities are visible than a snapshot holds, the lowest tier goes first. Your own units used to outrank
 * everything wherever they were, so a spawn map with 1,600 footmen at home dropped the enemies on screen. */
enum {
    SNAPSHOT_TIER_OTHER,     /* off screen: scenery, effects, projectiles */
    SNAPSHOT_TIER_OWNED,     /* your own units off screen (control groups, minimap) */
    SNAPSHOT_TIER_ON_SCREEN, /* anything in the camera's view */
    SNAPSHOT_TIER_NEAR,      /* world presentation right at the camera focus */
};

/* Determine whether a client should receive updates for the given entity.
 * Games with visibility rules own that decision; otherwise, always send the
 * client's own entities and use a simple distance check for other entities. */
static bool SV_CanClientSeeEntity(client_t const *client, edict_t const *edict) {
    edict_t *clent = client->edict;
    if (ge->CanSeeEntity) {
        return ge->CanSeeEntity(client->full_vision ? BZ_REPLAY_OBSERVER : clent->client->ps.number, edict);
    }
    if (client->full_vision)
        return true;
    if (edict->s.player == clent->client->ps.number)
        return true;
    if (fabs(edict->s.origin.x - clent->client->ps.vieworigin.x) > VISUAL_DISTANCE)
        return false;
    if (fabs(edict->s.origin.y - clent->client->ps.vieworigin.y) > VISUAL_DISTANCE)
        return false;
    return true;
}

static float SV_ClientEntityVisibilityScore(client_t const *client, edict_t const *edict) {
    edict_t *clent = client->edict;
    float dx = edict->s.origin.x - clent->client->ps.vieworigin.x;
    float dy = edict->s.origin.y - clent->client->ps.vieworigin.y;
    return dx * dx + dy * dy;
}

static int SV_CompareCandidateByNumber(void const *a, void const *b) {
    visibleEntityCandidate_t const *ea = a;
    visibleEntityCandidate_t const *eb = b;
    return ea->edict->s.number - eb->edict->s.number;
}

/* Candidate heap root is the lowest-priority, farthest retained entity. */
static bool SV_CandidateWorse(visibleEntityCandidate_t const *a, visibleEntityCandidate_t const *b) {
    if (a->tier != b->tier) return a->tier < b->tier;
    if (a->priority != b->priority) return !a->priority;
    return a->score > b->score;
}

/* Keep the worst retained candidate at the root so overflow replacement is logarithmic. */
static void SV_AddVisibleEntityCandidate(visibleEntityCandidate_t *candidates,
                                         int *num_candidates,
                                         edict_t *edict,
                                         float score,
                                         bool priority,
                                         uint8_t tier)
{
    visibleEntityCandidate_t candidate = { edict, score, priority, tier };
    if (*num_candidates < MAX_PACKET_ENTITIES) {
        int index = (*num_candidates)++;
        candidates[index] = candidate;
        while (index > 0) {
            int parent = (index - 1) / 2;
            if (!SV_CandidateWorse(&candidates[index], &candidates[parent]))
                break;
            visibleEntityCandidate_t tmp = candidates[parent];
            candidates[parent] = candidates[index]; candidates[index] = tmp;
            index = parent;
        }
        return;
    }
    if (!SV_CandidateWorse(&candidates[0], &candidate))
        return;
    candidates[0] = candidate;
    for (int index = 0;;) {
        int left = index * 2 + 1, right = left + 1, worst = index;
        if (left < *num_candidates && SV_CandidateWorse(&candidates[left], &candidates[worst])) worst = left;
        if (right < *num_candidates && SV_CandidateWorse(&candidates[right], &candidates[worst])) worst = right;
        if (worst == index)
            break;
        visibleEntityCandidate_t tmp = candidates[index];
        candidates[index] = candidates[worst]; candidates[worst] = tmp;
        index = worst;
    }
}

entityState_t *SV_NextClientEntity(void) {
    int index = svs.next_client_entities++ % svs.num_client_entities;
    return &svs.client_entities[index];
}

/* Static scenery the server ranks off screen keeps the frame this client's previous snapshot carried for it (`prev`,
 * sorted by number like the frame being built; `*cursor` walks it), so hundreds of explored trees emit no per-tick
 * frame deltas over LAN. The frame is the model's animation time and the renderer derives the sequence from it, so
 * the frozen value must be one the game authored. It was 0, outside every sequence: the renderer drew the bind pose
 * with static geoset alpha, showing portrait- or death-only geosets wherever the view box ranked scenery off screen
 * that the camera still showed (#434). Scenery new to the snapshot, or a slot now holding another model, takes its
 * current frame. */
static uint32_t SV_FrozenSceneryFrame(clientFrame_t const *prev, uint32_t *cursor, entityState_t const *state) {
    for (; prev && *cursor < prev->num_entities; ++*cursor) {
        entityState_t const *old = &svs.client_entities[(prev->first_entity + *cursor) % svs.num_client_entities];
        if (old->number > state->number)
            break;
        if (old->number == state->number)
            return old->model == state->model ? old->frame : state->frame;
    }
    return state->frame;
}

/* Populate a client frame snapshot with all entities visible to the client.
 * The snapshot records the player state and a list of entity states that will
 * be delta-encoded and sent by SV_WriteFrameToClient. */
void SV_BuildClientFrame(client_t *client) {
    edict_t *clent = client->edict;
    clientFrame_t const *prev = client->built_frames ? &client->frames[(client->built_frames - 1) & UPDATE_MASK] : NULL;
    /* Snapshots live in a ring indexed by how many this client has had built, not by game frame: a rate-limited
     * client skips frames, and skipped frame numbers must not evict the snapshot it will delta against. */
    clientFrame_t *frame = &client->frames[client->built_frames++ & UPDATE_MASK];
    uint32_t cursor = 0;
    /* Keep the per-client, per-frame candidate workspace off the stack. */
    static visibleEntityCandidate_t candidates[MAX_PACKET_ENTITIES];
    int num_candidates = 0;
    int first_entity = 1;

    frame->ps = clent->client->ps;
    frame->num_entities = 0;
    frame->framenum = sv.framenum;
    frame->valid = true;
    if (!svs.client_entities || svs.num_client_entities == 0) {
        frame->first_entity = 0;
        return;
    }
    frame->first_entity = svs.next_client_entities;
    for (int index = first_entity; index < ge->num_edicts; index++) {
        edict_t *edict = EDICT_NUM(index);
#ifdef WC3_DEBUG_MINING
        bool const mining_entity = edict->s.class_id == MAKEFOURCC('n','g','o','l');
#endif
        if (!edict->inuse)
            continue;
        if (edict->svflags & SVF_NOCLIENT) {
#ifdef WC3_DEBUG_MINING
            if (mining_entity) fprintf(stderr, "WC3_MINING snapshot-skip client=%d ent=%d reason=noclient "
                                           "hidden=%d model=%d flags=%u\n", client->edict->client->ps.number, index,
                                           !!(edict->s.renderfx & RF_HIDDEN), !!edict->s.model,
                                           (unsigned)edict->s.flags);
#endif
            continue;
        }
        /* Owner-only entities are private snapshot state, unlike ordinary owned units. */
        if ((edict->svflags & SVF_OWNER_ONLY) && edict->s.player != clent->client->ps.number)
            continue;
        if (!edict->s.model && !edict->s.sound && !edict->s.event) {
#ifdef WC3_DEBUG_MINING
            if (mining_entity) fprintf(stderr, "WC3_MINING snapshot-skip client=%d ent=%d reason=no-presentation "
                                           "hidden=%d noclient=%d\n", client->edict->client->ps.number, index,
                                           !!(edict->s.renderfx & RF_HIDDEN),
                                           !!(edict->svflags & SVF_NOCLIENT));
#endif
            continue;
        }
        if (!SV_CanClientSeeEntity(client, edict) && index > ge->max_clients) {
#ifdef WC3_DEBUG_MINING
            if (mining_entity) fprintf(stderr, "WC3_MINING snapshot-skip client=%d ent=%d reason=out-of-view "
                                           "origin=(%.1f,%.1f) camera=(%.1f,%.1f) hidden=%d model=%d\n",
                                           client->edict->client->ps.number, index, edict->s.origin.x, edict->s.origin.y,
                                           clent->client->ps.vieworigin.x, clent->client->ps.vieworigin.y,
                                           !!(edict->s.renderfx & RF_HIDDEN), !!edict->s.model);
#endif
            continue;
        }
#ifdef WC3_DEBUG_MINING
        if (mining_entity) fprintf(stderr, "WC3_MINING snapshot-add client=%d ent=%d hidden=%d "
                                       "noclient=%d model=%d origin=(%.1f,%.1f)\n", client->edict->client->ps.number, index,
                                       !!(edict->s.renderfx & RF_HIDDEN),
                                       !!(edict->svflags & SVF_NOCLIENT), !!edict->s.model,
                                       edict->s.origin.x, edict->s.origin.y);
#endif
        {
            bool const priority = ge->IsSnapshotPriorityEntity &&
                ge->IsSnapshotPriorityEntity(clent->client->ps.number, edict);
            float const dx = fabsf(edict->s.origin.x - clent->client->ps.vieworigin.x);
            float const dy = fabsf(edict->s.origin.y - clent->client->ps.vieworigin.y);
            uint8_t const tier =
                !priority && dx <= SNAPSHOT_NEAR_ENTITY_DISTANCE && dy <= SNAPSHOT_NEAR_ENTITY_DISTANCE
                    ? SNAPSHOT_TIER_NEAR
                : dx <= SNAPSHOT_VIEW_HALF_WIDTH && dy <= SNAPSHOT_VIEW_HALF_DEPTH ? SNAPSHOT_TIER_ON_SCREEN
                : edict->s.player == clent->client->ps.number ? SNAPSHOT_TIER_OWNED
                : SNAPSHOT_TIER_OTHER;
            SV_AddVisibleEntityCandidate(candidates, &num_candidates, edict,
                                         SV_ClientEntityVisibilityScore(client, edict), priority, tier);
        }
    }

    qsort(candidates,
          (size_t)num_candidates,
          sizeof(candidates[0]),
          SV_CompareCandidateByNumber);
    /* The previous snapshot's entities must outlast this one's writes into the ring every client shares. */
    if (prev && svs.next_client_entities + num_candidates - prev->first_entity > svs.num_client_entities)
        prev = NULL;

    for (int index = 0; index < num_candidates; index++) {
        edict_t *edict = candidates[index].edict;
        entityState_t *state = SV_NextClientEntity();
        *state = edict->s;
        ge->CustomizeEntity(clent->client->ps.number, edict, state);
        if ((edict->svflags & SVF_STATIC_SCENERY) && candidates[index].tier < SNAPSHOT_TIER_ON_SCREEN)
            state->frame = SV_FrozenSceneryFrame(prev, &cursor, state);
        if (edict->selected & (1 << clent->client->ps.number)) {
            state->renderfx |= RF_SELECTED;
        }
        frame->num_entities++;
    }
}

/* Write the delta-compressed entity list for this frame.
 * Entities present in both old and new frames are written as deltas.
 * New entities are written against the server baseline.
 * Entities removed since the last frame receive a U_REMOVE flag. */
void SV_EmitPacketEntities(clientFrame_t const *from, clientFrame_t const *to, sizeBuf_t *msg) {
    int const from_num_entities = from ? from->num_entities : 0;
    entityState_t nullstate = { 0 };
    int debug_entities = Cvar_Integer("sv_debug_entities", 0);
    int added = 0;
    int removed = 0;
    int changed = 0;

    MSG_WriteByte (msg, svc_packetentities);

    for (int newindex = 0, oldindex = 0;
         newindex < to->num_entities ||
         oldindex < from_num_entities;)
    {
        entityState_t *newent = NULL;
        entityState_t *oldent = NULL;
        int newnum = 0, oldnum = 0;
        if (newindex >= to->num_entities) {
            newnum = HIGH_NUMBER;
        } else{
            newent = &svs.client_entities[(to->first_entity+newindex)%svs.num_client_entities];
            newnum = newent->number;
        }
        if (oldindex >= from_num_entities) {
            oldnum = HIGH_NUMBER;
        } else {
            oldent = &svs.client_entities[(from->first_entity+oldindex)%svs.num_client_entities];
            oldnum = oldent->number;
        }
        if (newnum == oldnum) {
            if (debug_entities && oldent && newent &&
                (oldent->model != newent->model ||
                 oldent->class_id != newent->class_id)) {
                fprintf(stderr,
                        "SV entity change frame=%u ent=%d model=%u->%u class=%u->%u\n",
                        (unsigned)sv.framenum,
                        newnum,
                        (unsigned)oldent->model,
                        (unsigned)newent->model,
                        (unsigned)oldent->class_id,
                        (unsigned)newent->class_id);
                changed++;
            }
            MSG_WriteDeltaEntity(msg, oldent, newent, false);
            oldindex++;
            newindex++;
            continue;
        }
        if (newnum < oldnum) { // this is a new entity, send it from the baseline
            entityState_t const *base = &nullstate;
            if (sv.baselines && newnum >= 0 && newnum < ge->max_edicts) {
                base = &sv.baselines[newnum];
            }
            if (debug_entities && newent) {
                fprintf(stderr,
                        "SV entity add frame=%u ent=%d model=%u class=%u origin=(%.1f %.1f %.1f) radius=%.1f\n",
                        (unsigned)sv.framenum,
                        newnum,
                        (unsigned)newent->model,
                        (unsigned)newent->class_id,
                        newent->origin.x,
                        newent->origin.y,
                        newent->origin.z,
                        newent->radius);
                added++;
            }
            /* Forced, as Quake II does: an entity unchanged since its baseline is still listed, because the client
             * starts a full snapshot empty and draws only what the snapshot names. Unforced, it wrote nothing for such
             * an entity, so the client had to keep every baseline and never dropped one this player may not see. */
            MSG_WriteDeltaEntity(msg, base, newent, true);
            newindex++;
            continue;
        }
        if (newnum > oldnum) { // the old entity isn't present in the new message
            if (debug_entities && oldent) {
                fprintf(stderr,
                        "SV entity remove frame=%u ent=%d model=%u class=%u origin=(%.1f %.1f %.1f)\n",
                        (unsigned)sv.framenum,
                        oldnum,
                        (unsigned)oldent->model,
                        (unsigned)oldent->class_id,
                        oldent->origin.x,
                        oldent->origin.y,
                        oldent->origin.z);
                removed++;
            }
            MSG_WriteLong(msg, 1u << U_REMOVE);
            MSG_WriteShort(msg, oldnum);
            oldindex++;
            continue;
        }
    }
    MSG_WriteEntityBits(msg, 0, 0);    // end of packetentities
    if (debug_entities > 1 && (added || removed || changed)) {
        fprintf(stderr,
                "SV entity summary frame=%u add=%d remove=%d change=%d to=%u from=%d\n",
                (unsigned)sv.framenum,
                added,
                removed,
                changed,
                (unsigned)to->num_entities,
                from_num_entities);
    }
}

void SV_WritePlayerstateToClient(clientFrame_t const *from, clientFrame_t const *to, sizeBuf_t *msg) {
    player_t const *ps = &to->ps;
    player_t const *ops = NULL;
    player_t dummy;
    if (!from) {
        memset(&dummy, 0, sizeof(dummy));
        ops = &dummy;
    } else {
        ops = &from->ps;
    }
    MSG_WriteByte(msg, svc_playerinfo);
    MSG_WriteDeltaPlayerState(msg, ops, ps);
}

/* Queue the frame packet (svc_frame header + player state + entity list) on the
 * client's outgoing channel. On a lossless channel the client now holds it; over
 * UDP SV_WriteFrameToClient records the packet that carried it. The game datagram is asked for once per client and
 * frame (it may advance per-player state); the replay recorder reuses these bytes for its views of the player. */
void SV_QueueFrameForClient(client_t *client) {
    uint8_t data[MAX_GAME_DATAGRAM_SIZE];
    uint32_t size = ge->WriteClientDatagram(client->edict, data, sizeof(data));
    if (size > sizeof(data)) {
        fprintf(stderr, "SV_WriteFrameToClient: game datagram too large (%u)\n", (unsigned)size);
        size = 0;
    }
    SV_ReplayDatagram(client, data, size);
    SV_QueueFrameWithDatagram(client, data, size);
}

/* The frame packet of SV_QueueFrameForClient with a game datagram already written. */
void SV_QueueFrameWithDatagram(client_t *client, uint8_t const *data, uint32_t size) {
    uint32_t const slot = (client->built_frames - 1) & UPDATE_MASK;
    clientFrame_t *frame = &client->frames[slot];
    /* Delta against a frame the client has acknowledged (Q2), never merely the last one sent: a lost snapshot then
     * costs a larger delta instead of a desynchronised entity table. The client keeps its last UPDATE_BACKUP
     * snapshots and the server its entity ring, so a base that is too many snapshots back means a full resend. */
    clientFrame_t *oldframe = NULL;
    if (client->lastframe != (uint32_t)-1 && client->built_frames - client->delta_base.ordinal < UPDATE_BACKUP - 2 &&
        svs.next_client_entities - client->frames[client->delta_base.slot].first_entity <= svs.num_client_entities) {
        oldframe = &client->frames[client->delta_base.slot];
        if (!oldframe->valid || oldframe->framenum != client->lastframe) oldframe = NULL;
    }
    uint32_t start_size = client->netchan.message.cursize;

    MSG_WriteByte(&client->netchan.message, svc_frame);
    MSG_WriteLong(&client->netchan.message, sv.framenum);
    MSG_WriteLong(&client->netchan.message, sv.time);
    MSG_WriteLong(&client->netchan.message, oldframe ? oldframe->framenum : (uint32_t)-1);
    SZ_Write(&client->netchan.message, data, size);
    SV_WritePlayerstateToClient(oldframe, frame, &client->netchan.message);
    SV_EmitPacketEntities(oldframe, frame, &client->netchan.message);
    /* Where the snapshot lies in the message: the replay recorder's tap leaves it out of the client's events. */
    client->queued_frame.start = start_size, client->queued_frame.end = client->netchan.message.cursize;

    if (!Netchan_IsSequenced(&client->netchan)) { // lossless transport: the client holds what we sent
        client->lastframe = sv.framenum;
        client->delta_base.slot = slot;
        client->delta_base.ordinal = client->built_frames;
    }

    if (client->netchan.message.overflowed ||
        client->netchan.message.cursize + 1024 >= client->netchan.message.maxsize) {
        fprintf(stderr,
                "SV_WriteFrameToClient: frame=%u entities=%u old_entities=%u bytes=%u start=%u max=%u overflow=%d\n",
                (unsigned)sv.framenum,
                (unsigned)frame->num_entities,
                oldframe ? (unsigned)oldframe->num_entities : 0,
                (unsigned)client->netchan.message.cursize,
                (unsigned)start_size,
                (unsigned)client->netchan.message.maxsize,
                client->netchan.message.overflowed ? 1 : 0);
    }
}

/* Queue and send this frame to the client; returns the bytes sent. Over UDP, remember the packet that carried the
 * frame, so its acknowledgement says the client holds it. This was recorded before sending, against the packet's
 * expected sequence, so a frame the netchan dropped (overflowed message) still became a delta base. */
uint32_t SV_WriteFrameToClient(client_t *client) {
    struct netchan *chan = &client->netchan;
    uint32_t const sequence = chan->outgoing_sequence + 1;
    SV_QueueFrameForClient(client);
    uint32_t const bytes = Netchan_Transmit(NS_SERVER, chan);
    if (Netchan_IsSequenced(chan) && chan->unreliable_sequence == sequence) {
        typeof(*client->sent_frames) *sent = &client->sent_frames[sequence % (sizeof(client->sent_frames) / sizeof(*client->sent_frames))];
        *sent = (typeof(*sent)){ .sequence = sequence, .framenum = sv.framenum, .slot = (client->built_frames - 1) & UPDATE_MASK,
                                 .ordinal = client->built_frames };
    }
    return bytes;
}

/* True while a rate-limited client's link is still draining its previous snapshot (Q2 SV_RateDrop). */
bool SV_ClientLinkBusy(client_t const *client) {
    return Netchan_IsSequenced(&client->netchan) && Cvar_Integer("sv_rate", 0) > 0 && svs.realtime < client->rate_clear_msec;
}

/* Forget which snapshots the client holds: the next one goes in full, and acknowledgements of packets sent so far
 * (a previous session's, or deltas the client could not decode) no longer name a delta base. */
void SV_ResetDeltaBase(client_t *client) {
    client->lastframe = (uint32_t)-1;
    memset(client->sent_frames, 0, sizeof(client->sent_frames));
}

/* The client acknowledged a packet: if it carried a snapshot, that snapshot is the new delta base. */
void SV_AcknowledgeFrames(client_t *client) {
    uint32_t const sequence = client->netchan.incoming_acknowledged;
    size_t const count = sizeof(client->sent_frames) / sizeof(*client->sent_frames);
    if (!sequence || client->sent_frames[sequence % count].sequence != sequence) return;
    typeof(*client->sent_frames) const *sent = &client->sent_frames[sequence % count];
    if (client->lastframe != (uint32_t)-1 && (int32_t)(sent->ordinal - client->delta_base.ordinal) <= 0) return;
    client->lastframe = sent->framenum;
    client->delta_base.slot = sent->slot;
    client->delta_base.ordinal = sent->ordinal;
}
