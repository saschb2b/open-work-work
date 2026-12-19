/* Included by online_gameplay.h in the opt-in EOS test executable. */

/* One home for the guest worker's two processes: test_home.c deliberately gives unrelated processes different ones.
 * The Linux SDK keeps its Device ID under XDG_DATA_HOME, which test_home.c points at a folder of the process too. Only
 * the engine's home used to be shared, so the restarted guest had its token but signed in as a new Product User ID,
 * and the host refused its P2P request. Runs before Online_Begin, which is when the SDK reads the variable. */
static bool Online_LiveHome(void) {
    cstring_t home = getenv("OWW_EOS_TEST_HOME");
    if (!home || !*home || SDL_setenv("XDG_DATA_HOME", home, 1)) return false;
    FS_SetHomeDirectory(home);
    return !strcmp(home, FS_HomePath());
}

/* The host admits only the Product User ID it holds, so a restarted guest that signed in as someone else can never
 * rejoin: name both here instead of waiting for the 180-second deadline. */
static bool Online_LiveSameGuest(bool returning) {
    char id[EOS_PRODUCTUSERID_MAX_LENGTH + 1], kept[sizeof(id)] = "";
    int32_t size = sizeof(id);
    PATHSTR path;
    if (!Online_Result("read guest identity", EOS_ProductUserId_ToString(online.user, id, &size))) return false;
    FS_UserPath("eos-guest.txt", path, sizeof(path));
    FILE *file = fopen(path, returning ? "r" : "w");
    if (!file) {
        fprintf(stderr, "EOS rejoin: cannot open %s\n", path);
        return false;
    }
    bool const done = returning ? fgets(kept, sizeof(kept), file) != NULL : fputs(id, file) >= 0;
    if (fclose(file) || !done) return false;
    if (!returning || !strcmp(id, kept)) return true;
    fprintf(stderr, "EOS rejoin: the restarted guest signed in as %s, but the host holds %s\n", id, kept);
    return false;
}

static bool Online_LiveRejoin(void) {
    extern menuImport_t mi; /* the browser's actual client callbacks, filled by M_GetAPI */
    clRejoin_t saved;
    if (!CL_RejoinOnline(&saved)) return false;
    uint32_t const start = SDL_GetTicks();
    uint32_t refreshed = start;
    mi.Online_Refresh(true, true);
    bool established = false;
    while (Online_LivePump()) {
        onlinePeer_t *peer = Online_Peer(online.owner, NS_CLIENT);
        if (!established && peer && peer->network_type != EOS_NCT_NoConnection) {
            if (!Online_LivePath(peer)) return false;
            fprintf(stderr, "EOS rejoin P2P established in %u ms via %s\n", SDL_GetTicks() - start,
                    peer->network_type == EOS_NCT_RelayedConnection ? "relay" : "direct");
            established = true;
        }
        /* Join resets the probe peer and refuses while a directory search is pending. */
        if (online.search_pending || !Online_LiveIdle()) continue;
        if (SDL_GetTicks() - refreshed >= 15000) {
            refreshed = SDL_GetTicks();
            mi.Online_Refresh(true, false);
            continue;
        }
        if (!established) continue;
        FOR_LOOP(i, mi.Online_NumGames()) {
            menuLanGame_t row;
            if (!mi.Online_Game(i, &row) || !row.rejoin || strcmp(row.game, saved.game) ||
                strcmp(row.address, saved.host)) continue;
            mi.Online_Join(i);
            return online.rejoining && !online.lobby[0];
        }
    }
    return false;
}

static bool Online_LiveReturn(uint32_t unit) {
    rejoinSlot_t const *slot = &svs.rejoin.players[1];
    netadr_t const original = slot->address;
    while (!slot->away) {
        if (slot->gone || !Online_LivePump() || cls.state != ca_active) return false;
    }
    puts("\nEOS rejoin slot held");
    fflush(stdout);
    while (Online_LivePump() && cls.state == ca_active && !slot->gone) {
        if (slot->away || slot->client >= MAX_CLIENTS) continue;
        client_t const *guest = &svs.clients[slot->client];
        if (guest->state != cs_spawned || !guest->edict ||
            fabsf(guest->edict->client->ps.vieworigin.x - 512) > 1) continue;
        entityState_t const *ent = &cl.ents[unit].current;
        if (guest->playernum != 1 || !NET_CompareAdr(&original, &guest->netchan.remote_address) ||
            !Online_LivePath(Online_Peer(EOS_ProductUserId_FromString(original.peer), NS_SERVER)) ||
            ent->player != 1 || fabsf(ent->origin.x - 768) > 32 || fabsf(ent->origin.y) > 32) return false;
        fprintf(stderr, "EOS rejoin: same guest controls player 1's original Footman again\n");
        return true;
    }
    return false;
}
