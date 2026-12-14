#include "server.h"

/* Send one reliable transient attention marker without adding snapshot or save state. */
void SV_MinimapPing(edict_t *ent, vec2_t const *position, float duration, color32_t color, uint32_t flags) {
    client_t *client = NULL;

    if (!ent || !position || !isfinite(position->x) || !isfinite(position->y) || !isfinite(duration) ||
        duration <= 0.0f || duration > MINIMAP_PING_DURATION_MAX || flags > 0xff) {
        fprintf(stderr, "SV_MinimapPing: invalid duration=%.3f flags=0x%x\n", duration, (unsigned)flags);
        return;
    }
    client = SV_ClientForEntityRecipient(ent);
    if (!client) {
        fprintf(stderr, "SV_MinimapPing: no recipient for player=%u\n", (unsigned)ent->s.player);
        return;
    }

    FOR_SEAT_CLIENTS(client->edict, cl) { /* each connection of a shared seat sees its player's pings */
        MSG_WriteByte(&cl->netchan.message, svc_minimap_ping);
        MSG_WriteFloat(&cl->netchan.message, position->x);
        MSG_WriteFloat(&cl->netchan.message, position->y);
        MSG_WriteFloat(&cl->netchan.message, duration);
        MSG_WriteByte(&cl->netchan.message, color.r);
        MSG_WriteByte(&cl->netchan.message, color.g);
        MSG_WriteByte(&cl->netchan.message, color.b);
        MSG_WriteByte(&cl->netchan.message, color.a);
        MSG_WriteByte(&cl->netchan.message, (int)flags);
        Netchan_Transmit(NS_SERVER, &cl->netchan);
    }
}
