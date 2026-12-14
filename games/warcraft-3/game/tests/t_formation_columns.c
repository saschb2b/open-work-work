/* t_formation_columns.c — a group of several formation ranks takes as many columns as its widest rank wants, as
 * 1.29.2 does (issue #855, docs/games/warcraft-3/formation-ranks.md, tools/parity/probes/formation-columns.j).
 *
 * Measured in 1.29.2 on a flat map, a player's selection right-clicked 2500 east: each rank wants one row for up to
 * four units and otherwise the fewest columns that fit it in two rows, at most four (5 or 6: three, 7 and up: four);
 * the group takes its widest rank's columns and each rank stands rows of its own width, a short row on the full row's
 * outer places. 5 Footmen and 5 Riflemen stood three columns, rows of 3, 2, 3 and 2; 5 Footmen and 4 Riflemen four,
 * the Footmen in rows of 3 and 2 across the Riflemen's four. Open Work Work took ceil(sqrt(n)) columns and one more
 * while the rows outnumbered them, so 5 Footmen and 5 Riflemen stood four columns (4, 1, 4, 1) and 3 Footmen and 4
 * Riflemen three (3, 3, 1).
 *
 * Covered through move_selectlocation (the right-click) and S_MoveScriptGroupOrder (GroupPointOrder).
 */
#ifdef BZ_TESTS
#include <string.h>
#include "t_utils.h"
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void unit_stand(edict_t *self);

#define FC_CLICK_X 1000.0f // world units; the click, 2500 east of the column the group starts in
#define FC_SLOT_TOLERANCE 1.0f // world units; a slot is the grid's point
#define FC_MAX 12 // units; the largest scene, 1.29.2's group order cap
#define FC_CELLS 128 // pathmap cells a side; 4096 world units, room for the grid

typedef struct {
    int32_t rank; // UnitData formation of the unit standing here
    float along, across; // world units from the click, along the travel and across it
} fcSlot_t;

static UnitData_t fc_data[FC_MAX];
static uint8_t fc_cells[FC_CELLS * FC_CELLS];

/* An empty world and a client of player 0; answers the client's edict. */
static edict_t *fc_reset(void) {
    reset_entities();
    setup_test_world();
    memset(fc_cells, 0, sizeof(fc_cells));
    CM_SetupTestPathmap(FC_CELLS, FC_CELLS, fc_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-FC_CELLS * 16.0f, -FC_CELLS * 16.0f},
                                          .max = {FC_CELLS * 16.0f, FC_CELLS * 16.0f}));
    gi.ClearWorld();
    edict_t *clent = alloc_test_unit(0, 0.0f, 0.0f);
    clent->client = &game.clients[0];
    clent->client->menu.order_queued = false;
    return clent;
}

/* Unit k of the scene: rank and collision of its own, in a column along the travel from x -1500 back, so the group's
 * centre lies on the x axis and the travel is +x; rank-0 units come last to prove the sort. */
static edict_t *fc_unit(edict_t *clent, uint32_t k, int32_t rank, float collision) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), -1500.0f - 72.0f * (float)k, 0.0f);
    fc_data[k] = *ent->data.UnitData;
    fc_data[k].formationRank = rank;
    ent->data.UnitData = &fc_data[k];
    ent->collision = collision;
    ent->unitinfo.MoveSpeed = 270.0f;
    ent->selected = 1 << clent->client->ps.number;
    ent->stand = unit_stand;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

/* Each unit's target is one of the scene's slots for its rank, each slot taken once. */
static void fc_expect(edict_t *const *units, uint32_t n, fcSlot_t const *slots) {
    bool used[FC_MAX] = { false };
    FOR_LOOP(i, n) {
        bool found = false;
        T_NOT_NULL(units[i]->goalentity);
        if (!units[i]->goalentity) continue;
        FOR_LOOP(s, n) {
            vec2_t const want = { FC_CLICK_X + slots[s].along, slots[s].across };
            if (used[s] || slots[s].rank != units[i]->data.UnitData->formationRank ||
                Vector2_distance(&units[i]->goalentity->s.origin2, &want) > FC_SLOT_TOLERANCE) continue;
            used[s] = found = true;
            break;
        }
        if (!found) fprintf(stderr, "t_formation_columns: rank %d unit at (%.1f, %.1f) is on no slot\n",
            (int)units[i]->data.UnitData->formationRank, units[i]->goalentity->s.origin2.x - FC_CLICK_X,
            units[i]->goalentity->s.origin2.y);
        T_ASSERT(found);
    }
}

/* A scene: counts[r] units of rank ranks[r] (collision cols[r]), ranked from the back of the column, ordered by the
 * player's right-click and by GroupPointOrder, both onto the same slots. */
static void fc_scene(uint32_t const *counts, int32_t const *ranks, float const *coll, uint32_t kinds,
                     fcSlot_t const *slots) {
    vec2_t const click = { FC_CLICK_X, 0.0f };
    FOR_LOOP(path, 2) {
        edict_t *units[FC_MAX];
        edict_t *clent = fc_reset();
        uint32_t n = 0;
        for (int32_t r = (int32_t)kinds - 1; r >= 0; r--)
            FOR_LOOP(i, counts[r]) units[n] = fc_unit(clent, n, ranks[r], coll[r]), n++;
        if (path == 0)
            T_ASSERT(move_selectlocation(clent, &click));
        else
            T_ASSERT(S_MoveScriptGroupOrder(units, n, G_StringOrderId("move"), &click));
        fc_expect(units, n, slots);
    }
}

#define FC_F 0 // UnitData formation; Footman, melee
#define FC_R 2 // Rifleman, ranged

/* A row of n slots of one rank at along, its outer units half out from the centre line: the Riflemen's rows reach
 * 192 or 288 at their 192 apart, and the Footmen's outer units stand their own 31 inside the same edge (#856). */
static uint32_t fc_row(fcSlot_t *slots, uint32_t at, int32_t rank, float along, uint32_t n, float half) {
    FOR_LOOP(c, n)
        slots[at + c] = (fcSlot_t){ rank, along, n > 1 ? half * (2.0f * (float)c / (float)(n - 1) - 1.0f) : 0.0f };
    return at + n;
}

/* 5 Footmen and 5 Riflemen: three columns, rows of 3, 2, 3 and 2 (#855); 1.29.2: 205, 64, -113 and -259 along. */
TEST(wc3_formation_columns, five_footmen_and_five_riflemen_stand_three_columns) {
    uint32_t const counts[] = { 5, 5 };
    int32_t const ranks[] = { FC_F, FC_R };
    float const coll[] = { 31.0f, 32.0f };
    fcSlot_t slots[10];
    uint32_t n = fc_row(slots, 0, FC_F, 216.2f, 3, 193.0f);
    n = fc_row(slots, n, FC_F, 74.2f, 2, 193.0f);
    n = fc_row(slots, n, FC_R, -101.8f, 3, 192.0f);
    fc_row(slots, n, FC_R, -245.8f, 2, 192.0f);
    fc_scene(counts, ranks, coll, 2, slots);
}

/* 5 Footmen and 6 Riflemen: three columns, rows of 3, 2, 3 and 3; 1.29.2: 226, 85, -91 and -234 along. */
TEST(wc3_formation_columns, five_footmen_and_six_riflemen_stand_three_columns) {
    uint32_t const counts[] = { 5, 6 };
    int32_t const ranks[] = { FC_F, FC_R };
    float const coll[] = { 31.0f, 32.0f };
    fcSlot_t slots[11];
    uint32_t n = fc_row(slots, 0, FC_F, 238.55f, 3, 193.0f);
    n = fc_row(slots, n, FC_F, 96.55f, 2, 193.0f);
    n = fc_row(slots, n, FC_R, -79.45f, 3, 192.0f);
    fc_row(slots, n, FC_R, -223.45f, 3, 192.0f);
    fc_scene(counts, ranks, coll, 2, slots);
}

/* 5 Footmen and 4 Riflemen: four columns for the Riflemen's row, the Footmen in rows of three and two of their own
 * across it; 1.29.2: 162, 20 and -157 along, the Footmen at -298, -9 and 280 across. */
TEST(wc3_formation_columns, four_riflemen_widen_five_footmen) {
    uint32_t const counts[] = { 5, 4 };
    int32_t const ranks[] = { FC_F, FC_R };
    float const coll[] = { 31.0f, 32.0f };
    fcSlot_t slots[9];
    uint32_t n = fc_row(slots, 0, FC_F, 172.89f, 3, 289.0f);
    n = fc_row(slots, n, FC_F, 30.89f, 2, 289.0f);
    fc_row(slots, n, FC_R, -145.11f, 4, 288.0f);
    fc_scene(counts, ranks, coll, 2, slots);
}

/* 3 Footmen and 4 Riflemen: four columns, one row each, the Footmen on the outer places and the centre; 1.29.2: 87
 * and -88 along. */
TEST(wc3_formation_columns, three_footmen_and_four_riflemen_stand_one_row_each) {
    uint32_t const counts[] = { 3, 4 };
    int32_t const ranks[] = { FC_F, FC_R };
    float const coll[] = { 31.0f, 32.0f };
    fcSlot_t slots[7];
    fc_row(slots, fc_row(slots, 0, FC_F, 100.57f, 3, 289.0f), FC_R, -75.43f, 4, 288.0f);
    fc_scene(counts, ranks, coll, 2, slots);
}
#endif
