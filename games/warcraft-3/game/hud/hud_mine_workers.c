/*
 * hud_mine_workers.c — the Gold Mine Workers option (issue #565), as Reforged 2.0 added it: over each mine the number
 * of workers its harvesting player has on it (docs/games/warcraft-3/economy-and-unit-presentation.md#gold-mine-workers).
 *
 * Each player's own choice, on until they turn it off: the Options row's cl_mine_workers, which the client tells the
 * game as "userinfo cl_mine_workers <0|1>" before begin and at each change (CVAR_USERINFO, G_UserinfoCommand). The game
 * counts (S_GoldMineOfWorker) and sends each machine that has it on a text tag of its own above every mine its player's
 * workers harvest; nobody else is told. The tags take game-owned ids above the script's MAX_TEXTTAGS.
 */
#include "hud_local.h"
#include "mine_workers.h"
#include "core/machine.h"
#include "script/texttag.h"

#define MINE_LABEL_SLOTS 64 // labels; one per (mine, machine) with workers on it: 24 players on 2 mines each, with room
#define MINE_LABEL_OFFSET 210.0f // world units over the mine's origin; just above a Gold Mine's roof (260 floated off)
#define MINE_LABEL_HEIGHT 0.03f // share of the viewport's height; larger than gain texts (0.024) so it reads at a glance

/* One label: a mine, the machine whose player's workers it counts, and what that machine last heard. */
typedef struct {
    edict_t *mine; /* NULL: the slot is free */
    uint32_t spawn; /* the mine's spawn_time, so a recycled edict is a new mine */
    uint32_t machine; /* G_ClientMachine */
    uint32_t sent;  /* the count the client shows; 0 is none */
    uint32_t count; /* this frame's count */
} mineLabel_t;

static mineLabel_t mine_labels[MINE_LABEL_SLOTS];
static uint32_t mine_workers_machines; /* the machines (G_ClientViewBit) with the option on. A preference, never saved:
                                        * the client sends it again before each begin. By player, a co-op guest's choice
                                        * showed the counts on the host's screen too or took them away (#3303) */

/* "userinfo cl_mine_workers <0|1>" (G_UserinfoCommand): the next frame sends the machine's labels or takes them away. */
void G_SetMineWorkers(edict_t *ent, bool on) {
    uint32_t const bit = G_ClientViewBit(ent->client);
    mine_workers_machines = on ? mine_workers_machines | bit : mine_workers_machines & ~bit;
}

/* The slot of a mine and machine, made when it is new; NULL, logged once, when every slot is taken. */
static mineLabel_t *MineLabel_Find(edict_t *mine, uint32_t machine) {
    static bool warned;
    mineLabel_t *free = NULL;
    FOR_LOOP(i, MINE_LABEL_SLOTS) {
        mineLabel_t *l = &mine_labels[i];
        if (l->mine == mine && l->spawn == mine->spawn_time && l->machine == machine) return l;
        if (!l->mine && !free) free = l;
    }
    if (free) *free = (mineLabel_t){ .mine = mine, .spawn = mine->spawn_time, .machine = machine };
    else if (!warned) fprintf(stderr, "Gold Mine Workers: more than %d mines with workers; the rest show none\n",
                              MINE_LABEL_SLOTS), warned = true;
    return free;
}

/* What changed on the labels of the machine whose view is in place, to it: each count above its mine, or its removal. */
static void MineLabels_Send(edict_t *ent) {
    uint32_t const machine = G_ClientMachine(ent->client);
    FOR_LOOP(i, MINE_LABEL_SLOTS) {
        mineLabel_t *l = &mine_labels[i];
        if (!l->mine || l->machine != machine || l->count == l->sent) continue;
        texttag_t tag = { .has_text = true, .has_position = true, .permanent = true, .unit = l->mine,
                          .height = MINE_LABEL_HEIGHT, .height_offset = MINE_LABEL_OFFSET, .color = COLOR32_WHITE };
        snprintf(tag.text, sizeof(tag.text), "%u", (unsigned)l->count);
        G_UnicastTextTag(ent, &tag, MAX_TEXTTAGS + (int32_t)i, l->count == 0);
        l->sent = l->count;
    }
}

/* Every frame: count the workers of each player for its machines that have the option on, per mine, and tell each what
 * changed. A player who turns it off counts none, so the labels it has are taken away, and so are one's in a cutscene,
 * which hides the rest of the interface: on from the start, they stood over every mine its camera passed. */
void G_UpdateMineWorkerLabels(void) {
    uint32_t const clients = MIN((uint32_t)game.max_clients, (uint32_t)MAX_CLIENTS);
    uint32_t wanted[MAX_CLIENTS] = { 0 }, changed = 0; /* wanted: by player number, its machines that show the counts */
    FOR_LOOP(i, clients) {
        gameClient_t const *client = &game.clients[i];
        if (client->ps.client_ui_state == CLIENT_UI_GAME && client->ps.number < MAX_CLIENTS)
            wanted[client->ps.number] |= mine_workers_machines & G_ClientSelectionMask(client);
    }
    FOR_LOOP(i, MINE_LABEL_SLOTS) mine_labels[i].count = 0;
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *worker = g_edicts + i, *mine;
        if (!worker->inuse || worker->s.player >= MAX_CLIENTS || !wanted[worker->s.player] ||
            !(mine = S_GoldMineOfWorker(worker)))
            continue;
        FOR_LOOP(machine, MAX_PEERS) {
            mineLabel_t *l = wanted[worker->s.player] & (1u << machine) ? MineLabel_Find(mine, machine) : NULL;
            if (l) l->count++;
        }
    }
    FOR_LOOP(i, MINE_LABEL_SLOTS)
        if (mine_labels[i].mine && mine_labels[i].count != mine_labels[i].sent) changed |= 1u << mine_labels[i].machine;
    FOR_LOOP(i, clients) {
        gameClient_t *client = &game.clients[i];
        if (!(changed & G_ClientSelectionMask(client))) continue;
        edict_t *ent = G_GetPlayerEntityByNumber(client->ps.number);
        if (ent && ent->client == client) FOR_CLIENT_VIEWS(client) MineLabels_Send(ent);
    }
    /* Nothing on it and the client shows nothing, or its machine left: the slot is free. */
    FOR_LOOP(i, MINE_LABEL_SLOTS) if (!mine_labels[i].count) mine_labels[i].mine = NULL;
}

/* At a client's begin (a new map, a load, a LAN rejoin): its labels are gone, so every label is sent again. */
void G_ResendMineWorkerLabels(void) {
    FOR_LOOP(i, MINE_LABEL_SLOTS) mine_labels[i].sent = 0;
}
