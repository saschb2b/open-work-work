/* The minimap shows a map's playable area (issue #509): World Editor draws war3mapMap.blp over the terrain less
 * war3map.w3i's four margins, and 1.29.2 lays fog, contacts and the camera box over that same area, aspect-fit in the
 * frame. The margins' never-explored boundary covered the picture's edges in black when we spanned the whole terrain.
 * docs/games/warcraft-3/minimap-playable-area.md. */
#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_game.h"
#include "games/warcraft-3/renderer/w3m/r_war3map.h"

#define TEST_W3I_SIZE 160 // bytes; room for the header, the strings and everything up to the flags

/* A war3map.w3i up to its flags as World Editor writes it: format 25 (1.29.2) or 28 (four game-version words after
 * the editor version), name "Probe", empty author, description and players, then camera bounds, margins, playable
 * size and flags. Returns its size. */
static size_t test_w3i(uint8_t *out, uint32_t format, int32_t const margins[4], uint32_t flags) {
    size_t at = 12 + (format >= 28 ? 16 : 0);
    memset(out, 0, TEST_W3I_SIZE);
    memcpy(out, &format, 4);
    memcpy(out + at, "Probe", 6), at += 6 + 3;
    at += 8 * 4; /* camera bounds: the minimap does not use them (the probe's fog reached the playable edge) */
    memcpy(out + at, margins, 16), at += 16;
    at += 8; /* playable width and height: World Editor writes the terrain less the margins */
    memcpy(out + at, &flags, 4);
    return at + 4;
}

#include "test_renderer_minimap_world.inc"
#include "test_renderer_minimap_outline.inc"
#include "test_renderer_minimap_letterbox.inc"
#include "test_renderer_minimap_edges.inc"

TEST(renderer_minimap, w3i_margins_are_read_in_both_layouts) {
    int32_t const margins[4] = { 18, 14, 8, 16 };
    uint8_t w3i[TEST_W3I_SIZE];
    w3MapInfo_t info;
    FOR_LOOP(i, 2) {
        size_t const size = test_w3i(w3i, i ? 28 : 25, margins, 0x9c14);
        memset(&info, 0xff, sizeof(info));
        T_ASSERT(R_W3ParseMapInfo(w3i, size, &info));
        T_EQ(info.flags, 0x9c14u);
        FOR_LOOP(m, 4) T_EQ(info.margins[m], margins[m]);
        T_ASSERT(!R_W3ParseMapInfo(w3i, size - 1, &info)); /* the flags cut off */
    }
}

/* (2)BootyBay.w3m's terrain and margins: 192x96 tiles from (-12544, -6400), 160x72 of them playable. */
TEST(renderer_minimap, fog_contacts_and_camera_box_span_the_playable_area) {
    struct render_globals saved = tr;
    int32_t const margins[4] = { 18, 14, 8, 16 };
    war3map_t map = { .width = 193, .height = 97, .center = { -12544, -6400 } };
    uint8_t w3i[TEST_W3I_SIZE];
    vec2_t point;
    tr.world = &map;
    T_ASSERT(R_W3LoadMapInfo(w3i, test_w3i(w3i, 25, margins, 0)));

    rect_t const world = R_MinimapWorld();
    T_FEQ(world.x, -10240.0f, 0.01f); T_FEQ(world.y, -5376.0f, 0.01f);
    T_FEQ(world.w, 20480.0f, 0.01f); T_FEQ(world.h, 9216.0f, 0.01f);

    /* The fog grid spans the terrain: the overlay samples only its playable part, north at the top. */
    rect_t const uv = R_W3MinimapFogUV();
    T_FEQ(uv.x, 18.0f / 192, 0.0001f); T_FEQ(uv.y, 16.0f / 96, 0.0001f);
    T_FEQ(uv.w, 160.0f / 192, 0.0001f); T_FEQ(uv.h, 72.0f / 96, 0.0001f);

    /* Contacts and the camera box: the playable corners are the content's corners; the margin clamps to them. */
    tr.hasMinimap = true;
    tr.minimapRect = (rect_t){ 10, 20, 100, 45 };
    T_ASSERT(R_WorldToMinimap(&(vec2_t){ -10240, -5376 }, &point));
    T_FEQ(point.x, 10.0f, 0.01f); T_FEQ(point.y, 65.0f, 0.01f);
    T_ASSERT(R_WorldToMinimap(&(vec2_t){ 10240, 3840 }, &point));
    T_FEQ(point.x, 110.0f, 0.01f); T_FEQ(point.y, 20.0f, 0.01f);
    T_ASSERT(R_WorldToMinimap(&(vec2_t){ 0, -768 }, &point));
    T_FEQ(point.x, 60.0f, 0.01f); T_FEQ(point.y, 42.5f, 0.01f);
    T_ASSERT(R_WorldToMinimap(&(vec2_t){ -12544, -6400 }, &point));
    T_FEQ(point.x, 10.0f, 0.01f); T_FEQ(point.y, 65.0f, 0.01f);
    tr = saved;
}

/* Without a war3map.w3i, or with margins the terrain cannot hold, the minimap spans the whole terrain (logged). */
TEST(renderer_minimap, the_whole_terrain_without_usable_margins) {
    struct render_globals saved = tr;
    int32_t const wide[4] = { 100, 100, 0, 0 };
    war3map_t map = { .width = 129, .height = 129, .center = { -8192, -6144 } };
    uint8_t w3i[TEST_W3I_SIZE];
    tr.world = &map;
    FOR_LOOP(i, 2) {
        T_ASSERT(!(i ? R_W3LoadMapInfo(w3i, test_w3i(w3i, 25, wide, 0)) : R_W3LoadMapInfo(NULL, 0)));
        rect_t const world = R_MinimapWorld(), uv = R_W3MinimapFogUV();
        T_FEQ(world.x, -8192.0f, 0.01f); T_FEQ(world.y, -6144.0f, 0.01f);
        T_FEQ(world.w, 16384.0f, 0.01f); T_FEQ(world.h, 16384.0f, 0.01f);
        T_FEQ(uv.x, 0.0f, 0.0001f); T_FEQ(uv.y, 0.0f, 0.0001f); T_FEQ(uv.w, 1.0f, 0.0001f); T_FEQ(uv.h, 1.0f, 0.0001f);
    }
    tr = saved;
}
