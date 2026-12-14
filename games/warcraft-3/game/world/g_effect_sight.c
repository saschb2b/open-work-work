/*
 * g_effect_sight.c - which players see a special effect (#2138, docs/architecture/fog-leaks.md).
 *
 * An effect from G_SpawnModelEffect has no owner, but its edict keeps G_Spawn's player 0, and the snapshot's
 * ownership shortcut (G_FowPlayerCanSeeEntity: an entity of a player whose sight you share is always seen) sent
 * Player 0, and every player Player 0 shares vision with, every effect on the map: spell art in fog, buff art on
 * enemies in fog. Art attached to a unit is drawn on that unit, so it is seen exactly when the unit is; it showed
 * wherever its cell was seen, which marked an invisible enemy's spot with its buff art.
 *
 * The same point rule decides who hears a sound at a point (game_export.CanSeePoint, server/sv_ents.c, #2203).
 */
#include "world/effect_sight.h"
#include "g_minimap_markers.h"

bool G_SnapshotCanSeePoint(uint32_t player, vec3_t const *point) {
    gameClient_t const *client = player < MAX_PLAYERS ? G_GetPlayerClientByNumber(player) : NULL;
    vec2_t const at = { point->x, point->y };
    if (player >= MAX_PLAYERS) return true;
    return (client && (client->chat_cheats & CHAT_CHEAT_SEE_ALL)) || G_FowPointIsVisible(player, &at);
}

bool G_EffectInSnapshot(uint32_t player, edict_t const *effect) {
    if (effect->goalentity && effect->movetype == MOVETYPE_LINK)
        return G_SnapshotCanSeeEntity(player, effect->goalentity);
    /* A coin of a kill bounty is its recipient's, as the bounty text is (m_unit.c, hud_resource_text.c). */
    if (player >= MAX_PLAYERS || (effect->svflags & SVF_OWNER_ONLY))
        return G_FowPlayerCanSeeEntity(player, effect);
    /* Art on the ground shows where its cell is seen, or everywhere under iseedeadpeople, as units do: what every
     * player but Player 0 got before. */
    return G_SnapshotCanSeePoint(player, &MAKE(vec3_t, effect->s.origin2.x, effect->s.origin2.y, 0));
}
