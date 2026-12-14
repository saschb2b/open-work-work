#ifdef BZ_TESTS
/* CM_BakeStaticObstacles runs once per created or removed structure; the summed-area tables behind the square
 * footprint tests are rebuilt when a query next needs them, not at every bake (#1268: DotA 6.83c's set-up creates and
 * removes 34 structures in one tick). What must hold: footprints baked back to back with no query between all block,
 * a square mover's test sees them, and a footprint hidden and baked away stops blocking while the others stay. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_pathmap(uint32_t width, uint32_t height, uint8_t const *cells);
bool CM_PointIsPathableForRadius(vec2_t const *location, float radius);

/* A static blocker: a destructable with a collision circle (t_destructable.c's), stamped as a square of cells. */
static edict_t *sob_blocker(float x, float y) {
    edict_t *ent = G_Spawn();
    ent->class_id = ent->s.class_id = MAKEFOURCC('B', '0', '0', 'X');
    G_BindEntityData(ent);
    ent->s.origin = (vec3_t){ x, y, 0.0f };
    ent->s.origin2 = MAKE(vec2_t, x, y);
    ent->targtype = TARG_DEBRIS;
    G_AddDestructable(ent);
    G_GetDestructable(ent)->pathing_active = true;
    ent->collision = 1.0f;
    return ent;
}

TEST(wc3_static_obstacle_bake, back_to_back_bakes_block_every_footprint_until_one_is_hidden) {
    uint8_t cells[16 * 16] = { 0 };
    vec2_t const a = { 4.0f, 4.0f }, b = { 12.0f, 12.0f }, open = { 8.0f, 8.0f };
    vec2_t const beside_a = { 6.0f, 4.0f }; /* free for a point, not for a mover 4 cells wide (collision 48) */
    edict_t *first;

    reset_entities();
    setup_test_world();
    setup_test_pathmap(16, 16, cells);
    T_ASSERT(CM_PointIsPathableForRadius(&a, 0.0f)); /* builds the tables before the bakes below */
    first = sob_blocker(a.x, a.y);
    CM_BakeStaticObstacles();
    sob_blocker(b.x, b.y);
    CM_BakeStaticObstacles();
    CM_BakeStaticObstacles();
    T_ASSERT(!CM_PointIsPathableForRadius(&a, 0.0f));
    T_ASSERT(!CM_PointIsPathableForRadius(&b, 0.0f));
    T_ASSERT(CM_PointIsPathableForRadius(&open, 0.0f));
    T_ASSERT(CM_PointIsPathableForRadius(&beside_a, 0.0f));
    T_ASSERT(!CM_PointIsPathableForRadius(&beside_a, 48.0f));

    first->s.renderfx |= RF_HIDDEN;
    CM_BakeStaticObstacles();
    T_ASSERT(CM_PointIsPathableForRadius(&a, 0.0f));
    T_ASSERT(CM_PointIsPathableForRadius(&beside_a, 48.0f));
    T_ASSERT(!CM_PointIsPathableForRadius(&b, 0.0f));
}
#endif
