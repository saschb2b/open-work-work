#ifdef BZ_TESTS
/* t_item_walk_size.c -- the walk of a pickup, a drop and a gift finds a way its carrier fits through (#3019). In 1.29.2
 * (tools/parity/probes/drop-item-point.j) a Paladin went round his neighbours as on a plain move. Ours looked for the
 * way of a point without a size: it led through a gap one cell wide, and the carrier stood before it. */
#include "t_utils.h"
#include "../skills/s_skills.h"

#define IWS_CELLS 64 // pathmap cells per side; 2048 world units, -1024 .. 1024
#define IWS_WALL 10 // cells; the wall's half length, its middle cell open
#define IWS_REACH 400.0f // world units; from the wall to the carrier on one side and to his goal on the other
#define IWS_FRAMES 60 // frames; 6 s, the way round the wall's end takes about 4 at 270 a second

typedef enum { IWS_PICKUP, IWS_DROP, IWS_GIVE, IWS_KINDS } iwsKind_t;

static void iws_wall(void) {
    static uint8_t cells[IWS_CELLS * IWS_CELLS];
    FOR_LOOP(i, IWS_CELLS * IWS_CELLS) {
        int const x = (int)(i % IWS_CELLS) - IWS_CELLS / 2, y = (int)(i / IWS_CELLS) - IWS_CELLS / 2;
        cells[i] = !x && y && abs(y) <= IWS_WALL ? CM_PATHING_UNWALKABLE : 0;
    }
    CM_SetupTestPathmap(IWS_CELLS, IWS_CELLS, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-IWS_CELLS * 16.0f, -IWS_CELLS * 16.0f}, .max = {IWS_CELLS * 16.0f, IWS_CELLS * 16.0f}));
    gi.ClearWorld();
}

static edict_t *iws_paladin(float x) {
    edict_t *unit = unit_create(0, MAKEFOURCC('H','p','a','l'), &MAKE(vec2_t, x, 16), 0);
    unit->collision = 32;
    unit->unitinfo.MoveSpeed = 270;
    return unit;
}

static edict_t *iws_item(float x) {
    edict_t *item = alloc_test_unit(MAKEFOURCC('s','p','r','o'), x, 16);
    SP_SpawnItem(item);
    return item;
}

static void iws_walk(iwsKind_t kind) {
    reset_entities();
    setup_test_world();
    iws_wall();
    level.time = 1000;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    level.started = level.scriptsStarted = true;
    edict_t *carrier = iws_paladin(-IWS_REACH), *other = kind == IWS_GIVE ? iws_paladin(IWS_REACH) : NULL;
    edict_t *item = iws_item(kind == IWS_PICKUP ? IWS_REACH : -IWS_REACH);
    if (kind != IWS_PICKUP) T_ASSERT(G_AddItemToSlot(carrier, item, 0));
    if (kind == IWS_PICKUP) T_ASSERT(G_OrderPickupItem(carrier, item));
    else if (kind == IWS_DROP) T_ASSERT(G_OrderDropItemAt(carrier, item, &MAKE(vec2_t, IWS_REACH, 16)));
    else T_ASSERT(G_OrderGiveItemTarget(carrier, item, other));
    bool done = false;
    float aside = 0;
    for (int frame = 0; frame < IWS_FRAMES && !done; frame++) {
        level.time += FRAMETIME;
        globals.RunFrame();
        aside = MAX(aside, fabsf(carrier->s.origin2.y - 16));
        done = kind == IWS_PICKUP ? G_InventoryItem(carrier, 0) == item : kind == IWS_DROP ? !G_InventoryItem(carrier, 0) :
            G_InventoryItem(other, 0) == item;
    }
    T_ASSERT(done);
    T_ASSERT(aside > IWS_WALL * 32.0f); /* past the wall's end */
    T_ASSERT(carrier->s.origin2.x > 32);
    if (kind == IWS_DROP) T_FEQ(item->s.origin2.x, IWS_REACH, 1.0f);
    reset_entities();
}

TEST(wc3_item_walk_size, a_pickup_goes_round_a_gap_too_narrow) { iws_walk(IWS_PICKUP); }
TEST(wc3_item_walk_size, a_drop_goes_round_a_gap_too_narrow) { iws_walk(IWS_DROP); }
TEST(wc3_item_walk_size, a_gift_goes_round_a_gap_too_narrow) { iws_walk(IWS_GIVE); }
#endif
