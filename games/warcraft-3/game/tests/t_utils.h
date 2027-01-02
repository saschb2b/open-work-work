#ifndef t_utils_h
#define t_utils_h
#ifdef BZ_TESTS

/* The shared helpers of the in-engine tests (t_utils.c, t_slk.c) and the world test hooks they drive. The test
 * library compiles in shards (docs/build-and-renderer-platforms.md#parallel-unity-shards), so a t_*.c sees only what
 * it includes: one that uses a helper below includes this header instead of declaring the helper again. */

#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "../hud/hud_local.h"
#include "../hud/hud_parts.h"
#include "jass/jass.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
edict_t *make_hero(uint32_t class_id, float hp, float mana, float x, float y);

static inline uint32_t unit_team_color(edict_t const *unit) {
    uint32_t const encoded = unit
        ? (unit->s.effect_flags & EFX_TEAM_COLOR_MASK) >> EFX_TEAM_COLOR_SHIFT : 0;
    return encoded ? encoded - 1u : 0;
}

void reset_entities(void);
void reset_test_state(void);
void setup_test_pathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void setup_test_world(void);
bool start_test_computer(uint32_t player);
void test_first_farm(vec2_t mine, vec2_t block, vec2_t want);
void test_build_buffer(uint32_t id, uint32_t order, vec2_t const want[2]);
/* Farm orders after a fixed prefix of completed buildings, optionally at a shifted spot. */
typedef struct {
    uint32_t placed, count;
    vec2_t const *spot;
} testFarms_t;
void test_farm_orders(vec2_t const *sites, testFarms_t run);
void test_only_farm(vec2_t const *sites, vec2_t want);
void test_twelve_trees(float const spots[12][2], uint32_t const *want);
/* One town stand and the time in milliseconds until workers join its wood pass. */
typedef struct {
    float const (*spots)[2];
    uint32_t count, delay;
    bool early;
    vec2_t const *mine;
} testWood_t;
void test_wood_passes(testWood_t layout, vec2_t shift, uint32_t const *want);
void test_placed_trees(float const spots[12][2], uint32_t const *want);
void test_tree_refill(vec2_t offset, bool delayed, uint32_t const *want);
/* A stand whose trees `dead` (bit per spot) are gone by the second wood pass, the spots from `stand` on new then. */
typedef struct {
    float const (*spots)[2];
    uint32_t stand, count, dead;
} testRefill_t;
void test_tree_refills(testRefill_t run, uint32_t const *first, uint32_t const *second);
void test_tree_orders(float const spots[8][2], uint32_t const *want, uint32_t count);
void test_train_passes(cstring_t script, uint32_t begin, uint32_t second, uint32_t third);
bool run_test_jass(cstring_t src);
bool run_test_jass_error(cstring_t src, cstring_t expected);
bool run_test_jass_reforged(cstring_t src);
void test_sound_event(edict_t *ent, uint32_t request, uint32_t event);
/* What the code between the two says on stderr, at most 1023 bytes, valid until the next pair. The lines of an assertion
 * that fails in between go there too. False: nothing is caught, and the end gives "". */
bool test_log_begin(void);
cstring_t test_log_end(void);
/* t_building.c: Repair's AbilityData rows in, and the old ones back */
slkTestData_t *building_install_repair_data(slkTestData_t **rows_out);
void building_restore_repair_data(slkTestData_t *old, slkTestData_t *rows);
edict_t *make_combat_unit(uint32_t class_id, float hp, float x, float y); /* t_combat.c: a standing unit that attacks */
/* t_dead_unit_lifecycle.c: registers a model of nothing but these sequences, for a test of what they play */
typedef struct {
    cstring_t name;
    uint32_t start, end;
    bool once; /* plays a single time, as an attack does; a stand loops */
    float rarity; /* a step up halves the chance among the numbered variants */
} testSeq_t;
uint32_t test_register_model(cstring_t unique_name, testSeq_t const *seqs, uint32_t count);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *data);
void CM_SetupTestPathmap(uint32_t width, uint32_t height, uint8_t const *cells); /* server/sv_routing.c */
void CM_SetupTestWorldBounds(box2_t const *bounds);                              /* common/world_w3.c */
/* The world's file readers the map tests drive one by one (games/warcraft-3/common/world_w3.c). */
bool CM_ReadInfoInto(handle_t archive, mapInfo_t *info, bool setup_only);
void CM_ReadInfo(handle_t archive);
void CM_ReadUnits(handle_t archive);
void CM_ReadDoodads(handle_t archive);
void CM_ReadUnitDoodads(handle_t archive);
void CM_FreeDoodadPlacementData(doodad_t *doodad);
void CM_W3FreeDoodadPlacement(doodad_t *doodad);

#endif /* BZ_TESTS */
#endif /* t_utils_h */
