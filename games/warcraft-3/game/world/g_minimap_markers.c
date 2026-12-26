/*
 * g_minimap_markers.c — what every player knows of the map from the start.
 *
 * Retail 1.29.2 draws every gold mine, every neutral building and every creep camp on the minimap from the first
 * frame, before any of the map is explored, on a map with the dark mask (war3map.w3i flag 0x0010, every melee map). The units themselves stay behind the fog of war, so each of these is a
 * marker edict of its own: the skin's minimap model (war3skins.txt MinimapResource, MinimapNeutral, MinimapCreepCamp,
 * MinimapCreepCampTough), hidden from the world (RF_HIDDEN, EF_NOT_SELECTABLE) and published to the snapshot as a
 * minimap contact only. The markers are derived from the units every frame and never saved, except a camp's disc
 * remembered after its creeps went, which is the players' knowledge (G_MinimapCampMemory).
 *
 * A camp is one of those creeps fight in (units/creep_camp.c). Its disc stands where the creep that began it was made;
 * its colour and size come from the sum of its creeps' levels against UI\MiscData.txt [Minimap].
 * docs/games/warcraft-3/minimap-markers.md, "Strategic markers", has the rules and what of them is derived rather than
 * recovered from retail.
 */
#include "g_minimap_markers.h"
#include "world/effect_sight.h"
#include "units/creep_camp.h"

#define MM_EVERY_PLAYER ((1u << MAX_PLAYERS) - 1) // a bit for each player number, mmMarker_t.remember

typedef enum { MM_CAMP_WEAK, MM_CAMP_MIDDLE, MM_CAMP_TOUGH, MM_CAMP_TIERS } mmCampTier_t;

typedef struct {
    edict_t *ent;             /* the marker edict */
    edict_t const *source;    /* the mine or neutral building; NULL for a camp */
    uint32_t source_spawn;    /* the source's spawn_time: a recycled slot is another source */
    uint32_t camp;            /* the camp's name, edict_t.creep_camp; 0 for mines and neutral buildings */
    wc3MinimapContact_t contact;
    color32_t tint;           /* a camp's difficulty colour; unused for mines and neutral buildings */
    /* Bit p while player p has not seen the spot of a camp since its creeps went (mm_remember), all while it has any.
     * The save keeps the markers of the camps without creeps (G_MinimapCampMemory, #1197); the others come back from
     * the units. */
    uint32_t remember;
    bool kept;                /* matched by the last rebuild: its building stands, its camp has a creep */
} mmMarker_t;

typedef struct {
    edict_t const *source;
    uint32_t camp;
    int32_t level;            /* a camp's: its creeps' levels, or the highest camp_tier among them (mm_want_camps) */
    wc3MinimapContact_t contact;
    vec2_t origin;
    uint32_t model;
    float scale;
    color32_t tint;
} mmWanted_t;

typedef struct {
    bool loaded, valid;
    int32_t middle, tough;    /* MinimapMiddleCampThreshold, MinimapToughCampThreshold: total creep level */
    float middle_scale;       /* MinimapMiddleCampScale */
    color32_t color[MM_CAMP_TIERS];
    uint32_t small_model, tough_model, gold_model, neutral_model;
} mmData_t;

static mmMarker_t mm_markers[WC3_MINIMAP_MARKERS_MAX];
static uint32_t mm_marker_count;
static uint32_t mm_known_serial; /* level.edict_serial at the last rebuild: a creep past it has no marker yet */
static uint16_t mm_slot[MAX_GAME_ENTITIES]; /* mm_markers index + 1, by edict number; 0 = no marker */
static bool mm_camps_hidden[MAX_PLAYERS];   /* the creep-camp display is on unless a player turned it off */
static mmData_t mm_data;
static mmWanted_t mm_wanted[WC3_MINIMAP_MARKERS_MAX];

/* Forget the markers (their edicts went with the map or the load) and the data read for them. The players' camp
 * display stays as they set it. */
void G_MinimapMarkersReset(void) {
    memset(mm_markers, 0, sizeof(mm_markers));
    memset(mm_slot, 0, sizeof(mm_slot));
    memset(&mm_data, 0, sizeof(mm_data));
    mm_marker_count = mm_known_serial = 0;
}

static mmMarker_t const *mm_marker(edict_t const *ent) {
    uint32_t number;
    mmMarker_t const *marker;
    /* The camp-only tint pass walks every slot. Check the dense index before fetching a cold edict. */
    if (!ent || ent < g_edicts) return NULL;
    number = (uint32_t)(ent - g_edicts);
    if (number >= MAX_GAME_ENTITIES || !mm_slot[number] || mm_slot[number] > mm_marker_count) return NULL;
    marker = &mm_markers[mm_slot[number] - 1];
    return marker->ent == ent && ent->inuse ? marker : NULL;
}

wc3MinimapContact_t G_MinimapMarkerContact(edict_t const *ent) {
    mmMarker_t const *marker = mm_marker(ent);
    return marker ? marker->contact : WC3_MINIMAP_CONTACT_NONE;
}

bool G_MinimapMarkerTint(edict_t const *ent, color32_t *out) {
    mmMarker_t const *marker = mm_marker(ent);
    if (!marker || marker->contact != WC3_MINIMAP_CONTACT_CREEP_CAMP || !out) return false;
    *out = marker->tint;
    return true;
}

/* The snapshot's visibility: a camp marker for every player who has the camp display on and does not see its spot, a
 * mine or neutral building marker for every player who does not know the building itself (whose own contact is sent once
 * it is explored). A building drawn dimmed on never-explored ground under the dark mask is not known: its marker stays
 * the contact. 1.29.2 dropped a camp's disc while the spot was in sight and brought it back under fog (#848). Fix
 * (#3254): it is the spot and not the camp's first creep, which ours looked at: that one dead or seen elsewhere changed
 * nothing. A camp whose creeps went is sent to the players who have not seen its spot since (mm_remember).
 * A building the player remembers is sent as it was last seen, whatever became of it, and the picture one left behind
 * is for those who remember it alone (units/last_seen.c, #3249). */
bool G_SnapshotCanSeeEntity(uint32_t player, edict_t const *ent) {
    mmMarker_t const *marker = mm_marker(ent);
    if (ent && ent->vision && (G_IsRecalled(player, ent) || G_IsLeftPicture(ent))) return G_ShowsLastLook(player, ent);
    if (ent && (ent->s.flags & EF_SOUND_EVERYWHERE)) return true; /* the map's ambience (G_SetAmbientLoop) */
    if (ent && (ent->unit_flags & UNIT_FLAG_SPECIAL_EFFECT)) return G_EffectInSnapshot(player, ent);
    /* An entity rally's flag stands on its target, and its RF_NO_FOGOFWAR showed its owner a rallied enemy walking
     * through fog and invisibility (#2200, docs/architecture/fog-leaks.md): it is sent while the target is. */
    if (ent && (ent->unit_flags & UNIT_FLAG_RALLY_INDICATOR) && ent->goalentity && ent->movetype == MOVETYPE_LINK)
        return G_FowPlayerCanSeeEntity(player, ent) && G_SnapshotCanSeeEntity(player, ent->goalentity);
    if (!marker) return G_FowPlayerCanSeeEntity(player, ent) || G_FowPlayerSeesMasked(player, ent);
    if (player >= MAX_PLAYERS) return false;
    if (!marker->camp) return !G_KnowsBuilding(player, marker->source);
    return !mm_camps_hidden[player] && marker->remember & (1u << player) && !G_FowPointIsVisible(player, &ent->s.origin2);
}

/* The Creep Display button rides the console layer and shows this state, so a change drops the affected consoles'
 * cache (gold -1) and the next resource-bar pass re-sends the button with its new art. */
void G_SetCreepCampMarkersShown(int32_t player, bool shown) {
    FOR_LOOP(i, MAX_PLAYERS) if (player < 0 || (uint32_t)player == i) mm_camps_hidden[i] = !shown;
    FOR_LOOP(i, game.max_clients) if (player < 0 || game.clients[i].ps.number == (uint32_t)player)
        game.clients[i].resourcebar.gold = -1;
}

bool G_CreepCampMarkersShown(uint32_t player) {
    return player < MAX_PLAYERS && !mm_camps_hidden[player];
}

/* UI\MiscData.txt stores colours as A,R,G,B. */
static bool mm_color(cstring_t key, color32_t *out) {
    cstring_t const value = Stb_IniCacheFind(&game.config.misc, "Minimap", key);
    unsigned a, r, g, b;
    if (!value || sscanf(value, "%u,%u,%u,%u", &a, &r, &g, &b) != 4 || a > 255 || r > 255 || g > 255 || b > 255) {
        fprintf(stderr, "WC3 minimap: missing or invalid Minimap.%s; no creep camp markers\n", key);
        return false;
    }
    *out = MAKE(color32_t, r, g, b, a);
    return true;
}

static bool mm_number(cstring_t key, float *out) {
    cstring_t const value = Stb_IniCacheFind(&game.config.misc, "Minimap", key);
    char *end = NULL;
    double parsed = value ? strtod(value, &end) : 0.0;
    if (!value || end == value || !isfinite(parsed) || parsed <= 0.0) {
        fprintf(stderr, "WC3 minimap: missing or invalid Minimap.%s; no creep camp markers\n", key);
        return false;
    }
    *out = (float)parsed;
    return true;
}

static uint32_t mm_model(cstring_t key) {
    cstring_t const path = Stb_IniCacheFind(&game.config.theme, "Default", key);
    uint32_t const index = path && *path ? (uint32_t)MAX(0, G_RegisterModel(path)) : 0;
    if (!index) fprintf(stderr, "WC3 minimap: missing skin model %s; no such markers\n", key);
    return index;
}

/* Read once per map: the data cannot change while it plays. Missing data is reported once and leaves that kind of
 * marker out, rather than drawing it from numbers the data does not have. */
static mmData_t const *mm_load(void) {
    float middle = 0.0f, tough = 0.0f;
    if (mm_data.loaded) return &mm_data;
    mm_data.loaded = true;
    mm_data.gold_model = mm_model("MinimapResource");
    mm_data.neutral_model = mm_model("MinimapNeutral");
    mm_data.small_model = mm_model("MinimapCreepCamp");
    mm_data.tough_model = mm_model("MinimapCreepCampTough");
    mm_data.valid = mm_data.small_model && mm_data.tough_model &&
        mm_number("MinimapMiddleCampThreshold", &middle) &&
        mm_number("MinimapToughCampThreshold", &tough) &&
        mm_number("MinimapMiddleCampScale", &mm_data.middle_scale) &&
        mm_color("MinimapWeakCampColor", &mm_data.color[MM_CAMP_WEAK]) &&
        mm_color("MinimapMiddleCampColor", &mm_data.color[MM_CAMP_MIDDLE]) &&
        mm_color("MinimapToughCampColor", &mm_data.color[MM_CAMP_TOUGH]);
    mm_data.middle = (int32_t)middle;
    mm_data.tough = (int32_t)tough;
    return &mm_data;
}

static bool mm_alive_unit(edict_t const *ent) {
    return ent->inuse && (ent->svflags & SVF_MONSTER) && !(ent->svflags & SVF_DEADMONSTER) && ent->health.value > 0.0f;
}

/* A neutral gold mine or neutral building, classified by the same rule as its own contact. A mine under an Entangle
 * or Haunt overlay is hidden, but the map still has a mine there. */
static uint32_t mm_want_buildings(mmData_t const *data, uint32_t count) {
    FOR_LOOP(i, globals.num_edicts) {
        edict_t const *ent = g_edicts + i;
        entityState_t state;
        wc3MinimapContact_t contact;
        uint32_t model;
        if (count >= WC3_MINIMAP_MARKERS_MAX) break;
        if (!mm_alive_unit(ent) || ent->s.player < PLAYER_NEUTRAL_AGGRESSIVE || ent->s.player >= MAX_PLAYERS) continue;
        state = ent->s;
        state.renderfx &= ~RF_HIDDEN;
        contact = G_WC3_MinimapMarkerForEntity(ent, &state);
        model = contact == WC3_MINIMAP_CONTACT_GOLD_MINE ? data->gold_model
              : contact == WC3_MINIMAP_CONTACT_NEUTRAL_BUILDING ? data->neutral_model : 0;
        if (!model) continue;
        mm_wanted[count++] = (mmWanted_t){ .source = ent, .contact = contact, .origin = ent->s.origin2, .model = model,
                                           .scale = 1.0f, .tint = COLOR32_WHITE };
    }
    return count;
}

static int32_t mm_creep_level(edict_t const *creep) {
    if (G_UnitIsHero(creep) && creep->unit_state) return (int32_t)creep->unit_state->hero.level;
    return G_UnitLevel(creep);
}

/* Until main() returns every creep is one the map starts with. */
static bool mm_map_init(void) { return G_RunningMapMain() || !level.scriptsStarted; }

static mmCampTier_t mm_tier(mmData_t const *data, int32_t level) {
    return level >= data->tough ? MM_CAMP_TOUGH : level >= data->middle ? MM_CAMP_MIDDLE : MM_CAMP_WEAK;
}

/* A creep whose camp has a disc. A removed one waits for its free hidden (G_DeferFreeEdict), but is gone for the camps,
 * except until main() returns (`by_level`): 1.29.2 ranked creeps made and removed in turn inside main() as one camp
 * (camp-tier-spot.j). */
static bool mm_camp_creep(edict_t const *ent, bool by_level) {
    return G_CreepInCamp(ent) && (by_level || !G_IsDeferredFree(ent));
}

/* The camp of `creep` among those collected from `first` on, added when it is new; NULL once the table is full. */
static mmWanted_t *mm_camp(edict_t const *creep, uint32_t first, uint32_t *count) {
    for (uint32_t i = first; i < *count; i++) if (mm_wanted[i].camp == creep->creep_camp) return &mm_wanted[i];
    if (*count >= WC3_MINIMAP_MARKERS_MAX) return NULL;
    mm_wanted[*count] = (mmWanted_t){ .camp = creep->creep_camp, .contact = WC3_MINIMAP_CONTACT_CREEP_CAMP,
                                      .origin = creep->camp_spot };
    return &mm_wanted[(*count)++];
}

/* One disc for each camp that has a creep or a creeps' building left, where the creep that began it was made. Fix
 * (#3254): ours chained creeps by the distance between them, left the buildings out and drew the disc at the mean of
 * the living, so of three creeps 800 apart 1.29.2 drew two discs and ours one, and a disc moved as creeps died
 * (tools/parity/probes/camp-disc-rows.j). With `stamp` (once, as main() ends) each creep keeps its camp's tier from the
 * summed levels against the thresholds (a sum of 10 is a middle camp); every other pass ranks a camp by the highest
 * tier its living creeps kept, weak if none did: 1.29.2 ranked camps made after main(), even by a 0 s timer, weak
 * whatever their levels, a later creep added no level, and a camp kept its rank when creeps died (#1096, measured
 * 2026-12-14). */
static uint32_t mm_want_camps(mmData_t const *data, uint32_t count, bool stamp) {
    uint32_t const first = count;
    /* A camp made and removed inside main() (DotA's) is remembered with its summed rank. */
    bool const by_level = stamp || mm_map_init();

    if (!data->valid) return count;
    FILTER_EDICTS(creep, mm_camp_creep(creep, by_level)) {
        mmWanted_t *camp = mm_camp(creep, first, &count);
        if (camp) camp->level = by_level ? camp->level + mm_creep_level(creep) : MAX(camp->level, creep->camp_tier);
    }
    if (stamp)
        FILTER_EDICTS(creep, mm_camp_creep(creep, by_level)) {
            mmWanted_t const *camp = mm_camp(creep, first, &count);
            if (camp) creep->camp_tier = (uint8_t)(1 + mm_tier(data, camp->level));
        }
    for (uint32_t i = first; i < count; i++) {
        mmWanted_t *camp = &mm_wanted[i];
        mmCampTier_t const tier = by_level ? mm_tier(data, camp->level)
                                : camp->level ? (mmCampTier_t)(camp->level - 1) : MM_CAMP_WEAK;
        camp->model = tier == MM_CAMP_TOUGH ? data->tough_model : data->small_model;
        camp->scale = tier == MM_CAMP_MIDDLE ? data->middle_scale : 1.0f;
        camp->tint = data->color[tier];
    }
    return count;
}

/* A marker edict stands at its spot with its look, hidden from the world and never selected. */
static void mm_place(edict_t *ent, vec2_t spot, uint32_t model, float scale, uint32_t player) {
    ent->s.origin = MAKE(vec3_t, spot.x, spot.y, 0.0f);
    ent->s.model = (uint16_t)model;
    ent->s.scale = scale;
    ent->s.player = player;
    ent->s.renderfx |= RF_HIDDEN;
    ent->s.flags |= EF_NOT_SELECTABLE;
}

static void mm_apply(mmMarker_t *marker, mmWanted_t const *wanted) {
    edict_t const *source = wanted->source;
    marker->source = source;
    marker->source_spawn = source ? source->spawn_time : 0;
    marker->camp = wanted->camp;
    marker->contact = wanted->contact;
    marker->tint = wanted->tint;
    marker->remember = MM_EVERY_PLAYER;
    marker->kept = true;
    mm_place(marker->ent, wanted->origin, wanted->model, wanted->scale, source ? source->s.player : PLAYER_NEUTRAL_AGGRESSIVE);
}

static mmMarker_t *mm_match(mmWanted_t const *wanted) {
    FOR_LOOP(i, mm_marker_count) {
        mmMarker_t *marker = &mm_markers[i];
        if (!marker->ent || marker->kept || marker->contact != wanted->contact || marker->camp != wanted->camp) continue;
        if (wanted->camp || (marker->source == wanted->source && marker->source_spawn == wanted->source->spawn_time))
            return marker;
    }
    return NULL;
}

/* 1.29.2 kept a camp's disc after its creeps went, removed or killed, for each player who had not seen them go, until
 * that player saw the spot, which then stayed empty under fog (#1096, tools/parity/probes/camp-memory.j). DotA 6.83c
 * marks its camps that way before their first creeps come. Creeps that come later begin a camp of their own: 1.29.2 drew
 * their weak disc over the remembered one (#1096, 2026-12-14, three Doom Guards made and removed in main(), three more
 * at 1 s). A marker whose camp has no creep keeps its edict, model and tint for the players still remembering it. */
static bool mm_remember(mmMarker_t *marker) {
    if (!marker->camp || !G_FowDarkMask()) return false;
    /* Nothing is seen before the map's first fog update: 1.29.2 answers masked to fog queries inside main(), and the
     * visible planes hold only what fog modifiers wrote at creation, which it shows as fogged a frame later. DotA's
     * main() reveals the whole map that way after removing its camp creeps, and 1.29.2 kept their discs. */
    if (level.fow.updates) FOR_LOOP(p, MAX_PLAYERS)
        if (G_FowPointIsVisible(p, &marker->ent->s.origin2)) marker->remember &= ~(1u << p);
    return marker->remember;
}

/* The creeps standing when main() ends rank their camps for good (mm_want_camps). G_StartScripts calls this as main()
 * returns, before the first timer: a 0 s timer's creeps are already later ones. */
void G_StampInitialCreepCamps(void) {
    mm_want_camps(mm_load(), 0, true);
    /* No creep standing now ever walks at a structure (G_CreepStructureWalk, #1181): rank the ones mm_want_camps left
     * out (wards and summoned units, no minimap camp data, a full table) weak. */
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (mm_alive_unit(ent) && ent->s.player == PLAYER_NEUTRAL_AGGRESSIVE &&
            !(ent->runtime.flags & UNIT_BALANCE_BUILDING) && !ent->camp_tier)
            ent->camp_tier = 1;
    }
}

/* A creep made since the last rebuild has no marker yet, and 1.29.2 still drew the disc of one made and removed at once
 * (DotA 6.83c's main() does so at each camp): rebuild while it is here, so the next rebuild remembers its camp. */
void G_MinimapMarkersUnitRemoved(edict_t const *ent) {
    if (ent->inuse && (ent->svflags & SVF_MONSTER) && ent->serial > mm_known_serial &&
        ent->s.player == PLAYER_NEUTRAL_AGGRESSIVE && G_FowDarkMask())
        G_RunMinimapMarkers();
}

/* Rebuild the wanted markers from the units, keep the marker edicts that still match, remember gone camps, free the
 * rest. A marker keeps its edict while its building stands or its camp has a creep, so the client sees it stay rather
 * than leave and come back. */
void G_RunMinimapMarkers(void) {
    mmData_t const *data = mm_load();
    uint32_t wanted = 0, kept = 0;

    mm_known_serial = level.edict_serial;
    FOR_LOOP(i, mm_marker_count) {
        mmMarker_t *marker = &mm_markers[i];
        marker->kept = false;
        if (marker->ent && !marker->ent->inuse) marker->ent = NULL; /* freed by someone else */
    }
    /* Only a map with the dark mask has them: on a black-masked map 1.29.2 drew no mine, neutral building or camp icon
     * over never-explored ground (issue #513 probe), and a map's markers go when it has none. */
    if (G_FowDarkMask()) wanted = mm_want_camps(data, mm_want_buildings(data, wanted), false);
    FOR_LOOP(i, wanted) {
        mmMarker_t *marker = mm_match(&mm_wanted[i]);
        if (!marker) {
            if (mm_marker_count >= WC3_MINIMAP_MARKERS_MAX) continue;
            marker = &mm_markers[mm_marker_count++];
            memset(marker, 0, sizeof(*marker));
            if (!(marker->ent = G_Spawn())) continue;
        }
        mm_apply(marker, &mm_wanted[i]);
    }
    memset(mm_slot, 0, sizeof(mm_slot));
    FOR_LOOP(i, mm_marker_count) {
        mmMarker_t marker = mm_markers[i];
        if (!marker.ent) continue;
        if (!marker.kept && !mm_remember(&marker)) {
            G_FreeEdict(marker.ent);
            continue;
        }
        mm_markers[kept] = marker;
        mm_slot[marker.ent - g_edicts] = (uint16_t)(kept + 1);
        kept++;
    }
    mm_marker_count = kept;
}

/* The camp discs players remember after the creeps went, for the save (#1197): the markers the units cannot rebuild.
 * WriteGame brings the markers up to its units first, so a camp cleared in the frame being saved is among them. */
uint32_t G_MinimapCampMemory(campMemory_t *out) {
    uint32_t count = 0;
    FOR_LOOP(i, mm_marker_count) {
        mmMarker_t const *marker = &mm_markers[i];
        if (!marker->ent || !marker->camp || marker->kept) continue;
        out[count++] = (campMemory_t){ marker->camp, marker->ent->s.origin2, marker->ent->s.scale, marker->tint,
                                       marker->remember, marker->ent->s.model == mm_data.tough_model,
                                       marker->ent->s.player };
    }
    return count;
}

/* After a load's reset, the remembered discs come back as markers of camps without creeps: the next rebuild keeps each
 * for the players who have not seen its spot, as it would have without the save (mm_remember). */
void G_RestoreMinimapCampMemory(campMemory_t const *in, uint32_t count) {
    mmData_t const *data = mm_load();
    if (count && !data->valid) {
        fprintf(stderr, "WC3 minimap: %u remembered creep camps dropped: no camp marker data\n", count);
        return;
    }
    FOR_LOOP(i, count) {
        mmMarker_t *marker;
        edict_t *ent = mm_marker_count < WC3_MINIMAP_MARKERS_MAX ? G_Spawn() : NULL;
        if (!ent) {
            fprintf(stderr, "WC3 minimap: %u remembered creep camps dropped: no marker slot\n", count - i);
            return;
        }
        marker = &mm_markers[mm_marker_count++];
        *marker = (mmMarker_t){ .ent = ent, .camp = in[i].camp, .contact = WC3_MINIMAP_CONTACT_CREEP_CAMP,
                                .tint = in[i].tint, .remember = in[i].remember };
        mm_place(ent, in[i].spot, in[i].tough ? data->tough_model : data->small_model, in[i].scale, in[i].player);
        mm_slot[ent - g_edicts] = (uint16_t)mm_marker_count;
    }
}
