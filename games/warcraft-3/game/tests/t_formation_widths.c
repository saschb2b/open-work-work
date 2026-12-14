/* t_formation_widths.c — the ranks of a group whose collisions differ stand rows as wide as 1.29.2's (issue #856,
 * docs/games/warcraft-3/formation-ranks.md, tools/parity/probes/formation-widths.j).
 *
 * Measured in 1.29.2 on a flat map, a player's selection right-clicked 2500 east: no row reaches farther than 320 from
 * the group's centre line, units' own radius included, so Tauren (collision 48, 256 apart) stand at most three to a
 * row, even ten of them alone, where Headhunters (32, 192 apart) stand four. The group is as wide as its widest rank's
 * rows, and every row spreads so its outer units stand their own collision inside that edge: Headhunters behind three
 * Tauren stand 272 out, Peasants 288, Tauren behind four Headhunters 272. Open Work Work spaced every row at the
 * group's largest collision, so 4 Tauren and 4 Headhunters stood two rows of four 256 apart.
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

#define FW_CLICK_X 1000.0f // world units; the click, 2500 east of the column the group starts in
#define FW_SLOT_TOLERANCE 1.0f // world units; a slot is the grid's point
#define FW_MAX 12 // units; the largest scene, 1.29.2's group order cap
#define FW_CELLS 128 // pathmap cells a side; 4096 world units, room for the grid

typedef struct {
    int32_t rank; // UnitData formation of the unit standing here
    float along, across; // world units from the click, along the travel and across it
} fwSlot_t;

static UnitData_t fw_data[FW_MAX];
static uint8_t fw_cells[FW_CELLS * FW_CELLS];

/* An empty world and a client of player 0; answers the client's edict. */
static edict_t *fw_reset(void) {
    reset_entities();
    setup_test_world();
    memset(fw_cells, 0, sizeof(fw_cells));
    CM_SetupTestPathmap(FW_CELLS, FW_CELLS, fw_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-FW_CELLS * 16.0f, -FW_CELLS * 16.0f},
                                          .max = {FW_CELLS * 16.0f, FW_CELLS * 16.0f}));
    gi.ClearWorld();
    edict_t *clent = alloc_test_unit(0, 0.0f, 0.0f);
    clent->client = &game.clients[0];
    clent->client->menu.order_queued = false;
    return clent;
}

/* Unit k of the scene: rank and collision of its own, in a column along the travel from x -1500 back, so the group's
 * centre lies on the x axis and the travel is +x; rank-0 units come last to prove the sort. */
static edict_t *fw_unit(edict_t *clent, uint32_t k, int32_t rank, float collision) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), -1500.0f - 72.0f * (float)k, 0.0f);
    fw_data[k] = *ent->data.UnitData;
    fw_data[k].formationRank = rank;
    ent->data.UnitData = &fw_data[k];
    ent->collision = collision;
    ent->unitinfo.MoveSpeed = 270.0f;
    ent->selected = 1 << clent->client->ps.number;
    ent->stand = unit_stand;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

/* Each unit's target is one of the scene's slots for its rank, each slot taken once. */
static void fw_expect(edict_t *const *units, uint32_t n, fwSlot_t const *slots) {
    bool used[FW_MAX] = { false };
    FOR_LOOP(i, n) {
        bool found = false;
        T_NOT_NULL(units[i]->goalentity);
        if (!units[i]->goalentity) continue;
        FOR_LOOP(s, n) {
            vec2_t const want = { FW_CLICK_X + slots[s].along, slots[s].across };
            if (used[s] || slots[s].rank != units[i]->data.UnitData->formationRank ||
                Vector2_distance(&units[i]->goalentity->s.origin2, &want) > FW_SLOT_TOLERANCE) continue;
            used[s] = found = true;
            break;
        }
        if (!found) fprintf(stderr, "t_formation_widths: rank %d unit at (%.1f, %.1f) is on no slot\n",
            (int)units[i]->data.UnitData->formationRank, units[i]->goalentity->s.origin2.x - FW_CLICK_X,
            units[i]->goalentity->s.origin2.y);
        T_ASSERT(found);
    }
}

/* A scene: counts[r] units of rank ranks[r] (collision cols[r]), ranked from the back of the column, ordered by the
 * player's right-click and by GroupPointOrder, both onto the same slots. */
static void fw_scene(uint32_t const *counts, int32_t const *ranks, float const *coll, uint32_t kinds,
                     fwSlot_t const *slots) {
    vec2_t const click = { FW_CLICK_X, 0.0f };
    FOR_LOOP(path, 2) {
        edict_t *units[FW_MAX];
        edict_t *clent = fw_reset();
        uint32_t n = 0;
        for (int32_t r = (int32_t)kinds - 1; r >= 0; r--)
            FOR_LOOP(i, counts[r]) units[n] = fw_unit(clent, n, ranks[r], coll[r]), n++;
        if (path == 0)
            T_ASSERT(move_selectlocation(clent, &click));
        else
            T_ASSERT(S_MoveScriptGroupOrder(units, n, G_StringOrderId("move"), &click));
        fw_expect(units, n, slots);
    }
}

#define FW_T 0 // UnitData formation; Tauren, melee, collision 48
#define FW_H 2 // Headhunter, ranged, collision 32
#define FW_P 4 // Peasant, worker, collision 16

/* A row of n slots of one rank at along, its outer units half out from the centre line. */
static uint32_t fw_row(fwSlot_t *slots, uint32_t at, int32_t rank, float along, uint32_t n, float half) {
    FOR_LOOP(c, n)
        slots[at + c] = (fwSlot_t){ rank, along, n > 1 ? half * (2.0f * (float)c / (float)(n - 1) - 1.0f) : 0.0f };
    return at + n;
}

/* 4 Tauren and 4 Headhunters: three Tauren to a row 272 out and the fourth behind, the Headhunters four across 192
 * apart (#856); 1.29.2: 184, 12 and -165 along, the Tauren 271 out, the Headhunters 288. */
TEST(wc3_formation_widths, three_tauren_to_a_row_before_four_headhunters) {
    uint32_t const counts[] = { 4, 4 };
    int32_t const ranks[] = { FW_T, FW_H };
    float const coll[] = { 48.0f, 32.0f };
    fwSlot_t slots[8];
    uint32_t n = fw_row(slots, 0, FW_T, 198.0f, 3, 272.0f);
    n = fw_row(slots, n, FW_T, 22.0f, 1, 0.0f);
    fw_row(slots, n, FW_H, -154.0f, 4, 288.0f);
    fw_scene(counts, ranks, coll, 2, slots);
}

/* 3 Tauren and 3 Peasants: the Peasants 288 out behind Tauren 256 out; 1.29.2: 75 and -102 along, 256 and 287. */
TEST(wc3_formation_widths, peasants_reach_the_tauren_rows_edge) {
    uint32_t const counts[] = { 3, 3 };
    int32_t const ranks[] = { FW_T, FW_P };
    float const coll[] = { 48.0f, 16.0f };
    fwSlot_t slots[6];
    fw_row(slots, fw_row(slots, 0, FW_T, 88.0f, 3, 256.0f), FW_P, -88.0f, 3, 288.0f);
    fw_scene(counts, ranks, coll, 2, slots);
}

/* 2 Tauren and 2 Peasants: 128 and 160 out; 1.29.2: 129 and 160. */
TEST(wc3_formation_widths, two_peasants_stand_wider_than_two_tauren) {
    uint32_t const counts[] = { 2, 2 };
    int32_t const ranks[] = { FW_T, FW_P };
    float const coll[] = { 48.0f, 16.0f };
    fwSlot_t slots[4];
    fw_row(slots, fw_row(slots, 0, FW_T, 88.0f, 2, 128.0f), FW_P, -88.0f, 2, 160.0f);
    fw_scene(counts, ranks, coll, 2, slots);
}

/* 2 Tauren and 6 Headhunters: the Headhunters' rows of three set the width, 192 out, the Tauren 176; 1.29.2: 172, -1
 * and -144 along, the Tauren at -182 and 169. */
TEST(wc3_formation_widths, headhunter_rows_set_the_width_for_two_tauren) {
    uint32_t const counts[] = { 2, 6 };
    int32_t const ranks[] = { FW_T, FW_H };
    float const coll[] = { 48.0f, 32.0f };
    fwSlot_t slots[8];
    uint32_t n = fw_row(slots, 0, FW_T, 186.0f, 2, 176.0f);
    n = fw_row(slots, n, FW_H, 10.0f, 3, 192.0f);
    fw_row(slots, n, FW_H, -134.0f, 3, 192.0f);
    fw_scene(counts, ranks, coll, 2, slots);
}

/* 10 Tauren alone: rows of three, never four; 1.29.2: 198, 24, -151 and -328 along. */
TEST(wc3_formation_widths, ten_tauren_stand_three_to_a_row) {
    uint32_t const counts[] = { 10 };
    int32_t const ranks[] = { FW_T };
    float const coll[] = { 48.0f };
    fwSlot_t slots[10];
    uint32_t n = fw_row(slots, 0, FW_T, 211.2f, 3, 256.0f);
    n = fw_row(slots, n, FW_T, 35.2f, 3, 256.0f);
    n = fw_row(slots, n, FW_T, -140.8f, 3, 256.0f);
    fw_row(slots, n, FW_T, -316.8f, 1, 0.0f);
    fw_scene(counts, ranks, coll, 1, slots);
}
#endif
