/* Included by online_gameplay.h in the opt-in EOS test executable. */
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
