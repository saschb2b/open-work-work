#ifdef BZ_TESTS
/*
 * At the start of a melee game retail 1.29.2 shows every gold mine, every neutral building and every creep camp on
 * the minimap, across the whole map and before any of it is explored. A camp is one circle coloured by the camp's
 * total creep level (UI\MiscData.txt [Minimap]); it goes away when the camp is cleared.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../g_minimap_markers.h"
#include "../units/creep_camp.h"
#include "games/warcraft-3/common/minimap.h"
#include "common/game_datagram.h"
#include "common/peers.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
bool run_test_jass(cstring_t src);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

#define MMC_SMALL_MODEL 101 // model index the test registers for MinimapCreepCamp
#define MMC_TOUGH_MODEL 102 // model index the test registers for MinimapCreepCampTough
#define MMC_GOLD_MODEL 103 // model index the test registers for MinimapResource
#define MMC_NEUTRAL_MODEL 104 // model index the test registers for MinimapNeutral

static char const mmc_agld_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Data11\"\n"
    "C;Y2;X1;K\"Agld\"\nC;Y2;X2;K\"Agld\"\nC;Y2;X3;K12500\n"
    "E\n";

/* Not retail's numbers, so a constant copied into C cannot pass: retail has 26 cells, 10 and 20, 1.3 and
 * 255,0,200,0 / 255,255,128,0 / 255,220,0,0. */
static char const mmc_misc[] =
    "[Misc]\nCreepCampPathingCellDistance=10\n"
    "[Minimap]\nMinimapMiddleCampThreshold=7\nMinimapToughCampThreshold=12\nMinimapMiddleCampScale=1.5\n"
    "MinimapWeakCampColor=255,1,201,2\nMinimapMiddleCampColor=255,250,120,3\nMinimapToughCampColor=255,210,4,5\n";

static char const mmc_skin[] =
    "[Default]\n"
    "MinimapResource=UI\\Minimap\\MiniMap-Goldmine.mdl\n"
    "MinimapNeutral=UI\\Minimap\\MiniMap-NeutralBuilding.mdl\n"
    "MinimapCreepCamp=UI\\Minimap\\MiniMap-CreepLoc-Small.mdl\n"
    "MinimapCreepCampTough=UI\\Minimap\\MiniMap-CreepLoc-Large.mdl\n";

static int mmc_model_index(cstring_t path) {
    if (strstr(path, "CreepLoc-Small")) return MMC_SMALL_MODEL;
    if (strstr(path, "CreepLoc-Large")) return MMC_TOUGH_MODEL;
    if (strstr(path, "Goldmine")) return MMC_GOLD_MODEL;
    if (strstr(path, "NeutralBuilding")) return MMC_NEUTRAL_MODEL;
    return 1;
}

typedef struct {
    stbIniCache_t misc, theme, saved_misc, saved_theme;
    slkTestData_t *rows, *old_rows;
    int (*old_model_index)(cstring_t);
} mmcFixture_t;

static void mmc_begin(mmcFixture_t *f) {
    memset(f, 0, sizeof(*f));
    reset_entities();
    setup_test_world();
    /* A melee map: the markers belong to maps with the dark mask (t_fog_dark_mask.c has the other kind). */
    ((mapInfo_t *)level.mapinfo)->flags |= masked_area_are_partially_visible;
    f->saved_misc = game.config.misc;
    f->saved_theme = game.config.theme;
    T_ASSERT(Stb_IniCacheLoadBuffer(&f->misc, mmc_misc));
    T_ASSERT(Stb_IniCacheLoadBuffer(&f->theme, mmc_skin));
    game.config.misc = f->misc;
    game.config.theme = f->theme;
    f->old_model_index = game_test_media.ModelIndex;
    game_test_media.ModelIndex = mmc_model_index;
    f->rows = parse_slk_string(mmc_agld_slk);
    f->old_rows = G_SetSLKRows("AbilityData", f->rows);
    G_SetCreepCampMarkersShown(-1, true);
    G_FowInit();
    G_FowConnectPlayer(0);
    G_FowConnectPlayer(1);
    /* The frame runs the map script's events: give it a script. */
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
}

static void mmc_end(mmcFixture_t *f) {
    G_FowShutdown();
    reset_entities();
    G_SetSLKRows("AbilityData", f->old_rows);
    free_slk_rows(f->rows);
    game_test_media.ModelIndex = f->old_model_index;
    game.config.misc = f->saved_misc;
    game.config.theme = f->saved_theme;
    Stb_IniCacheFree(&f->misc);
    Stb_IniCacheFree(&f->theme);
    level.started = false;
    level.scriptsStarted = false;
}

/* The game's own frame: the markers are kept by the scheduler, not by a call a test makes. The first one starts the
 * map's script (G_StartScripts), so the creeps a test made before it stand in their camps as main() ends. */
static void mmc_frame(void) {
    level.started = true;
    globals.RunFrame();
}

static edict_t *mmc_unit(uint32_t type, uint32_t player, float x, float y) {
    edict_t *unit = alloc_test_unit(type, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->s.model = 1;
    unit->health.value = unit->health.max_value = 100.0f;
    return unit;
}

/* A player whose only sight is a scout in the south-west corner. */
static edict_t *mmc_scout(uint32_t player) {
    edict_t *scout = mmc_unit(MAKEFOURCC('h','f','o','o'), player, -900.0f, -900.0f);
    scout->runtime.sight_radius.day = scout->runtime.sight_radius.night = 64.0f;
    return scout;
}

static edict_t *mmc_mine(float x, float y) {
    static UnitAbilities_t const agld = { .abilList = "Agld" };
    edict_t *mine = mmc_unit(MAKEFOURCC('n','g','o','l'), PLAYER_NEUTRAL_PASSIVE, x, y);
    mine->data.UnitAbilities = &agld;
    mine->s.flags |= EF_RESOURCE_SOURCE;
    mine->resources = 12500;
    return mine;
}

/* A creep joins its camp as it is made (G_CreepGuardInit), which alloc_test_unit leaves out. */
static edict_t *mmc_creep(UnitBalance_t const *balance, float x, float y) {
    edict_t *creep = mmc_unit(MAKEFOURCC('n','f','r','p'), PLAYER_NEUTRAL_AGGRESSIVE, x, y);
    creep->data.UnitBalance = balance;
    G_CreepCampJoin(creep);
    return creep;
}

/* What one player's snapshot says is at a point: the entity the server would send with that minimap contact. */
static edict_t *mmc_contact_at(uint32_t player, float x, float y, wc3MinimapContact_t contact) {
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        entityState_t state;
        if (!ent->inuse || !ent->s.model || i < game.max_clients || !globals.CanSeeEntity(player, ent)) continue;
        state = ent->s;
        globals.CustomizeEntity(player, ent, &state);
        if (wc3_minimap_contact_get(state.effect_flags) != contact) continue;
        if (fabsf(state.origin.x - x) <= 1.0f && fabsf(state.origin.y - y) <= 1.0f) return ent;
    }
    return NULL;
}

static uint32_t mmc_count(uint32_t player, wc3MinimapContact_t contact) {
    uint32_t count = 0;
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        entityState_t state;
        if (!ent->inuse || !ent->s.model || i < game.max_clients || !globals.CanSeeEntity(player, ent)) continue;
        state = ent->s;
        globals.CustomizeEntity(player, ent, &state);
        if (wc3_minimap_contact_get(state.effect_flags) == contact) count++;
    }
    return count;
}

static bool mmc_color_is(color32_t c, uint8_t r, uint8_t g, uint8_t b) {
    return c.r == r && c.g == g && c.b == b && c.a == 255;
}

static void mmc_kill(edict_t *unit) {
    unit->health.value = 0.0f;
    unit->svflags |= SVF_DEADMONSTER;
}

TEST(wc3_minimap_camps, a_gold_mine_outside_vision_is_a_contact_at_start) {
    mmcFixture_t f;
    edict_t *mine, *marker;

    mmc_begin(&f);
    mmc_scout(0);
    mine = mmc_mine(700.0f, 700.0f);
    G_FowUpdate();
    T_ASSERT(!G_FowPlayerCanSeeEntity(0, mine));

    mmc_frame();
    marker = mmc_contact_at(0, 700.0f, 700.0f, WC3_MINIMAP_CONTACT_GOLD_MINE);
    T_NOT_NULL(marker);
    T_ASSERT(marker != mine);
    T_EQ(marker->s.model, MMC_GOLD_MODEL);
    T_ASSERT(marker->s.renderfx & RF_HIDDEN);       /* nothing is drawn in the world */
    T_ASSERT(marker->s.flags & EF_NOT_SELECTABLE);  /* and nothing can be clicked there */

    /* Once the player knows the mine, its own contact is the one sent, not a second icon over it. */
    level.fow.players[0].explored[G_FowWorldToCellY(700.0f) * level.fow.width + G_FowWorldToCellX(700.0f)] = 1;
    T_ASSERT(G_FowPlayerCanSeeEntity(0, mine));
    T_ASSERT(mmc_contact_at(0, 700.0f, 700.0f, WC3_MINIMAP_CONTACT_GOLD_MINE) == mine);

    /* A collapsed mine leaves the minimap. */
    mmc_kill(mine);
    level.fow.players[0].explored[G_FowWorldToCellY(700.0f) * level.fow.width + G_FowWorldToCellX(700.0f)] = 0;
    mmc_frame();
    T_NULL(mmc_contact_at(0, 700.0f, 700.0f, WC3_MINIMAP_CONTACT_GOLD_MINE));
    mmc_end(&f);
}

TEST(wc3_minimap_camps, a_neutral_building_outside_vision_is_a_contact_at_start) {
    static UnitUI_t const tavern_ui = { .neutralBuildingMinimapIcon = true };
    mmcFixture_t f;
    edict_t *tavern, *marker;

    mmc_begin(&f);
    mmc_scout(0);
    tavern = mmc_unit(MAKEFOURCC('n','t','a','v'), PLAYER_NEUTRAL_PASSIVE, -700.0f, 700.0f);
    tavern->data.UnitUI = &tavern_ui;
    mmc_frame();
    marker = mmc_contact_at(0, -700.0f, 700.0f, WC3_MINIMAP_CONTACT_NEUTRAL_BUILDING);
    T_NOT_NULL(marker);
    T_ASSERT(marker != tavern);
    T_EQ(marker->s.model, MMC_NEUTRAL_MODEL);
    mmc_end(&f);
}

#include "t_minimap_camp_tints.inc"

/* One circle per camp, whatever its size, coloured and sized by the sum of its creeps' levels. */
TEST(wc3_minimap_camps, each_camp_is_one_marker_coloured_by_its_total_level) {
    static UnitBalance_t b2 = { .level = 2 }, b3 = { .level = 3 }, b4 = { .level = 4 }, b6 = { .level = 6 },
                         b7 = { .level = 7 };
    mmcFixture_t f;
    edict_t *weak, *middle, *tough, *tough_member;
    color32_t tint;

    mmc_begin(&f);
    mmc_scout(0);
    mmc_creep(&b2, -600.0f, 500.0f);   /* weak: 2 + 3 = 5, under 7 */
    mmc_creep(&b3, -500.0f, 500.0f);
    mmc_creep(&b4, 500.0f, -600.0f);   /* middle: 4 + 4 = 8, from 7 */
    mmc_creep(&b4, 500.0f, -400.0f);
    mmc_creep(&b6, 600.0f, 600.0f);    /* tough: 6 + 7 = 13, from 12 */
    tough_member = mmc_creep(&b7, 700.0f, 600.0f);
    G_FowUpdate();

    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 3);
    weak = mmc_contact_at(0, -600.0f, 500.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP);
    middle = mmc_contact_at(0, 500.0f, -600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP);
    tough = mmc_contact_at(0, 600.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP);
    T_NOT_NULL(weak); T_NOT_NULL(middle); T_NOT_NULL(tough);

    T_ASSERT(G_MinimapMarkerTint(weak, &tint) && mmc_color_is(tint, 1, 201, 2));
    T_EQ(weak->s.model, MMC_SMALL_MODEL);
    T_FEQ(weak->s.scale, 1.0f, 0.0001f);
    T_ASSERT(G_MinimapMarkerTint(middle, &tint) && mmc_color_is(tint, 250, 120, 3));
    T_EQ(middle->s.model, MMC_SMALL_MODEL);
    T_FEQ(middle->s.scale, 1.5f, 0.0001f);
    T_ASSERT(G_MinimapMarkerTint(tough, &tint) && mmc_color_is(tint, 210, 4, 5));
    T_EQ(tough->s.model, MMC_TOUGH_MODEL);
    T_FEQ(tough->s.scale, 1.0f, 0.0001f);
    T_ASSERT(tough->s.renderfx & RF_HIDDEN);
    T_ASSERT(tough->s.flags & EF_NOT_SELECTABLE);

    /* The colour travels to the client in the per-frame entity tint datagram, as the result to draw. */
    {
        uint8_t data[4096];
        uint16_t header, number = (uint16_t)tough->s.number;
        uint8_t entry[sizeof(uint16_t) + sizeof(color32_t)];
        uint32_t size = G_WriteClientDatagram(&g_edicts[0], data, sizeof(data));
        bool found = false;
        T_ASSERT(size > sizeof(header));
        memcpy(&header, data, sizeof(header));
        T_ASSERT(header & BZ_GAME_DATAGRAM_ENTITY_TINTS);
        memcpy(entry, &number, sizeof(number));
        memcpy(entry + sizeof(number), &(color32_t){ 210, 4, 5, 255 }, sizeof(color32_t));
        for (uint32_t i = 0; i + sizeof(entry) <= size && !found; i++) found = !memcmp(data + i, entry, sizeof(entry));
        T_ASSERT(found);
    }

    /* The camp keeps the rank it had as the map started when a creep dies out of sight (#1096: 1.29.2 kept two Doom
     * Guards and a Gnoll orange after both Doom Guards died; this test expected the colour to follow the survivors). */
    mmc_kill(tough_member);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 3);
    tough = mmc_contact_at(0, 600.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP);
    T_NOT_NULL(tough);
    T_ASSERT(G_MinimapMarkerTint(tough, &tint) && mmc_color_is(tint, 210, 4, 5));
    mmc_end(&f);
}

/* Cleared out of sight, a camp keeps its disc until the player sees the spot (#1096, measured in 1.29.2; this test
 * used to expect the disc gone with the last creep, which retail does not do). */
TEST(wc3_minimap_camps, a_cleared_camp_leaves_the_minimap_once_its_spot_is_seen) {
    static UnitBalance_t b3 = { .level = 3 };
    mmcFixture_t f;
    edict_t *scout, *a, *b;

    mmc_begin(&f);
    scout = mmc_scout(0);
    a = mmc_creep(&b3, 600.0f, 600.0f);
    b = mmc_creep(&b3, 650.0f, 650.0f);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 1);
    mmc_kill(a);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 1);
    mmc_kill(b);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 1);
    scout->runtime.sight_radius.day = scout->runtime.sight_radius.night = 150.0f;
    scout->s.origin.x = scout->s.origin.y = 600.0f;
    mmc_frame();
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 0);
    mmc_end(&f);
}

/* A camp reaches CreepCampPathingCellDistance from its leader and does not chain from creep to creep (#3254). This test
 * used to expect one disc at the middle of the first three. */
TEST(wc3_minimap_camps, a_camp_reaches_from_the_creep_that_began_it) {
    static UnitBalance_t b1 = { .level = 1 };
    mmcFixture_t f;

    mmc_begin(&f);
    mmc_scout(0);
    /* 10 cells of 32 units: 300 from the leader is in, 400 and 600 are not. */
    mmc_creep(&b1, -700.0f, 0.0f);
    mmc_creep(&b1, -400.0f, 0.0f);
    mmc_creep(&b1, -100.0f, 0.0f);
    mmc_creep(&b1, 300.0f, 0.0f);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 3);
    T_NOT_NULL(mmc_contact_at(0, -700.0f, 0.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));
    T_NOT_NULL(mmc_contact_at(0, -100.0f, 0.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));
    T_NOT_NULL(mmc_contact_at(0, 300.0f, 0.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));
    mmc_end(&f);
}

/* The creep-camp display is on at start, as in retail, and each player can turn it off for themselves. */
TEST(wc3_minimap_camps, the_camp_filter_is_on_by_default_and_per_player) {
    static UnitBalance_t b3 = { .level = 3 };
    mmcFixture_t f;

    mmc_begin(&f);
    mmc_scout(0);
    mmc_scout(1);
    mmc_creep(&b3, 600.0f, 600.0f);
    mmc_frame();
    T_ASSERT(G_CreepCampMarkersShown(0) && G_CreepCampMarkersShown(1));
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 1);

    currentplayer = &game.clients[0].ps;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetCreepCampFilterState(false)\n"
        "endfunction\n"));
    currentplayer = NULL;
    T_ASSERT(!G_CreepCampMarkersShown(0));
    T_ASSERT(G_CreepCampMarkersShown(1));
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 0);
    T_EQ(mmc_count(1, WC3_MINIMAP_CONTACT_CREEP_CAMP), 1);

    G_SetCreepCampMarkersShown(0, true);
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 1);
    mmc_end(&f);
}

/* The markers are derived from the units every frame, so a save holds none and the load rebuilds them. */
TEST(wc3_minimap_camps, markers_stay_out_of_saves_and_come_back_after_a_load) {
    static UnitBalance_t b3 = { .level = 3 };
    cstring_t const filename = Test_TempPath("wc3-minimap-markers.bin");
    mmcFixture_t f;
    edict_t *marker;
    uint32_t number;

    mmc_begin(&f);
    mmc_scout(0);
    mmc_creep(&b3, 600.0f, 600.0f);
    mmc_frame();
    marker = mmc_contact_at(0, 600.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP);
    T_NOT_NULL(marker);
    number = marker->s.number;
    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    T_ASSERT(!g_edicts[number].inuse);
    T_EQ(G_MinimapMarkerContact(g_edicts + number), WC3_MINIMAP_CONTACT_NONE);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 1);
    mmc_end(&f);
}

/* A camp's marker stands for creeps out of sight (#848). Measured 2026-12-13 in 1.29.2 (probes mc1 to mc3: three
 * paused creeps 300 apart, a FOG_OF_WAR_VISIBLE modifier over some of them): the disc stayed while the second or the
 * third creep was in sight, went while the first one made was, alone or with others, and came back under fog. With
 * fog off there are no discs (FogEnable(false) makes every unit seen). We sent the disc whatever the player saw.
 * #3254 (camp-disc-sight.j): it is the first creep's place that counts and not that creep. Ours showed the disc over a
 * spot in sight once the first creep was dead, and hid it while that one was seen elsewhere. */
TEST(wc3_minimap_camps, a_camp_marker_hides_while_its_spot_is_in_sight) {
    static UnitBalance_t b3 = { .level = 3 };
    mmcFixture_t f;
    edict_t *scout, *first;

    mmc_begin(&f);
    scout = mmc_scout(0);
    scout->runtime.sight_radius.day = scout->runtime.sight_radius.night = 150.0f;
    first = mmc_creep(&b3, 300.0f, 300.0f);
    mmc_creep(&b3, 450.0f, 300.0f);
    mmc_creep(&b3, 600.0f, 300.0f);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 1);
    scout->s.origin.x = 650.0f, scout->s.origin.y = 400.0f; /* sees the third creep only */
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 1);
    scout->s.origin.x = 300.0f; /* sees the first */
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 0);
    scout->s.origin.x = scout->s.origin.y = -900.0f; /* back under fog */
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 1);

    first->s.origin.x = first->s.origin.y = -900.0f; /* the first creep beside the scout, its old place in the fog */
    mmc_frame();
    T_ASSERT(G_FowPlayerCanSeeEntity(0, first));
    T_NOT_NULL(mmc_contact_at(0, 300.0f, 300.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));
    mmc_kill(first);
    scout->s.origin.x = 300.0f, scout->s.origin.y = 400.0f; /* the spot without a creep, the others 150 and 300 off */
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 0);
    scout->s.origin.x = scout->s.origin.y = -900.0f; /* two creeps live, so the disc is not forgotten */
    mmc_frame();
    T_NOT_NULL(mmc_contact_at(0, 300.0f, 300.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));
    mmc_end(&f);
}

#include "t_minimap_camp_memory.inc"
#include "t_minimap_camp_memory_save.inc"
#include "t_minimap_camp_rank.inc"
#include "t_minimap_camp_spots.inc"
#endif
