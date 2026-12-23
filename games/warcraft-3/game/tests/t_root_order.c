#ifdef BZ_TESTS

/* The "root" order (#3210). Retail 1.29.2 (tools/parity/probes/input-root-order.j): an uprooted Ancient given it at a
 * point raises the issued point order event, walks to the place on the grid and roots there, the order current until
 * the rooting ends. A second "root" on the way sends it elsewhere. A place it cannot root on raises the event and
 * stops it, and an own unit in the way is no obstacle. A rooted Ancient refuses it, without an event. Ours refused the
 * order always, and a player's Root raised no event and was no current order. */

#include "t_utils.h"
#include "../skills/s_skills.h"

#define RTORD_START 1000u // milliseconds; level.time when every test begins
#define RTORD_ROOT 852165u // order id of "root"
#define RTORD_MOVE 851986u // order id of "move"
#define RTORD_CELLS 4u // pathing cells; the side of the Ancient's solid footprint
#define RTORD_HALF 64.0f // world units; from the middle of that footprint to its edge
#define RTORD_ANCIENT MAKEFOURCC('h','b','a','r')

static char const rtord_abilities[] =
    "ID;PWXL;N;EBB;Y2;X5\nC;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Dur1\"\n"
    "C;Y1;X5;K\"HeroDur1\"\n"
    "C;Y2;X1;K\"Aroo\"\nC;Y2;X2;K\"Aroo\"\nC;Y2;X3;K1\nC;Y2;X4;K2.5\nC;Y2;X5;K2.5\nE\n";
/* The Barracks stands for the Ancient, with the walk and the solid footprint an Ancient's row has. */
static char const rtord_data[] =
    "ID;PWXL;N;EBB;Y3;X3\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"movetp\"\nC;Y1;X3;K\"pathTex\"\n"
    "C;Y2;X1;K\"hbar\"\nC;Y2;X2;K\"foot\"\nC;Y2;X3;K\"PathTextures\\4x4SimpleSolid.tga\"\n"
    "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K\"foot\"\nE\n";
static UnitAbilities_t rtord_list = { .abilList = "Aroo" };
static slkTestData_t *rtord_rows[2], *rtord_old[2];
static __typeof__(gi.AccessAsset) rtord_access;

/* Serves the footprint: a 24-bit TGA of solid texels (red and blue). Every other file is the fixture archive's. */
static bool rtord_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    if (mode != GAME_ASSET_READ || !io || !path || strcasecmp(path, "PathTextures\\4x4SimpleSolid.tga"))
        return rtord_access(path, mode, io);
    uint8_t *tga = calloc(1, 18 + RTORD_CELLS * RTORD_CELLS * 3);
    tga[2] = 2, tga[12] = RTORD_CELLS, tga[14] = RTORD_CELLS, tga[16] = 24;
    memset(tga + 18, 255, RTORD_CELLS * RTORD_CELLS * 3);
    return *io = (gameAssetIO_t){ .bytes = tga, .size = 18 + RTORD_CELLS * RTORD_CELLS * 3 }, true;
}

/* An uprooted or rooted Ancient of player 0 at the origin of a flat map. */
static edict_t *rtord_begin(bool rooted) {
    edict_t *unit;
    ancientRoot_t *root;
    rtord_rows[0] = parse_slk_string(rtord_abilities), rtord_old[0] = G_SetSLKRows("AbilityData", rtord_rows[0]);
    rtord_rows[1] = parse_slk_string(rtord_data), rtord_old[1] = G_SetSLKRows("UnitData", rtord_rows[1]);
    rtord_access = gi.AccessAsset, gi.AccessAsset = rtord_access_asset;
    reset_entities(); setup_test_world(); level.time = RTORD_START;
    unit = alloc_test_unit(RTORD_ANCIENT, 64.0f, 64.0f);
    unit->data.UnitAbilities = &rtord_list;
    unit->svflags |= SVF_MONSTER; unit->s.player = 0; unit->collision = 16.0f;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->unitinfo.MoveSpeed = 300.0f;
    root = G_AddAncientRoot(unit);
    root->ability = MAKEFOURCC('A','r','o','o'), root->unit_type = unit->class_id;
    root->mode = rooted ? ANCIENT_ROOTED : ANCIENT_UPROOTED;
    if (rooted) unit->aiflags |= AI_IMMOBILE, unit->runtime.flags |= UNIT_BALANCE_BUILDING, unit->s.flags |= EF_BUILDING;
    else unit->aiflags &= ~AI_IMMOBILE, unit->runtime.flags &= ~UNIT_BALANCE_BUILDING, unit->s.flags &= ~EF_BUILDING;
    unit->movetype = rooted ? MOVETYPE_NONE : MOVETYPE_STEP;
    unit_stand(unit);
    return unit;
}

static void rtord_end(void) {
    reset_entities();
    gi.AccessAsset = rtord_access;
    G_SetSLKRows("UnitData", rtord_old[1]), free_slk_rows(rtord_rows[1]);
    G_SetSLKRows("AbilityData", rtord_old[0]), free_slk_rows(rtord_rows[0]);
}

static void rtord_run(uint32_t frames) { FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities(); }

static edict_t *rtord_footman(uint32_t player, vec2_t const *at) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), at->x, at->y);
    unit->svflags |= SVF_MONSTER; unit->s.player = player; unit->movetype = MOVETYPE_STEP; unit->collision = 16.0f;
    return unit;
}

TEST(wc3_root_order, an_uprooted_ancient_walks_there_and_roots) {
    edict_t *unit = rtord_begin(false);
    vec2_t const asked = { 333.0f, 93.0f };
    vec2_t snapped, published;
    T_EQ(G_EvaluateRootPlacement(unit, &asked, &snapped), PLACE_OK);
    T_ASSERT(unit_issueorder(unit, "root", &asked));
    T_EQ(G_GetCurrentOrderId(unit), RTORD_ROOT);
    T_ASSERT(G_GetIssuedOrderPoint(unit, &published));
    T_FEQ(published.x, asked.x, 0.01f); T_FEQ(published.y, asked.y, 0.01f); /* the point as asked for */
    T_ASSERT(G_GetAncientRoot(unit)->approaching);
    for (uint32_t i = 0; i < 60 && G_GetAncientRoot(unit)->approaching; i++) rtord_run(1);
    T_EQ(G_GetAncientRoot(unit)->mode, ANCIENT_ROOTING);
    T_FEQ(unit->s.origin2.x, snapped.x, 1.0f); T_FEQ(unit->s.origin2.y, snapped.y, 1.0f);
    T_EQ(G_GetCurrentOrderId(unit), RTORD_ROOT); /* while it roots too */
    rtord_run(24);
    T_ASSERT(!S_AncientIsRooted(unit));
    rtord_run(3);
    T_ASSERT(S_AncientIsRooted(unit));
    T_EQ(G_GetCurrentOrderId(unit), 0u);
    rtord_end();
}

/* The next snapshot's ground texture: none, one that comes, one that is there. */
typedef enum { RTORD_NO_GROUND, RTORD_GROUND_COMES, RTORD_GROUND_THERE } rtordGround_t;

static rtordGround_t rtord_ground(edict_t *unit) {
    entityState_t state = unit->s;
    globals.CustomizeEntity(0, unit, &state);
    return !state.splat ? RTORD_NO_GROUND : state.renderfx & RF_UBERSPLAT_COMES ? RTORD_GROUND_COMES : RTORD_GROUND_THERE;
}

/* 1.29.2's goes from the order to uproot on and comes from the beginning of the rooting on (input-ground-fade-2.j, s2 and
 * s3). Ours showed it for as long as the Ancient counted as a building, so it changed as the morph ended (#3209). */
TEST(wc3_root_order, its_ground_texture_changes_as_the_morph_begins) {
    edict_t *unit = rtord_begin(true);
    vec2_t const asked = { 333.0f, 93.0f };
    unit->s.splat = 7 | 100 << 16;
    rtord_run(10); /* past its own first second */
    T_EQ(rtord_ground(unit), RTORD_GROUND_THERE);
    T_ASSERT(unit_issueimmediateorder(unit, "unroot"));
    T_EQ(G_GetAncientRoot(unit)->mode, ANCIENT_UPROOTING);
    T_EQ(rtord_ground(unit), RTORD_NO_GROUND);
    rtord_run(27);
    T_EQ(G_GetAncientRoot(unit)->mode, ANCIENT_UPROOTED);
    T_EQ(rtord_ground(unit), RTORD_NO_GROUND);
    T_ASSERT(unit_issueorder(unit, "root", &asked));
    T_EQ(rtord_ground(unit), RTORD_NO_GROUND); /* on its way */
    for (uint32_t i = 0; i < 60 && G_GetAncientRoot(unit)->approaching; i++) rtord_run(1);
    T_EQ(G_GetAncientRoot(unit)->mode, ANCIENT_ROOTING);
    T_EQ(rtord_ground(unit), RTORD_GROUND_COMES);
    rtord_run(27);
    T_ASSERT(S_AncientIsRooted(unit));
    T_EQ(rtord_ground(unit), RTORD_GROUND_THERE);
    rtord_end();
}

TEST(wc3_root_order, a_second_root_on_the_way_sends_it_elsewhere) {
    edict_t *unit = rtord_begin(false);
    vec2_t const east = { 320.0f, 64.0f }, north = { 64.0f, 320.0f };
    vec2_t snapped;
    T_ASSERT(unit_issueorder(unit, "root", &east));
    rtord_run(3);
    T_ASSERT(unit_issueorder(unit, "root", &north));
    T_EQ(G_EvaluateRootPlacement(unit, &north, &snapped), PLACE_OK);
    T_FEQ(G_GetAncientRoot(unit)->destination.x, snapped.x, 0.01f);
    T_FEQ(G_GetAncientRoot(unit)->destination.y, snapped.y, 0.01f);
    rtord_run(80);
    T_ASSERT(S_AncientIsRooted(unit));
    T_FEQ(unit->s.origin2.y, snapped.y, 1.0f);
    rtord_end();
}

TEST(wc3_root_order, a_blocked_place_raises_the_event_and_stops_it) {
    edict_t *unit = rtord_begin(false);
    vec2_t const away = { 600.0f, 64.0f }, asked = { 320.0f, 320.0f };
    vec2_t snapped, published;
    T_EQ(G_EvaluateRootPlacement(unit, &asked, &snapped), PLACE_OK);
    rtord_footman(1, &snapped); /* an enemy's */
    T_ASSERT(unit_issueorder(unit, "move", &away));
    rtord_run(2);
    T_ASSERT(!unit_issueorder(unit, "root", &asked));
    T_ASSERT(G_GetIssuedOrderPoint(unit, &published));
    T_FEQ(published.x, asked.x, 0.01f); T_FEQ(published.y, asked.y, 0.01f);
    T_EQ(G_GetCurrentOrderId(unit), 0u);
    T_EQ(G_GetAncientRoot(unit)->mode, ANCIENT_UPROOTED);
    rtord_run(1);
    float const x = unit->s.origin2.x;
    rtord_run(5);
    T_FEQ(unit->s.origin2.x, x, 0.01f);
    rtord_end();
}

/* 1.29.2 (tools/parity/probes/input-site-clear.j) gives the unit a Move order off the place at once: over the side it
 * stands nearest to, 160 to 192 past the edge, its other coordinate 0 to 32 further. */
TEST(wc3_root_order, an_own_unit_in_the_way_is_sent_off_the_place) {
    edict_t *unit = rtord_begin(false), *foot;
    vec2_t const asked = { 320.0f, 64.0f };
    vec2_t snapped, at, sent;
    unit->pathtex = M_LoadPathTex(G_UnitData(RTORD_ANCIENT)->pathingTexture);
    T_NE(unit->pathtex, NULL);
    T_EQ(G_EvaluateRootPlacement(unit, &asked, &snapped), PLACE_OK);
    at = MAKE(vec2_t, snapped.x + 48.0f, snapped.y + 16.0f);
    foot = rtord_footman(0, &at);
    foot->stand = unit_stand; foot->think = monster_think; foot->unitinfo.MoveSpeed = 270.0f;
    unit_stand(foot);
    T_ASSERT(unit_issueorder(unit, "root", &asked));
    T_EQ(G_GetCurrentOrderId(foot), RTORD_MOVE);
    T_ASSERT(G_GetIssuedOrderPoint(foot, &sent));
    T_FEQ(sent.x, snapped.x + RTORD_HALF + 176.0f, 16.0f);
    T_FEQ(sent.y, at.y + 16.0f, 16.0f);
    rtord_run(80);
    T_ASSERT(S_AncientIsRooted(unit));
    T_FEQ(unit->s.origin2.x, snapped.x, 1.0f);
    T_ASSERT(CM_DistanceToPathingFootprint(unit, &foot->s.origin2) >= foot->collision);
    gi.MemFree(unit->pathtex), unit->pathtex = NULL;
    rtord_end();
}

TEST(wc3_root_order, a_rooted_ancient_refuses_it_without_an_event) {
    edict_t *unit = rtord_begin(true);
    vec2_t const asked = { 320.0f, 64.0f };
    vec2_t published;
    T_ASSERT(!unit_issueorder(unit, "root", &asked));
    T_ASSERT(!G_GetIssuedOrderPoint(unit, &published));
    T_ASSERT(S_AncientIsRooted(unit));
    rtord_end();
}

#endif
