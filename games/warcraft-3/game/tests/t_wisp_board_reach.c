#ifdef BZ_TESTS
/*
 * From where a Wisp ordered to harvest an Entangled Gold Mine boards it (#1680). 1.29.2 boards it once its pathing cell
 * (its place floored to 32) lies within 160 of the mine's centre on both axes: from (0, +170) at once, from (0, -170)
 * only after walking to -156, from (250, 0) at 187 (tools/parity/probes/wisp-board-range.j). Open Work Work boarded it
 * within 136 (Aenc's range 120 and the Wisp's collision 16) of the mine's 8x8 no-walk core, 264 from the centre on an
 * axis, so the probe's Wisp went in at once and its first gold came 0.9 s early.
 */
#include "t_utils.h"

#define WBR_MINE 16 // texels per side of PathTextures\16x16Goldmine.tga
#define WBR_CORE 4 // texels of the blue-only ring round its 8x8 no-walk centre
#define WBR_TICKS 200 // Wisp thinks a walk may take, 20 s of 100 ms frames; the longest here is 1 s
#define WBR_EPS 0.01f // world units

static char const wbr_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"Rng1\"\nC;X6;K\"targs1\"\n"
    "C;X1;Y2;K\"Agld\"\nC;X2;K\"Agld\"\nC;X3;K12500\nC;X4;K1\nC;X5;K0\nC;X6;K\"_\"\n"
    "C;X1;Y3;K\"Aegm\"\nC;X2;K\"Aegm\"\nC;X3;K10\nC;X4;K1\nC;X5;K0\nC;X6;K\"_\"\n"
    "C;X1;Y4;K\"Aenc\"\nC;X2;K\"Aenc\"\nC;X3;K5\nC;X4;K0\nC;X5;K120\nC;X6;K\"ground,player,invu,vuln\"\n"
    "E\n";

static UnitAbilities_t const wbr_mine_ab = { .abilList = "Aegm,Aenc" }, wbr_wisp_ab = { .abilList = "Awha" };
static UnitAbilities_t const wbr_parent_ab = { .abilList = "Agld" };
static UnitBalance_t const wbr_mine_balance = { .collision = 50.0f }; // egol's UnitBalance collision in 1.29.2

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *mine;
    pathTex_t *tex;
} wbrFix_t;

/* An Entangled Gold Mine at the origin with retail's footprint, on its parent Gold Mine, for client 0. */
static void wbr_begin(wbrFix_t *fix) {
    edict_t *parent;
    fix->rows = parse_slk_string(wbr_slk), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    reset_entities(); setup_test_world(); level.time = 0;
    fix->tex = calloc(1, sizeof(pathTex_t) + WBR_MINE * WBR_MINE * sizeof(color32_t));
    fix->tex->width = fix->tex->height = WBR_MINE;
    FOR_LOOP(i, WBR_MINE * WBR_MINE) {
        uint32_t const x = i % WBR_MINE, y = i / WBR_MINE;
        bool const core = x >= WBR_CORE && y >= WBR_CORE && x < WBR_MINE - WBR_CORE && y < WBR_MINE - WBR_CORE;
        fix->tex->map[i] = MAKE(color32_t, .r = 255, .b = core ? 255 : 0); // .b is the file's red (no-walk)
    }
    parent = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 0, 0);
    parent->data.UnitAbilities = &wbr_parent_ab, parent->resources = 12500;
    parent->health.value = parent->health.max_value = 9600.0f;
    fix->mine = alloc_test_unit(MAKEFOURCC('e','g','o','l'), 0, 0);
    fix->mine->data.UnitAbilities = &wbr_mine_ab, fix->mine->data.UnitBalance = &wbr_mine_balance;
    fix->mine->s.player = game.clients[0].ps.number, fix->mine->s.flags |= EF_BUILDING;
    fix->mine->pathtex = fix->tex, fix->mine->collision = 128.0f; // what M_LoadPathTex's footprint gives a mine
    fix->mine->health.value = fix->mine->health.max_value = 1000.0f;
    T_ASSERT(S_MineOverlayBind(fix->mine, parent));
}

static void wbr_end(wbrFix_t *fix) {
    fix->mine->pathtex = NULL;
    reset_entities();
    free(fix->tex);
    G_SetSLKRows("AbilityData", fix->old), free_slk_rows(fix->rows);
}

/* A Wisp of client 0 standing at (x, y). */
static edict_t *wbr_wisp(float x, float y) {
    edict_t *wisp = alloc_test_unit(MAKEFOURCC('e','w','s','p'), x, y);
    wisp->data.UnitAbilities = &wbr_wisp_ab, wisp->s.player = game.clients[0].ps.number, wisp->stand = unit_stand;
    wisp->collision = 16.0f, wisp->unitinfo.MoveSpeed = 270.0f, wisp->targtype = TARG_GROUND;
    wisp->health.value = wisp->health.max_value = 120;
    unit_stand(wisp);
    return wisp;
}

/* The Wisp thinks until it is in the mine: whether it went in. */
static bool wbr_walk_in(wbrFix_t *fix, edict_t *wisp) {
    for (int tick = 0; tick < WBR_TICKS && wisp->currentmove && !S_CargoTransportForUnit(wisp); tick++)
        wisp->currentmove->think(wisp);
    return S_CargoTransportForUnit(wisp) == fix->mine;
}

/* A Wisp made at (x, y) and ordered to harvest the mine: where it stood when it went in, or NAN when it never did. */
static vec2_t wbr_board(wbrFix_t *fix, float x, float y, bool *at_once) {
    edict_t *wisp = wbr_wisp(x, y);
    T_ASSERT(S_HarvestGather(wisp, fix->mine));
    *at_once = S_CargoTransportForUnit(wisp) == fix->mine;
    return wbr_walk_in(fix, wisp) ? wisp->s.origin2 : MAKE(vec2_t, NAN, NAN);
}

/* North of the mine at 170 its cell (160) is in reach: it boards on the order. South at -170 its cell (-192) is not:
 * it walks in and boards as its cell reaches -160. East at 250 it boards once its cell reaches 160, short of 192. */
TEST(wc3_wisp_board_reach, a_wisp_boards_an_entangled_mine_once_its_cell_is_within_reach) {
    wbrFix_t fix;
    bool at_once;
    vec2_t at;

    wbr_begin(&fix);
    at = wbr_board(&fix, 0.0f, 170.0f, &at_once);
    T_ASSERT(at_once);
    T_FEQ(at.y, 170.0f, WBR_EPS);
    at = wbr_board(&fix, 0.0f, -170.0f, &at_once);
    T_ASSERT(!at_once);
    T_ASSERT(at.y >= -160.0f && at.y < -128.0f);
    at = wbr_board(&fix, 250.0f, 0.0f, &at_once);
    T_ASSERT(!at_once);
    T_ASSERT(at.x >= 160.0f && at.x < 192.0f);
    at = wbr_board(&fix, -260.0f, -260.0f, &at_once);
    T_ASSERT(!at_once);
    T_ASSERT(at.x >= -160.0f && at.y >= -160.0f && (at.x < -128.0f || at.y < -128.0f));
    wbr_end(&fix);
}

/* A Wisp waits at a mine still being entangled, 12 off its core. As the mine is done, its footprint puts that Wisp at
 * its south-west corner, out of reach. It kept the waiting move there: it slid back in its stand pose and, once its
 * standing clip began again, had no movement record left, which ended the game (#2139). It walks in as if ordered. */
TEST(wc3_wisp_board_reach, a_waiting_wisp_the_finished_mine_puts_out_of_reach_walks_in) {
    wbrFix_t fix;

    wbr_begin(&fix);
    G_AddConstruction(fix.mine);
    edict_t *wisp = wbr_wisp(0.0f, 140.0f);
    wisp->svflags |= SVF_MONSTER, wisp->movetype = MOVETYPE_STEP;
    T_ASSERT(S_HarvestGather(wisp, fix.mine));
    wisp->currentmove->think(wisp);
    T_STREQ(wisp->currentmove->animation, "stand");
    T_NULL(S_CargoTransportForUnit(wisp));
    G_SetConstructionProgress(fix.mine, 1.0f);
    T_NULL(G_GetConstruction(fix.mine));
    T_ASSERT(wisp->s.origin2.y < -160.0f);
    wisp->currentmove->think(wisp);
    T_STREQ(wisp->currentmove->animation, "walk");
    T_NOT_NULL(wisp->movement);
    unit_setmove(wisp, wisp->currentmove); /* its clip begins again */
    T_ASSERT(wbr_walk_in(&fix, wisp));
    wbr_end(&fix);
}
#endif
