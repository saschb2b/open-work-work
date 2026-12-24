#ifdef BZ_TESTS
/*
 * t_blight_remove_tiles.c — removing Blight from a corner clears the four tiles round it, as 1.29.2 does (#1029,
 * tools/parity/probes/create-dispel-grid.j): SetBlight false, SetBlightPoint false and a Blight Dispel step inside a
 * disc leave a 256 by 256 hole round each corner they take, and the terrain texture hides the corners beside it
 * (t_blight_ground.c). The raster read a point blighted while any corner of its tile was, so a removed corner inside a
 * disc left no hole. A dispel keeps the tiles round the corners a living Blight Growth source paints.
 */
#include "../g_local.h"
#include "shared/test.h"

slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);

/* Stock Abgs (the Ziggurat's) on the Footman and stock Abds (the Farm's and Lumber Mill's) on the Peasant, the
 * fixture archive's units, so unit_create can make them. */
static const char brt_units[] =
    "ID;PWXL;N;E\nB;X2;Y3;D0\n"
    "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
    "C;X1;Y2;K\"hfoo\"\nC;X2;K\"Abgs\"\n"
    "C;X1;Y3;K\"hpea\"\nC;X2;K\"Abds\"\n"
    "E\n";
static const char brt_abilities[] =
    "ID;PWXL;N;E\nB;X6;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"Dur1\"\nC;X4;K\"Area1\"\nC;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\n"
    "C;X1;Y2;K\"Abgs\"\nC;X2;K\"Abli\"\nC;X3;K0.08\nC;X4;K768\nC;X5;K64\nC;X6;K1\n"
    "C;X1;Y3;K\"Abds\"\nC;X2;K\"Abli\"\nC;X3;K0.08\nC;X4;K768\nC;X5;K64\nC;X6;K0\n"
    "E\n";

/* A create-dispel-grid.j scene moved into the test world by whole corners, keeping each point's offset from its corner
 * and its signs, which the corner rounding depends on: what it does at site, and IsPointBlighted over the 32-unit
 * cells 12 west to 11 east and 12 north to 12 south of grid, as 1.29.2 read them (bit 23 the west cell). */
typedef enum { BRT_POINT_OFF, BRT_RADIUS_OFF, BRT_DISPELLER } brtStep_t;

typedef struct {
    char const *name;
    bool disc; /* SetBlight radius 640 at site first; else SetBlightPoint at grid */
    brtStep_t step;
    float radius; /* SetBlight false's */
    vec2_t site, grid;
    uint32_t rows[25]; /* north row first */
} brtScene_t;

static brtScene_t const brt_scenes[] = {
    { "disc", true, BRT_DISPELLER, 0.0f, { -288.0f, -288.0f }, { -288.0f, -288.0f }, {
      0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xff807f,
      0xff807f, 0xff807f, 0xff807f, 0xff807f, 0xff807f, 0xff807f, 0xff807f, 0xffffff, 0xffffff,
      0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff } },
    { "point", false, BRT_DISPELLER, 0.0f, { -288.0f, 288.0f }, { -256.0f, 256.0f }, {
      0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000,
      0x0000f0, 0x0000f0, 0x0000f0, 0x0000f0, 0x0000f0, 0x0000f0, 0x0000f0, 0x0000f0, 0x000000,
      0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000, 0x000000 } },
    { "off-64", true, BRT_RADIUS_OFF, 64.0f, { -288.0f, 288.0f }, { -288.0f, 288.0f }, {
      0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff,
      0xffffff, 0xff807f, 0xff807f, 0xff807f, 0xff807f, 0xff807f, 0xff807f, 0xff807f, 0xff807f,
      0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff } },
    { "off-192", true, BRT_RADIUS_OFF, 192.0f, { 0.0f, 296.0f }, { 0.0f, 296.0f }, {
      0xffffff, 0xffffff, 0xff00ff, 0xff00ff, 0xff00ff, 0xff00ff, 0xf0000f, 0xf0000f, 0xf0000f,
      0xf0000f, 0x00000f, 0x00000f, 0x00000f, 0x00000f, 0x00000f, 0x00000f, 0x00000f, 0x00000f,
      0xf0000f, 0xf0000f, 0xf0000f, 0xf0000f, 0xff00ff, 0xff00ff, 0xff00ff } },
    { "point-off", true, BRT_POINT_OFF, 0.0f, { -288.0f, -552.0f }, { -288.0f, -552.0f }, {
      0xffffff, 0xffffff, 0xffffff, 0xfff807, 0xfff807, 0xfff807, 0xfff807, 0xfff807, 0xfff807,
      0xfff807, 0xfff807, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff,
      0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff, 0xffffff } },
};

typedef struct {
    slkTestData_t *units, *abils, *old_units, *old_abils;
} brtData_t;

static brtData_t brt_begin(void) {
    brtData_t d = { parse_slk_string(brt_units), parse_slk_string(brt_abilities) };
    reset_entities();
    setup_test_world();
    d.old_units = G_SetSLKRows("UnitAbilities", d.units), d.old_abils = G_SetSLKRows("AbilityData", d.abils);
    level.time = 1000;
    return d;
}

static void brt_end(brtData_t *d) {
    reset_entities();
    G_SetSLKRows("UnitAbilities", d->old_units), G_SetSLKRows("AbilityData", d->old_abils);
    free_slk_rows(d->units), free_slk_rows(d->abils);
}

/* Whether raster cell c reads blighted at its centre. */
static bool brt_cell(uint32_t c) {
    float const x = level.blight.bounds.min.x + (float)(c % level.blight.width) * 32.0f + 16.0f;
    float const y = level.blight.bounds.min.y + (float)(c / level.blight.width) * 32.0f + 16.0f;
    return G_IsPointBlighted(&MAKE(vec2_t, x, y));
}

/* Row r's bits as the probe's Grid reads them round grid. */
static uint32_t brt_row(vec2_t const *grid, uint32_t r) {
    float const x0 = floorf(grid->x / 32.0f) * 32.0f - 12.0f * 32.0f + 16.0f;
    float const y = floorf(grid->y / 32.0f) * 32.0f + (12.0f - (float)r) * 32.0f + 16.0f;
    uint32_t bits = 0;
    FOR_LOOP(c, 24) bits = bits << 1 | G_IsPointBlighted(&MAKE(vec2_t, x0 + (float)c * 32.0f, y));
    return bits;
}

TEST(wc3_blight_remove_tiles, removing_a_corner_clears_the_four_tiles_round_it) {
    brtData_t d = brt_begin();
    FOR_LOOP(k, sizeof(brt_scenes) / sizeof(*brt_scenes)) {
        brtScene_t const *s = &brt_scenes[k];
        edict_t *mill;
        memset(level.blight.cells, 0, level.blight.width * level.blight.height);
        if (s->disc) G_SetBlightRadius(&s->site, 640.0f, true);
        else G_SetBlightPoint(&s->grid, true);
        if (s->step == BRT_POINT_OFF) G_SetBlightPoint(&s->site, false);
        else if (s->step == BRT_RADIUS_OFF) G_SetBlightRadius(&s->site, s->radius, false);
        else {
            mill = unit_create(0, MAKEFOURCC('h','p','e','a'), &s->site, 270.0f);
            T_NOT_NULL(mill);
            G_DeferFreeEdict(mill);
            G_RunDeferredFrees();
        }
        FOR_LOOP(r, 25) {
            uint32_t const got = brt_row(&s->grid, r);
            if (got != s->rows[r]) printf("  %s row %u: %06x, 1.29.2 %06x\n", s->name, (unsigned)r, got, s->rows[r]);
            T_EQ(got, s->rows[r]);
        }
    }
    brt_end(&d);
}

/* The hole SetBlightPoint false cuts at 0, 0 reads clear in the four tiles round it and hides sixteen corners, one west
 * and south of it to two east and north, as 1.29.2 draws it. The corners beside it kept their Blight here (#1029), so
 * it lay over ground that read clear. The client's bit of each corner's cell is the first. */
TEST(wc3_blight_remove_tiles, the_texture_hides_the_corners_round_the_hole) {
    vec2_t const at = { 0.0f, 0.0f };
    setup_test_world();
    G_SetBlightRadius(&at, 640.0f, true);
    G_SetBlightPoint(&at, false);
    for (int32_t j = -3; j <= 3; j++)
        for (int32_t i = -3; i <= 3; i++) {
            uint32_t const x = (uint32_t)((i * 128.0f - level.blight.bounds.min.x) / 32.0f);
            uint32_t const y = (uint32_t)((j * 128.0f - level.blight.bounds.min.y) / 32.0f);
            T_EQ(level.blight.cells[x + y * level.blight.width] & 1, i < -1 || i > 2 || j < -1 || j > 2);
        }
    T_ASSERT(!G_IsPointBlighted(&MAKE(vec2_t, 120.0f, -120.0f)));
    T_ASSERT(G_IsPointBlighted(&MAKE(vec2_t, 136.0f, 0.0f)));
}

/* create-dispel-grid.j's living-kept: a Farm whose circle grows to 768 512 east of a Ziggurat whose Blight has grown
 * to 768 clears none of it, not even the tiles at the rim that also touch corners past it: a tile with a corner the
 * Ziggurat still paints stays. */
TEST(wc3_blight_remove_tiles, a_dispeller_keeps_the_tiles_round_a_living_sources_corners) {
    brtData_t d = brt_begin();
    vec2_t const zat = { 0.0f, 0.0f }, fat = { 512.0f, 0.0f };
    uint32_t const cells = level.blight.width * level.blight.height;
    uint8_t *before = gi.MemAlloc(cells);
    uint32_t changed = 0;

    T_NOT_NULL(before);
    T_NOT_NULL(unit_create(0, MAKEFOURCC('h','f','o','o'), &zat, 270.0f));
    for (; level.time <= 2000; level.time += 40) G_RunEntities();
    FOR_LOOP(c, cells) before[c] = brt_cell(c);
    T_ASSERT(G_IsPointBlighted(&MAKE(vec2_t, 832.0f, 64.0f))); /* the tile east of the rim corner (6, 0) */
    T_NOT_NULL(unit_create(0, MAKEFOURCC('h','p','e','a'), &fat, 270.0f));
    for (; level.time <= 3200; level.time += 40) G_RunEntities();
    FOR_LOOP(c, cells) changed += before[c] != brt_cell(c);
    T_EQ(changed, 0u);
    gi.MemFree(before);
    brt_end(&d);
}
#endif
