#ifdef BZ_TESTS
/*
 * t_building_ground.c - what a snapshot says of the ground texture of a building (skills/s_building_ground.c, #3209 and
 * #2975). 1.29.2 lets the ground of one made during the game come, has that of a building new to the player there at once
 * and lets it go as the building dies (tools/parity/probes/input-ground-fade.j, -2.j and -3.j). An Ancient's: t_root_order.c.
 */
#include "t_utils.h"

void unit_birth(edict_t *self); /* units/m_unit.c */

#define BGT_HALL MAKEFOURCC('h', 'b', 'a', 'r') // a building type
#define BGT_FOOT MAKEFOURCC('h', 'f', 'o', 'o') // no building
#define BGT_SIZE 100                            // Scale of the picture's row: world units from its middle to its edge

/* What the renderer goes by (r_ubersplat.c): no picture, one that a client without it lets come, one it shows whole. */
typedef enum { BGT_NONE, BGT_COMES, BGT_THERE } bgtGround_t;

/* Both types name a ground texture, as a map's own type may. */
static char const bgt_ui_slk[] =
    "ID;PWXL;N;E\nB;X4;Y3;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\nC;X4;K\"uberSplat\"\n"
    "C;X1;Y2;K\"hbar\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nC;X4;K\"HMED\"\n"
    "C;X1;Y3;K\"hfoo\"\nC;X2;K0\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nC;X4;K\"HMED\"\nE\n";
static char const bgt_splat_slk[] =
    "ID;PWXL;N;E\nB;X4;Y2;D0\n"
    "C;X1;Y1;K\"Name\"\nC;X2;K\"Dir\"\nC;X3;K\"file\"\nC;X4;K\"Scale\"\n"
    "C;X1;Y2;K\"HMED\"\nC;X2;K\"ReplaceableTextures\\\\Splats\"\nC;X3;K\"HumanUberSplat\"\nC;X4;K100\nE\n";

static slkTestData_t *bgt_rows[2], *bgt_old[2];

static void bgt_begin(uint32_t ms) {
    bgt_rows[0] = parse_slk_string(bgt_ui_slk), bgt_old[0] = G_SetSLKRows("UnitUI", bgt_rows[0]);
    bgt_rows[1] = parse_slk_string(bgt_splat_slk), bgt_old[1] = G_SetSLKRows("UberSplatData", bgt_rows[1]);
    reset_entities();
    setup_test_world();
    level.time = ms;
}

static void bgt_end(void) {
    reset_entities();
    G_SetSLKRows("UberSplatData", bgt_old[1]), free_slk_rows(bgt_rows[1]);
    G_SetSLKRows("UnitUI", bgt_old[0]), free_slk_rows(bgt_rows[0]);
}

static bgtGround_t bgt_ground(edict_t *ent) {
    entityState_t state = ent->s;
    globals.CustomizeEntity(0, ent, &state);
    return !state.splat ? BGT_NONE : state.renderfx & RF_UBERSPLAT_COMES ? BGT_COMES : BGT_THERE;
}

/* The client learns for a whole second that the building is new: when its model is not loaded yet it draws no picture for
 * several snapshots, and with the mark in the first one alone a Farm stood on its whole ground at once. */
TEST(wc3_building_ground, one_made_in_the_game_comes) {
    bgt_begin(1000);
    edict_t *hall = unit_place(0, BGT_HALL, &MAKE(vec2_t, 0, 0), 270);
    T_EQ(hall->s.splat >> 16, BGT_SIZE);
    T_EQ(bgt_ground(hall), BGT_COMES);
    unit_birth(hall); /* also as a site, which had none */
    T_EQ(bgt_ground(hall), BGT_COMES);
    level.time = 1900;
    T_EQ(bgt_ground(hall), BGT_COMES);
    level.time = 2000;
    T_EQ(bgt_ground(hall), BGT_THERE);
    unit_stand(hall);
    T_EQ(bgt_ground(hall), BGT_THERE);
    bgt_end();
}

/* The map's own are made before the clock starts. */
TEST(wc3_building_ground, one_of_the_maps_start_is_there_at_once) {
    bgt_begin(0);
    edict_t *hall = unit_place(0, BGT_HALL, &MAKE(vec2_t, 0, 0), 270);
    level.time += FRAMETIME;
    T_EQ(bgt_ground(hall), BGT_THERE);
    bgt_end();
}

/* Its model's crater comes with the death (#2975). */
TEST(wc3_building_ground, a_dead_one_has_none) {
    bgt_begin(1000);
    edict_t *hall = unit_place(0, BGT_HALL, &MAKE(vec2_t, 0, 0), 270);
    T_EQ(bgt_ground(hall), BGT_COMES);
    G_SetHealth(hall, 0);
    T_EQ(bgt_ground(hall), BGT_NONE);
    level.time = 5000;
    T_EQ(bgt_ground(hall), BGT_NONE);
    bgt_end();
}

TEST(wc3_building_ground, only_buildings_have_one) {
    bgt_begin(1000);
    edict_t *foot = unit_place(0, BGT_FOOT, &MAKE(vec2_t, 0, 0), 270);
    T_EQ(foot->s.splat >> 16, BGT_SIZE);
    T_EQ(bgt_ground(foot), BGT_NONE);
    bgt_end();
}

#endif
