/* units/last_seen.c - the buildings a player remembers in the fog (#3249, docs/games/warcraft-3/last-seen-buildings.md).
 *
 * 1.29.2 draws a building in the fog as the player last saw it. Nothing that happens to it there shows: not that it
 * walks off, uproots, is finished, upgraded, given away or killed, and not its fire. The picture stays until the player
 * sees its place again, so a building seen somewhere else in the meantime stands there twice. Ours drew a known building
 * as it was, wherever it was, which told the player all of that, and one that died or walked off vanished.
 *
 * A building keeps a look for the players who remember it, and each of them is sent that in place of the building
 * (game_export.RecallEntity). When it is gone from there, the looks pass to an edict of their own, the left picture. */
#include "units/last_seen.h"
#include "g_local.h"
#include "skills/s_skills.h"
#include "units/unit_model.h"
#include "world/effect_sight.h"
#include "world/unit_tint.h"

#define LAST_SEEN_RELATION (EF_HOSTILE | EF_NEUTRAL | EF_ALLIED) // what the entity is to the player who looks at it
#define LAST_SEEN_POINTER (EF_HOVER_HEALTH | EF_HOVER_MANA | EF_OVERLAY_A | EF_OVERLAY_B | EF_OVERLAY_C | EF_OVERLAY_MANA) // its bars under the pointer

static bool last_seen_stands(edict_t const *ent) { return ent->class_id && (ent->runtime.flags & UNIT_BALANCE_BUILDING); }

bool G_IsLeftPicture(edict_t const *ent) { return ent->vision && !ent->class_id; }

bool G_IsRecalled(uint32_t player, edict_t const *ent) {
    return ent->vision && player < MAX_PLAYERS && (ent->vision->recalled & (1u << player));
}

lastLook_t const *G_LastLook(uint32_t player, edict_t const *ent) {
    if (!G_IsRecalled(player, ent)) return NULL;
    lastSeen_t const *seen = G_GetLastSeen(ent);
    FOR_LOOP(i, LAST_SEEN_LOOKS) if (seen->looks[i].players & (1u << player)) return seen->looks + i;
    return NULL;
}

/* Record buildings in sight before a new fog pass retires temporary reveals. FOGGED alone explores terrain without
 * identifying a building (#1108, unseen-building.j). What lies there of a dead one is remembered like the building. */
void G_RememberBuildings(uint32_t viewers) {
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = &g_edicts[i];
        if (!ent->inuse || (ent->svflags & SVF_NOCLIENT) || !last_seen_stands(ent)) continue;
        uint32_t pending = viewers & ~(ent->vision ? ent->vision->seen : 0u);
        while (pending) {
            uint32_t const viewer = __builtin_ctz(pending);
            pending &= pending - 1;
            if (!G_FowPointIsVisible(viewer, &ent->s.origin2) ||
                S_UnitIsHiddenFromPlayer(ent, viewer) || !G_FowPlayerCanHoverEntity(viewer, ent)) continue;
            G_InitVisibility(ent);
            ent->vision->seen |= 1u << viewer;
        }
    }
}

/* Whether the player sees now what stands there. */
static bool last_seen_in_sight(uint32_t player, edict_t const *ent) {
    return G_SnapshotCanSeePoint(player, &ent->s.origin) || (ent->class_id && G_FowPlayerCanHoverEntity(player, ent));
}

/* A look is the state the player was sent, standing still. What depends on the player goes out of it, so that players
 * can share it, and comes back as it is sent. */
static lastLook_t last_seen_look(uint32_t player, edict_t const *ent) {
    lastLook_t look = { .players = 1u << player, .remains = M_IsDead(ent), .state = ent->s };
    entityState_t *state = &look.state;
    look.tinted = G_UnitTint(NULL, ent, &look.tint);
    globals.CustomizeEntity(player, ent, state);
    state->flags &= ~(LAST_SEEN_RELATION | LAST_SEEN_POINTER);
    state->flags |= EF_MDX_EMISSION_PAUSED | EF_MDX_ANIMATION_PAUSED;
    state->renderfx &= ~(RF_SELECTED | RF_UBERSPLAT_COMES);
    state->effect = 0; /* the fire of a damaged one: 1.29.2 shows none in the fog */
    state->sound = state->event = state->name = state->hover_value = 0;
    /* A tower's head goes on pointing where it did, not after its target. */
    if (state->look_at && !(state->look_at & LOOK_AT_POINT))
        state->look_at = LookAtPackPoint(&g_edicts[state->look_at].s.origin2);
    if (state->effect_flags & EFX_TEAM_COLOR_MASK) G_SetEntityTeamColor(state, G_GetUnitTeamColor(ent));
    state->effect_flags = wc3_minimap_contact_set(state->effect_flags, G_WC3_MinimapMarkerForEntity(ent, state));
    return look;
}

static bool last_seen_same(lastLook_t const *a, lastLook_t const *b) {
    return a->tinted == b->tinted && (!a->tinted || !memcmp(&a->tint, &b->tint, sizeof(a->tint))) &&
           !memcmp(&a->state, &b->state, sizeof(a->state));
}

/* The player has lost sight of the building in this frame. With no place left for another look, the last one is taken
 * anew for all who have it. */
static void last_seen_take(uint32_t player, edict_t *ent) {
    lastLook_t look = last_seen_look(player, ent);
    lastSeen_t *seen = G_GetLastSeen(ent);
    lastLook_t *place = NULL;
    if (!seen) seen = G_AddLastSeen(ent);
    FOR_LOOP(i, LAST_SEEN_LOOKS) {
        lastLook_t *kept = seen->looks + i;
        if (!kept->players && !place) place = kept;
        if (!kept->players || !last_seen_same(kept, &look)) continue;
        place = kept;
        break;
    }
    if (!place) place = seen->looks + LAST_SEEN_LOOKS - 1;
    look.players |= place->players;
    *place = look;
    G_InitVisibility(ent);
    ent->vision->recalled |= 1u << player;
}

static void last_seen_forget(uint32_t player, edict_t *ent) {
    lastSeen_t *seen = G_GetLastSeen(ent);
    FOR_LOOP(i, LAST_SEEN_LOOKS) seen->looks[i].players &= ~(1u << player);
    ent->vision->recalled &= ~(1u << player);
}

/* Drawn in the fog by 1.29.2: what the player has seen, and every Neutral Passive building on ground the player knows,
 * or that the dark mask shows. One of those that walks is known again where it stops. */
static bool last_seen_known(uint32_t player, edict_t const *ent) {
    if (ent->vision && (ent->vision->seen & (1u << player))) return true;
    return ent->s.player == PLAYER_NEUTRAL_PASSIVE && !G_UnitIsMoving(ent) &&
           (G_FowPlayerCanSeeEntity(player, ent) || G_FowPlayerSeesMasked(player, ent));
}

/* The players who remember the building do not learn that it is no longer there. What they saw of its remains goes with
 * those in 1.29.2 (input-building-last-seen-3.txt: the one between t20 and t25). */
void G_LeaveLastSeen(edict_t *building) {
    if (!building->class_id || !building->vision || !building->vision->recalled) return;
    lastSeen_t *seen = G_GetLastSeen(building);
    uint32_t players = 0;
    FOR_LOOP(i, LAST_SEEN_LOOKS) {
        if (seen->looks[i].remains) seen->looks[i].players = 0;
        players |= seen->looks[i].players;
    }
    edict_t *left = players ? G_Spawn() : NULL;
    if (left) { /* G_Spawn has logged a full table: the building vanishes for them */
        lastSeen_t *pictures = G_AddLastSeen(left);
        memcpy(pictures->looks, seen->looks, sizeof(pictures->looks));
        G_InitVisibility(left);
        left->vision->recalled = players;
        left->spawn_time = G_Time();
        left->s.flags = EF_NOT_SELECTABLE;
        FOR_LOOP(i, LAST_SEEN_LOOKS) if (seen->looks[i].players) {
            left->s.origin = seen->looks[i].state.origin;
            left->s.player = seen->looks[i].state.player;
            left->s.model = seen->looks[i].state.model; /* a snapshot holds only what has a model */
            break;
        }
    }
    building->vision->seen &= ~building->vision->recalled;
    building->vision->recalled = 0;
    G_FreeLastSeen(building);
}

/* SetUnitPosition on a building in the fog: 1.29.2's picture of it stands in the new place at once. */
void G_CarryLastSeen(edict_t *building) {
    lastSeen_t *seen = building->vision && building->vision->recalled ? G_GetLastSeen(building) : NULL;
    if (!seen) return;
    FOR_LOOP(i, LAST_SEEN_LOOKS) seen->looks[i].state.origin = building->s.origin;
}

/* All looks a building has are of the place where it stands; the next step or an Ancient's uprooting leaves them there. */
static bool last_seen_moved(edict_t const *building) {
    lastSeen_t const *seen = G_GetLastSeen(building);
    FOR_LOOP(i, LAST_SEEN_LOOKS)
        if (seen->looks[i].players) return memcmp(&seen->looks[i].state.origin2, &building->s.origin2, sizeof(vec2_t)) != 0;
    return false;
}

static void last_seen_run(edict_t *ent, uint32_t viewers) {
    bool const stands = last_seen_stands(ent);
    if (ent->vision && ent->vision->recalled) {
        if (ent->class_id && (!stands || last_seen_moved(ent))) G_LeaveLastSeen(ent);
        for (uint32_t left = ent->vision->recalled; left; left &= left - 1)
            if (last_seen_in_sight(__builtin_ctz(left), ent)) last_seen_forget(__builtin_ctz(left), ent);
    }
    if (G_IsLeftPicture(ent)) {
        if (!ent->vision->recalled) G_FreeEdict(ent);
        return;
    }
    /* An Ancient that uprooted in sight and takes root in the fog has not been seen there. */
    if (!stands && ent->vision) ent->vision->seen = 0;
    if (!stands || (ent->svflags & SVF_NOCLIENT)) return;
    for (uint32_t left = viewers & ~(ent->vision ? ent->vision->recalled : 0); left; left &= left - 1) {
        uint32_t const player = __builtin_ctz(left);
        if (last_seen_known(player, ent) && !last_seen_in_sight(player, ent)) last_seen_take(player, ent);
    }
}

/* A computer needs no pictures: it goes on knowing its buildings as they are (visibility_t.seen). */
void G_UpdateLastSeen(void) {
    uint32_t viewers = 0;
    FOR_LOOP(player, MAX_PLAYERS)
        if (level.fow.players[player].client_connected || level.fow.players[player].recorded) viewers |= 1u << player;
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = &g_edicts[i];
        if (ent->inuse && (ent->vision || last_seen_stands(ent))) last_seen_run(ent, viewers);
    }
}

/* Models are numbered anew with every map. A look of a part that a script named (SetUnitLookAt) lost that name. */
void G_RestoreLastSeen(void) {
    FILTER_EDICTS(ent, ent->inuse && G_GetLastSeen(ent)) {
        lastSeen_t *seen = G_GetLastSeen(ent);
        FOR_LOOP(i, LAST_SEEN_LOOKS) {
            entityState_t *state = &seen->looks[i].state;
            if (!seen->looks[i].players) continue;
            state->model = G_UnitModel(G_UnitUI(state->class_id));
            if (state->look_part) state->look_at = state->look_part = 0;
            if (G_IsLeftPicture(ent)) ent->s.model = state->model;
        }
    }
}

bool G_KnowsBuilding(uint32_t player, edict_t const *ent) {
    if (!G_IsRecalled(player, ent)) return G_FowPlayerCanSeeEntity(player, ent);
    return G_FowPointState(player, &ent->s.origin2) != WC3_FOG_STATE_MASKED;
}

/* A script that blackens the ground again hides the picture until it is fogged (unseen-building.j). What the dark mask
 * lets through on black ground is Neutral Passive's. */
bool G_ShowsLastLook(uint32_t player, edict_t const *ent) {
    lastLook_t const *look = G_LastLook(player, ent);
    if (!look) return false;
    return G_KnowsBuilding(player, ent) || (look->state.player == PLAYER_NEUTRAL_PASSIVE &&
        (G_GetPlayerClientByNumber(player)->ps.rdflags & (RDF_DARKMASK | RDF_NOFOGMASK)));
}

bool G_RecallEntity(uint32_t player, edict_t const *ent, entityState_t *state) {
    lastLook_t const *look = G_LastLook(player, ent);
    if (!look) return false;
    *state = look->state;
    state->number = ent->s.number;
    uint32_t const color = (state->effect_flags & EFX_TEAM_COLOR_MASK) >> EFX_TEAM_COLOR_SHIFT; /* 1 + the colour, 0 = none */
    if (color) G_SetEntityTeamColor(state, G_ViewedTeamColor(G_GetPlayerClientByNumber(player), state->player, color - 1));
    /* On ground the player never explored, the mine or shop has its marker on the minimap (g_minimap_markers.c). */
    if (!G_KnowsBuilding(player, ent))
        state->effect_flags = wc3_minimap_contact_set(state->effect_flags, WC3_MINIMAP_CONTACT_NONE);
    if (EFX_GAME_VARIANT_GET(state->effect_flags) != WC3_MINIMAP_CONTACT_NONE)
        state->flags |= G_PlayerTreatsPlayerAsAlly(player, state->player) ? EF_ALLIED : EF_HOSTILE;
    return true;
}
