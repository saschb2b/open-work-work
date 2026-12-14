/* t_formation_ranks.c — a group move stands each formation rank in rows of its own, melee in front and ranged behind,
 * as 1.29.2 does (issue #793, docs/games/warcraft-3/formation-ranks.md, tools/parity/probes/formation-rank.j).
 *
 * Measured in 1.29.2 on a flat map, a player's selection right-clicked 2500 east: UnitData.slk `formation` sorts the
 * ranks front to back (Footman 0, Rifleman 2, Peasant 4) and each rank starts a row of its own; rows of one rank stand
 * 2c + 80 apart for that rank's c, the next rank 176 behind; the group takes more columns than ceil(sqrt(n)) while
 * its rows outnumber them; a short row stands on the full row's places; the slots' mean is the click. Open Work Work
 * filled the rows in rank order, three columns for 4 Footmen and 4 Riflemen, so a Rifleman stood beside the fourth
 * Footman, and 9 Footmen and 3 Riflemen put a Rifleman beside the ninth Footman.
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

#define FR_CLICK_X 1000.0f // world units; the click, 2500 east of the column the group starts in
#define FR_SLOT_TOLERANCE 1.0f // world units; a slot is the grid's point
#define FR_MAX 12 // units; the largest scene, 1.29.2's group order cap
#define FR_CELLS 128 // pathmap cells a side; 4096 world units, room for the grid

typedef struct {
    int32_t rank; // UnitData formation of the unit standing here
    float along, across; // world units from the click, along the travel and across it
} frSlot_t;

static UnitData_t fr_data[FR_MAX];
static uint8_t fr_cells[FR_CELLS * FR_CELLS];

/* An empty world and a client of player 0; answers the client's edict. */
static edict_t *fr_reset(void) {
    reset_entities();
    setup_test_world();
    memset(fr_cells, 0, sizeof(fr_cells));
    CM_SetupTestPathmap(FR_CELLS, FR_CELLS, fr_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-FR_CELLS * 16.0f, -FR_CELLS * 16.0f},
                                          .max = {FR_CELLS * 16.0f, FR_CELLS * 16.0f}));
    gi.ClearWorld();
    edict_t *clent = alloc_test_unit(0, 0.0f, 0.0f);
    clent->client = &game.clients[0];
    clent->client->menu.order_queued = false;
    return clent;
}

/* Unit k of the scene: rank and collision of its own, in a column along the travel from x -1500 back, so the group's
 * centre lies on the x axis and the travel is +x; rank-0 units come last to prove the sort. */
static edict_t *fr_unit(edict_t *clent, uint32_t k, int32_t rank, float collision) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), -1500.0f - 72.0f * (float)k, 0.0f);
    fr_data[k] = *ent->data.UnitData;
    fr_data[k].formationRank = rank;
    ent->data.UnitData = &fr_data[k];
    ent->collision = collision;
    ent->unitinfo.MoveSpeed = 270.0f;
    ent->selected = 1 << clent->client->ps.number;
    ent->stand = unit_stand;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

/* Each unit's target is one of the scene's slots for its rank, each slot taken once. */
static void fr_expect(edict_t *const *units, uint32_t n, frSlot_t const *slots) {
    bool used[FR_MAX] = { false };
    FOR_LOOP(i, n) {
        bool found = false;
        T_NOT_NULL(units[i]->goalentity);
        if (!units[i]->goalentity) continue;
        FOR_LOOP(s, n) {
            vec2_t const want = { FR_CLICK_X + slots[s].along, slots[s].across };
            if (used[s] || slots[s].rank != units[i]->data.UnitData->formationRank ||
                Vector2_distance(&units[i]->goalentity->s.origin2, &want) > FR_SLOT_TOLERANCE) continue;
            used[s] = found = true;
            break;
        }
        if (!found) fprintf(stderr, "t_formation_ranks: rank %d unit at (%.1f, %.1f) is on no slot\n",
            (int)units[i]->data.UnitData->formationRank, units[i]->goalentity->s.origin2.x - FR_CLICK_X,
            units[i]->goalentity->s.origin2.y);
        T_ASSERT(found);
    }
}

/* A scene: counts[r] units of rank ranks[r] (collision cols[r]), ranked from the back of the column, ordered by the
 * player's right-click and by GroupPointOrder, both onto the same slots. */
static void fr_scene(uint32_t const *counts, int32_t const *ranks, float const *coll, uint32_t kinds,
                     frSlot_t const *slots) {
    vec2_t const click = { FR_CLICK_X, 0.0f };
    FOR_LOOP(path, 2) {
        edict_t *units[FR_MAX];
        edict_t *clent = fr_reset();
        uint32_t n = 0;
        for (int32_t r = (int32_t)kinds - 1; r >= 0; r--)
            FOR_LOOP(i, counts[r]) units[n] = fr_unit(clent, n, ranks[r], coll[r]), n++;
        if (path == 0)
            T_ASSERT(move_selectlocation(clent, &click));
        else
            T_ASSERT(S_MoveScriptGroupOrder(units, n, G_StringOrderId("move"), &click));
        fr_expect(units, n, slots);
    }
}

#define FR_F 0 // UnitData formation; Footman, melee
#define FR_R 2 // Rifleman, ranged
#define FR_P 4 // Peasant, worker

/* 8 Footmen and 4 Riflemen (c 32): four columns, the Riflemen 192 apart and the Footmen out to the same edge, 289
 * (#856), two Footman rows 142 apart (their own c 31), the Riflemen 176 behind; 1.29.2 stopped them at 142, 0 and -176
 * along, 288 and 287 out. */
TEST(wc3_formation_ranks, eight_footmen_stand_two_rows_before_four_riflemen) {
    uint32_t const counts[] = { 8, 4 };
    int32_t const ranks[] = { FR_F, FR_R };
    float const coll[] = { 31.0f, 32.0f };
    frSlot_t slots[12];
    FOR_LOOP(c, 4) {
        float const across = -288.0f + 192.0f * (float)c, footman = across * 289.0f / 288.0f;
        slots[c] = (frSlot_t){ FR_F, 153.33f, footman };
        slots[4 + c] = (frSlot_t){ FR_F, 11.33f, footman };
        slots[8 + c] = (frSlot_t){ FR_R, -164.67f, across };
    }
    fr_scene(counts, ranks, coll, 2, slots);
}

/* 9 Footmen and 3 Riflemen: the ninth Footman alone in the middle of a row of its own, the Riflemen behind it as wide
 * as the Footmen's rows of four, 188 apart (their own c 31): 282 out and 281 (#856); 1.29.2: 175, 35, -110 and -288
 * along, the Footmen 281 out and the Riflemen 280. */
TEST(wc3_formation_ranks, a_ninth_footman_keeps_its_own_row) {
    uint32_t const counts[] = { 9, 3 };
    int32_t const ranks[] = { FR_F, FR_R };
    float const coll[] = { 31.0f, 32.0f };
    frSlot_t slots[12];
    FOR_LOOP(c, 4) {
        float const across = -282.0f + 188.0f * (float)c;
        slots[c] = (frSlot_t){ FR_F, 186.0f, across };
        slots[4 + c] = (frSlot_t){ FR_F, 44.0f, across };
    }
    slots[8] = (frSlot_t){ FR_F, -98.0f, 0.0f };
    FOR_LOOP(c, 3) slots[9 + c] = (frSlot_t){ FR_R, -274.0f, -281.0f + 281.0f * (float)c };
    fr_scene(counts, ranks, coll, 2, slots);
}

/* 4 Footmen and 4 Riflemen: three columns would make four rows (3, 1, 3, 1), so the group takes four, a row of each;
 * 1.29.2: 78 and -99 along, four across 191 apart. */
TEST(wc3_formation_ranks, four_footmen_and_four_riflemen_stand_two_rows_of_four) {
    uint32_t const counts[] = { 4, 4 };
    int32_t const ranks[] = { FR_F, FR_R };
    float const coll[] = { 31.0f, 32.0f };
    frSlot_t slots[8];
    FOR_LOOP(c, 4) {
        float const across = -288.0f + 192.0f * (float)c;
        slots[c] = (frSlot_t){ FR_F, 88.0f, across * 289.0f / 288.0f };
        slots[4 + c] = (frSlot_t){ FR_R, -88.0f, across };
    }
    fr_scene(counts, ranks, coll, 2, slots);
}

/* 1 Footman and 7 Riflemen: four columns, as three would make four rows; the Riflemen in a row of four and one of
 * three on its outer places and centre; 1.29.2: 194, 22 and -122 along. */
TEST(wc3_formation_ranks, seven_riflemen_widen_the_grid_behind_one_footman) {
    uint32_t const counts[] = { 1, 7 };
    int32_t const ranks[] = { FR_F, FR_R };
    float const coll[] = { 31.0f, 32.0f };
    frSlot_t slots[8] = { { FR_F, 208.0f, 0.0f } };
    FOR_LOOP(c, 4) slots[1 + c] = (frSlot_t){ FR_R, 32.0f, -288.0f + 192.0f * (float)c };
    FOR_LOOP(c, 3) slots[5 + c] = (frSlot_t){ FR_R, -112.0f, -288.0f + 288.0f * (float)c };
    fr_scene(counts, ranks, coll, 2, slots);
}

/* 2 Tauren (c 48) and 5 Headhunters (c 32): the Headhunters' two rows stand 144 apart, their own 2c + 80, not the
 * Tauren's 176, and 176 behind the Tauren; 1.29.2: 156, -23 and -164 along. Only the rows are checked here; the widths
 * of such ranks are t_formation_widths.c's. */
TEST(wc3_formation_ranks, each_rank_keeps_its_own_row_depth) {
    vec2_t const click = { FR_CLICK_X, 0.0f };
    float const rows[] = { 166.86f, -9.14f, -153.14f };
    edict_t *units[7];
    FOR_LOOP(path, 2) {
        edict_t *clent = fr_reset();
        FOR_LOOP(i, 7) units[i] = fr_unit(clent, i, i < 5 ? FR_R : FR_F, i < 5 ? 32.0f : 48.0f);
        if (path == 0)
            T_ASSERT(move_selectlocation(clent, &click));
        else
            T_ASSERT(S_MoveScriptGroupOrder(units, 7, G_StringOrderId("move"), &click));
        FOR_LOOP(i, 7) {
            float const along = units[i]->goalentity ? units[i]->goalentity->s.origin2.x - FR_CLICK_X : 1e9f;
            bool const tauren = i >= 5;
            T_ASSERT(tauren ? fabsf(along - rows[0]) <= FR_SLOT_TOLERANCE :
                     fabsf(along - rows[1]) <= FR_SLOT_TOLERANCE || fabsf(along - rows[2]) <= FR_SLOT_TOLERANCE);
        }
    }
}

/* 4 Footmen, 4 Riflemen and 2 Peasants: three ranks, each 176 behind the last, the Peasants on the outer places;
 * 1.29.2: 127, -48 and -223 along. */
TEST(wc3_formation_ranks, three_ranks_stand_front_to_back) {
    uint32_t const counts[] = { 4, 4, 2 };
    int32_t const ranks[] = { FR_F, FR_R, FR_P };
    float const coll[] = { 31.0f, 32.0f, 16.0f };
    frSlot_t slots[10];
    FOR_LOOP(c, 4) {
        float const across = -288.0f + 192.0f * (float)c;
        slots[c] = (frSlot_t){ FR_F, 140.8f, across * 289.0f / 288.0f };
        slots[4 + c] = (frSlot_t){ FR_R, -35.2f, across };
    }
    slots[8] = (frSlot_t){ FR_P, -211.2f, -304.0f }; /* the Riflemen's edge, 320, less the Peasant's 16 (#856) */
    slots[9] = (frSlot_t){ FR_P, -211.2f, 304.0f };
    fr_scene(counts, ranks, coll, 3, slots);
}

/* 2 Footmen and 6 Riflemen: the Footmen alone on the outer places of the front row, the slots' mean on the click;
 * 1.29.2: 172, -1 and -145 along. */
TEST(wc3_formation_ranks, two_footmen_lead_six_riflemen) {
    uint32_t const counts[] = { 2, 6 };
    int32_t const ranks[] = { FR_F, FR_R };
    float const coll[] = { 31.0f, 32.0f };
    frSlot_t slots[8] = { { FR_F, 186.0f, -193.0f }, { FR_F, 186.0f, 193.0f } }; /* the Riflemen's edge, 224 (#856) */
    FOR_LOOP(c, 3) {
        slots[2 + c] = (frSlot_t){ FR_R, 10.0f, -192.0f + 192.0f * (float)c };
        slots[5 + c] = (frSlot_t){ FR_R, -134.0f, -192.0f + 192.0f * (float)c };
    }
    fr_scene(counts, ranks, coll, 2, slots);
}

/* 2 Footmen and 2 Riflemen: two columns, one row each, 176 apart; 1.29.2: 73 and -101 along. */
TEST(wc3_formation_ranks, two_and_two_stand_in_two_ranks) {
    uint32_t const counts[] = { 2, 2 };
    int32_t const ranks[] = { FR_F, FR_R };
    float const coll[] = { 31.0f, 32.0f };
    frSlot_t const slots[4] = { { FR_F, 88.0f, -97.0f }, { FR_F, 88.0f, 97.0f }, /* the Riflemen's edge, 128 */
                                { FR_R, -88.0f, -96.0f }, { FR_R, -88.0f, 96.0f } };
    fr_scene(counts, ranks, coll, 2, slots);
}
#endif
