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
void reset_entities(void);
void reset_test_state(void);
void setup_test_pathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void setup_test_world(void);
void test_first_farm(vec2_t mine, vec2_t block, vec2_t want);
void test_twelve_trees(float const spots[12][2], uint32_t const *want);
void test_tree_orders(float const spots[8][2], uint32_t const *want, uint32_t count);
bool run_test_jass(cstring_t src);
bool run_test_jass_error(cstring_t src, cstring_t expected);
bool run_test_jass_reforged(cstring_t src);
void test_sound_event(edict_t *ent, uint32_t request, uint32_t event);
/* t_building.c: Repair's AbilityData rows in, and the old ones back */
slkTestData_t *building_install_repair_data(slkTestData_t **rows_out);
void building_restore_repair_data(slkTestData_t *old, slkTestData_t *rows);
edict_t *make_combat_unit(uint32_t class_id, float hp, float x, float y); /* t_combat.c: a standing unit that attacks */
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *data);
void CM_SetupTestPathmap(uint32_t width, uint32_t height, uint8_t const *cells); /* server/sv_routing.c */
void CM_SetupTestWorldBounds(box2_t const *bounds);                              /* common/world_w3.c */
/* The world's file readers the map tests drive one by one (common/world.c, games/warcraft-3/common/world_w3.c). */
bool CM_ReadInfoInto(handle_t archive, mapInfo_t *info, bool setup_only);
void CM_ReadInfo(handle_t archive);
void CM_ReadUnits(handle_t archive);
void CM_ReadUnitDoodads(handle_t archive);
void CM_FreeDoodadPlacementData(doodad_t *doodad);
void CM_W3FreeDoodadPlacement(doodad_t *doodad);

#endif /* BZ_TESTS */
#endif /* t_utils_h */
