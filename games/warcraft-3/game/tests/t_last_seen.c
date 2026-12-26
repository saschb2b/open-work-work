#ifdef BZ_TESTS
/*
 * t_last_seen.c - the buildings a player remembers in the fog (units/last_seen.c, #3249,
 * docs/games/warcraft-3/last-seen-buildings.md). 1.29.2 draws each as the player last saw it, where the player last saw
 * it, until that place is in sight again (tools/parity/probes/input-building-last-seen*.txt). Ours drew it as it was.
 */
#include "t_utils.h"
#include "../g_minimap_markers.h"
#include "../player/click_target.h"
#include "../world/effect_sight.h"
#include "../world/unit_tint.h"
#include "common/replay.h"

bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

#define LSN_SIGHT 300 // world units; how far a scout sees
#define LSN_ELSE 700  // world units; a place out of the sight of the scouts at 0

/* Players 0 and 2 have a screen and a scout each at (0, 0); player 1 owns the building there. */
static edict_t *lsn_scout[2];

static void lsn_see(uint32_t scout, bool sees) {
    lsn_scout[scout]->runtime.sight_radius.day = lsn_scout[scout]->runtime.sight_radius.night = sees ? LSN_SIGHT : 0;
}

static edict_t *lsn_building(uint32_t id, uint32_t owner, float x, float y) {
    edict_t *ent = alloc_test_unit(id, x, y);
    ent->s.class_id = id, ent->s.player = owner, ent->s.model = 7;
    ent->svflags |= SVF_MONSTER;
    ent->s.flags |= EF_UNIT | EF_BUILDING;
    ent->runtime.flags |= UNIT_BALANCE_BUILDING;
    ent->health = (edictStat_s){ .value = 500, .max_value = 500 };
    G_InitializeUnitTeamColor(ent);
    gi.LinkEntity(ent);
    return ent;
}

static edict_t *lsn_begin(void) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    FOR_LOOP(i, 2) {
        G_FowConnectPlayer(2 * i);
        game.clients[2 * i].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
        lsn_scout[i] = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 0, 100);
        lsn_scout[i]->s.player = 2 * i, lsn_scout[i]->svflags |= SVF_MONSTER;
        lsn_see(i, true);
    }
    edict_t *building = lsn_building(MAKEFOURCC('h', 'b', 'a', 'r'), 1, 0, 0);
    /* The fog of a frame shows a building, the next one's knows that it was seen. */
    G_FowUpdate();
    G_FowUpdate();
    return building;
}

static void lsn_end(void) {
    G_FowShutdown();
    reset_entities();
}

/* The ground round (x, 0) as the player knows it: fogged, or black as at the start of a map. */
static void lsn_ground(uint32_t player, float x, uint32_t state) {
    box2_t const box = { .min = { x - 256, -256 }, .max = { x + 256, 256 } };
    G_FowSetStateRect(&(fogWrite_t){ player, state, false }, &box);
}

/* What player's snapshot has of ent; false when it has nothing. */
static bool lsn_sent(uint32_t player, edict_t const *ent, entityState_t *state) {
    if (!globals.CanSeeEntity(player, ent)) return false;
    if (globals.RecallEntity(player, ent, state)) return true;
    *state = ent->s;
    globals.CustomizeEntity(player, ent, state);
    return true;
}

/* The picture that a building left behind. */
static edict_t *lsn_left(void) {
    FILTER_EDICTS(ent, ent->inuse && G_IsLeftPicture(ent)) return ent;
    return NULL;
}

/* Nothing that happens to it in the fog shows: not what it becomes, nor whose it is, how whole or that it burns. */
TEST(wc3_last_seen, a_building_stays_as_it_was) {
    edict_t *building = lsn_begin();
    entityState_t seen, state;
    building->s.splat = 5;
    T_ASSERT(lsn_sent(0, building, &seen));
    T_EQ(seen.model, 7);
    T_ASSERT(!(seen.flags & EF_MDX_ANIMATION_PAUSED));
    building->s.effect = 9; /* it burns, and the player saw it burn */
    lsn_see(0, false);
    G_FowUpdate();
    building->s.model = 8, building->s.frame += 700, building->s.player = 3, building->s.splat = 6, building->s.scale = 2;
    building->health.value = 100;
    G_InitializeUnitTeamColor(building);
    G_FowUpdate();
    T_ASSERT(lsn_sent(0, building, &state));
    T_EQ(state.number, building->s.number);
    T_EQ(state.model, 7);
    T_EQ(state.frame, seen.frame);
    T_EQ(state.player, 1);
    T_EQ(state.splat, 5u);
    T_EQ(state.effect, 0);
    T_FEQ(state.scale, seen.scale, 0.001f);
    T_EQ(state.effect_flags & EFX_TEAM_COLOR_MASK, seen.effect_flags & EFX_TEAM_COLOR_MASK);
    T_EQ(EFX_GAME_VARIANT_GET(state.effect_flags), WC3_MINIMAP_CONTACT_UNIT);
    T_ASSERT((state.flags & EF_MDX_ANIMATION_PAUSED) && (state.flags & EF_MDX_EMISSION_PAUSED));
    T_ASSERT((state.flags & EF_HOSTILE) && !(state.flags & EF_HOVER_HEALTH));
    /* player 2 still sees it, and the replay's full view shows it as it is */
    T_ASSERT(lsn_sent(2, building, &state));
    T_EQ(state.model, 8);
    T_EQ(state.player, 3);
    T_ASSERT(!globals.RecallEntity(BZ_REPLAY_OBSERVER, building, &state));
    lsn_see(0, true);
    G_FowUpdate();
    T_ASSERT(lsn_sent(0, building, &state));
    T_EQ(state.model, 8);
    T_NULL(G_GetLastSeen(lsn_scout[0]));
    lsn_end();
}

/* One that is killed or removed there stands until its place is in sight again. */
TEST(wc3_last_seen, a_lost_one_stands_until_its_place_is_seen) {
    edict_t *building = lsn_begin();
    entityState_t state;
    lsn_see(0, false);
    G_FowUpdate();
    building->svflags |= SVF_DEADMONSTER;
    building->health.value = 0;
    G_FowUpdate();
    T_ASSERT(lsn_sent(0, building, &state));
    T_EQ(state.model, 7);
    T_EQ(EFX_GAME_VARIANT_GET(state.effect_flags), WC3_MINIMAP_CONTACT_UNIT);
    T_NULL(lsn_left());
    G_FreeEdict(building);
    edict_t *left = lsn_left();
    T_NOT_NULL(left);
    G_FowUpdate();
    T_ASSERT(left && lsn_sent(0, left, &state));
    T_EQ(state.model, 7);
    T_FEQ(state.origin.x, 0, 0.1f);
    T_EQ(state.number, left->s.number);
    T_ASSERT(!globals.CanSeeEntity(2, left)); /* that player saw it go */
    T_ASSERT(!globals.CanSeeEntity(1, left));
    T_ASSERT(!globals.CanSeeEntity(BZ_REPLAY_OBSERVER, left));
    T_ASSERT(globals.IsSnapshotPriorityEntity(0, left));
    lsn_see(0, true);
    G_FowUpdate();
    T_ASSERT(!left->inuse);
    lsn_end();
}

/* The remains that a player saw stay as they were too, without a dot on the minimap, but only as long as they lie there.
 * Player 2, who saw the building whole, goes on seeing it. */
TEST(wc3_last_seen, seen_remains_go_with_the_remains) {
    edict_t *building = lsn_begin();
    entityState_t state;
    lsn_see(1, false);
    G_FowUpdate();
    building->svflags |= SVF_DEADMONSTER;
    building->health.value = 0;
    building->s.frame = 1234;
    G_FowUpdate();
    lsn_see(0, false);
    G_FowUpdate();
    building->s.frame = 2345;
    T_ASSERT(lsn_sent(0, building, &state));
    T_EQ(state.frame, 1234u);
    T_EQ(EFX_GAME_VARIANT_GET(state.effect_flags), WC3_MINIMAP_CONTACT_NONE);
    G_FreeEdict(building);
    G_FowUpdate();
    T_NOT_NULL(lsn_left());
    T_ASSERT(!lsn_sent(0, lsn_left(), &state));
    T_ASSERT(lsn_sent(2, lsn_left(), &state));
    T_NE(state.frame, 1234u);
    T_EQ(EFX_GAME_VARIANT_GET(state.effect_flags), WC3_MINIMAP_CONTACT_UNIT);
    lsn_end();
}

/* It walks off, or an Ancient uproots: the picture stays, also while the player sees the building somewhere else. */
TEST(wc3_last_seen, one_that_goes_elsewhere_stands_twice) {
    edict_t *building = lsn_begin();
    entityState_t state;
    lsn_see(0, false);
    G_FowUpdate();
    building->s.origin2.x = LSN_ELSE;
    G_FowUpdate();
    T_NOT_NULL(lsn_left());
    T_ASSERT(!globals.CanSeeEntity(0, building));
    lsn_scout[0]->s.origin2.x = LSN_ELSE;
    lsn_see(0, true);
    G_FowUpdate();
    T_ASSERT(lsn_sent(0, building, &state));
    T_FEQ(state.origin.x, LSN_ELSE, 0.1f);
    T_ASSERT(lsn_left() && lsn_sent(0, lsn_left(), &state));
    T_FEQ(state.origin.x, 0, 0.1f);
    /* it uproots there in sight and takes root out of it, where nobody has seen it */
    G_FowUpdate();
    building->runtime.flags &= ~UNIT_BALANCE_BUILDING;
    G_FowUpdate();
    lsn_scout[0]->s.origin2.x = -LSN_ELSE;
    G_FowUpdate();
    building->runtime.flags |= UNIT_BALANCE_BUILDING;
    G_FowUpdate();
    T_ASSERT(!globals.CanSeeEntity(0, building));
    lsn_end();
}

/* An Ancient that uproots in the fog leaves its rooted self there. */
TEST(wc3_last_seen, an_uprooted_one_leaves_its_picture) {
    edict_t *building = lsn_begin();
    entityState_t state;
    lsn_see(0, false);
    G_FowUpdate();
    building->runtime.flags &= ~UNIT_BALANCE_BUILDING;
    building->s.model = 8;
    G_FowUpdate();
    T_ASSERT(!globals.CanSeeEntity(0, building));
    T_ASSERT(lsn_left() && lsn_sent(0, lsn_left(), &state));
    T_EQ(state.model, 7);
    lsn_end();
}

/* A script's SetUnitPosition takes the picture along at once. */
TEST(wc3_last_seen, a_script_takes_it_along) {
    edict_t *building = lsn_begin();
    entityState_t state;
    lsn_ground(0, LSN_ELSE, WC3_FOG_STATE_FOGGED);
    lsn_see(0, false);
    G_FowUpdate();
    building->s.model = 8, building->s.origin2.x = LSN_ELSE;
    G_UnitPositionChanged(building, &MAKE(vec2_t, 0, 0));
    G_FowUpdate();
    T_NULL(lsn_left());
    T_ASSERT(lsn_sent(0, building, &state));
    T_FEQ(state.origin.x, LSN_ELSE, 0.1f);
    T_EQ(state.model, 7);
    lsn_end();
}

/* Each player has the look of the frame in which that player lost sight of it, and those of one frame share it. */
TEST(wc3_last_seen, each_player_remembers_another_look) {
    edict_t *building = lsn_begin();
    entityState_t state;
    lsn_see(0, false);
    G_FowUpdate();
    building->s.model = 8;
    lsn_see(1, false);
    G_FowUpdate();
    building->s.model = 9;
    T_ASSERT(lsn_sent(0, building, &state));
    T_EQ(state.model, 7);
    T_ASSERT(lsn_sent(2, building, &state));
    T_EQ(state.model, 8);
    T_EQ(G_GetLastSeen(building)->looks[1].players, 1u << 2);
    lsn_see(0, true), lsn_see(1, true);
    G_FowUpdate();
    T_EQ(building->vision->recalled, 0u);
    lsn_see(0, false), lsn_see(1, false);
    G_FowUpdate();
    T_EQ(G_GetLastSeen(building)->looks[0].players, 1u | 1u << 2);
    T_EQ(G_GetLastSeen(building)->looks[1].players, 0u);
    lsn_end();
}

/* More looks than there is room for: the last of them is taken anew for all who have it. */
TEST(wc3_last_seen, more_looks_than_fit) {
    edict_t *building = lsn_begin();
    entityState_t state;
    lsn_see(0, false), lsn_see(1, false);
    FOR_LOOP(i, LAST_SEEN_LOOKS + 2) {
        G_FowConnectPlayer(3 + i);
        game.clients[3 + i].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
        lsn_ground(3 + i, 0, WC3_FOG_STATE_FOGGED);
        G_InitVisibility(building);
        building->vision->seen |= 1u << (3 + i);
        building->s.model = 10 + i;
        G_FowUpdate();
    }
    FOR_LOOP(i, LAST_SEEN_LOOKS + 2) {
        T_ASSERT(lsn_sent(3 + i, building, &state));
        T_EQ(state.model, i < LAST_SEEN_LOOKS - 1 ? 10 + i : 10 + LAST_SEEN_LOOKS + 1);
    }
    T_EQ(G_GetLastSeen(building)->looks[0].players, 1u | 1u << 2 | 1u << 3);
    lsn_end();
}

/* A Neutral Passive building on ground the player knows is in the picture from the start, seen or not. The mine that an
 * Undead player haunts there goes on standing. */
TEST(wc3_last_seen, a_neutral_one_is_remembered_from_the_start) {
    lsn_begin();
    entityState_t state;
    edict_t *mine = lsn_building(MAKEFOURCC('n', 'g', 'o', 'l'), PLAYER_NEUTRAL_PASSIVE, LSN_ELSE, 0);
    G_FowUpdate();
    T_ASSERT(!globals.CanSeeEntity(0, mine)); /* on black ground */
    lsn_ground(0, LSN_ELSE, WC3_FOG_STATE_FOGGED);
    G_FowUpdate();
    T_ASSERT(lsn_sent(0, mine, &state));
    T_EQ(state.model, 7);
    mine->s.renderfx |= RF_HIDDEN;
    G_FowUpdate();
    T_ASSERT(lsn_sent(0, mine, &state));
    T_ASSERT(!(state.renderfx & RF_HIDDEN));
    T_ASSERT(G_KnowsBuilding(0, mine));
    T_ASSERT(!globals.CanSeeEntity(2, mine));
    lsn_end();
}

/* Under the dark mask the neutral ones show on ground nobody has seen, and their marker has the dot. */
TEST(wc3_last_seen, the_dark_mask_shows_a_still_one) {
    lsn_begin();
    entityState_t state;
    edict_t *mine = lsn_building(MAKEFOURCC('n', 'g', 'o', 'l'), PLAYER_NEUTRAL_PASSIVE, LSN_ELSE, 0);
    game.clients[0].ps.rdflags |= RDF_DARKMASK;
    G_FowUpdate();
    mine->s.renderfx |= RF_HIDDEN;
    G_FowUpdate();
    T_ASSERT(lsn_sent(0, mine, &state));
    T_ASSERT(!(state.renderfx & RF_HIDDEN));
    T_ASSERT(!G_KnowsBuilding(0, mine));
    T_EQ(EFX_GAME_VARIANT_GET(state.effect_flags), WC3_MINIMAP_CONTACT_NONE);
    game.clients[0].ps.rdflags &= ~RDF_DARKMASK;
    lsn_end();
}

/* A script blackens the ground there and fogs it again: hidden, then remembered as before (unseen-building.j). */
TEST(wc3_last_seen, black_ground_hides_it) {
    edict_t *building = lsn_begin();
    entityState_t state;
    lsn_see(0, false);
    G_FowUpdate();
    building->s.model = 8;
    lsn_ground(0, 0, WC3_FOG_STATE_MASKED);
    G_FowUpdate();
    T_ASSERT(!globals.CanSeeEntity(0, building));
    lsn_ground(0, 0, WC3_FOG_STATE_FOGGED);
    G_FowUpdate();
    T_ASSERT(lsn_sent(0, building, &state));
    T_EQ(state.model, 7);
    lsn_end();
}

/* A click on what is no longer there is a click on the ground; one on a building that still stands names it. */
TEST(wc3_last_seen, a_click_on_a_picture_is_one_on_the_ground) {
    edict_t *building = lsn_begin();
    gameClient_t const *client = game.clients;
    lsn_see(0, false);
    G_FowUpdate();
    T_ASSERT(G_ClickTarget(client, building->s.number) == building);
    building->s.renderfx |= RF_HIDDEN;
    T_NULL(G_ClickTarget(client, building->s.number));
    building->s.renderfx &= ~RF_HIDDEN;
    building->svflags |= SVF_DEADMONSTER;
    building->health.value = 0;
    T_NULL(G_ClickTarget(client, building->s.number));
    G_FreeEdict(building);
    T_NOT_NULL(lsn_left());
    T_NULL(G_ClickTarget(client, lsn_left()->s.number));
    lsn_end();
}

/* Neither what hangs on it now nor its new colour tells the player anything. */
TEST(wc3_last_seen, its_art_and_its_colour) {
    edict_t *building = lsn_begin();
    color32_t color;
    edict_t *art = G_Spawn();
    art->unit_flags |= UNIT_FLAG_SPECIAL_EFFECT;
    art->movetype = MOVETYPE_LINK, art->goalentity = building, art->owner = building, art->s.model = 3;
    T_ASSERT(globals.CanSeeEntity(0, art));
    building->vertex_color = MAKE(color32_t, 10, 20, 30, 255);
    G_SetUnitFlag(building, UNIT_FLAG_VERTEX_COLOR_SET, true);
    lsn_see(0, false);
    G_FowUpdate();
    T_ASSERT(!globals.CanSeeEntity(0, art));
    T_ASSERT(globals.CanSeeEntity(2, art));
    building->vertex_color = MAKE(color32_t, 200, 0, 0, 255);
    T_ASSERT(G_UnitTint(g_edicts, building, &color));
    T_EQ(color.r, 10);
    T_ASSERT(G_UnitTint(g_edicts + 2, building, &color));
    T_EQ(color.r, 200);
    lsn_end();
}

/* A computer goes on knowing the building itself: no look is kept for it. */
TEST(wc3_last_seen, a_computer_keeps_no_picture) {
    edict_t *building = lsn_begin();
    G_InitVisibility(building);
    building->vision->seen |= 1u << 4;
    G_FowUpdate();
    T_EQ(building->vision->recalled, 0u);
    T_ASSERT(building->vision->seen & (1u << 4));
    lsn_end();
}

TEST(wc3_last_seen, a_save_keeps_them) {
    edict_t *building = lsn_begin();
    entityState_t state;
    cstring_t const path = Test_TempPath("last-seen.bin");
    lsn_see(0, false);
    G_FowUpdate();
    building->s.frame += 900;
    uint32_t const number = building->s.number;
    edict_t *gone = lsn_building(MAKEFOURCC('h', 'h', 'o', 'u'), 1, 100, 0);
    lsn_see(0, true);
    G_FowUpdate(), G_FowUpdate();
    lsn_see(0, false);
    G_FowUpdate();
    G_FreeEdict(gone);
    T_NOT_NULL(lsn_left());
    building->s.frame += 900;
    uint32_t const frame = G_LastLook(0, building)->state.frame;
    T_ASSERT(WriteGame(path));
    T_ASSERT(ReadGame(path));
    building = g_edicts + number;
    T_ASSERT(lsn_sent(0, building, &state));
    T_EQ(state.frame, frame);
    T_NE(state.frame, building->s.frame);
    T_EQ(state.model, building->s.model); /* numbered anew, from the building's type */
    T_ASSERT(lsn_left() && lsn_sent(0, lsn_left(), &state));
    T_EQ(state.class_id, MAKEFOURCC('h', 'h', 'o', 'u'));
    T_FEQ(state.origin.x, 100, 0.1f);
    remove(path);
    lsn_end();
}

#endif
