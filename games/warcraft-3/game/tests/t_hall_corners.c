#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

/* hall-corners.j, first swings on opposite corners of the same 12-cell core. A second point one
 * class farther out on the southwest diagonal must still require walking (#1940). */
TEST(wc3_hall_corners, contact_tracks_the_cells_occupied_by_the_attacker) {
    setup_test_world();
    edict_t *a = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, -430, -430);
    edict_t *b = make_combat_unit(MAKEFOURCC('h','t','o','w'), 1500, 0, 0);
    UnitBalance_t row = *b->data.UnitBalance;
    pathTex_t *pt = gi.MemAlloc(sizeof(*pt) + 144 * sizeof(color32_t));
    b->collision = 192;
    b->targtype = TARG_STRUCTURE;
    row.collision = 176;
    b->data.UnitBalance = &row;
    pt->width = pt->height = 12;
    FOR_LOOP(i, 144)
        pt->map[i] = (color32_t){ 0, 0, 255, 255 };
    b->pathtex = pt;
    a->goalentity = b;
    a->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = 90,
        .damageBase = 1, .targetsAllowed = WC3_TARGET_FLAG_STRUCTURE);
    a->collision = 31;
    T_ASSERT(S_AttackCanReachFrom(a, &MAKE(vec2_t, -218, -218)));
    T_ASSERT(!S_AttackCanReachFrom(a, &MAKE(vec2_t, -239, -239)));
    T_ASSERT(S_AttackCanReachFrom(a, &MAKE(vec2_t, 247, 247)));
    T_ASSERT(!S_AttackCanReachFrom(a, &MAKE(vec2_t, 247, -247)));
    a->collision = 16;
    T_ASSERT(S_AttackCanReachFrom(a, &MAKE(vec2_t, 249, 249)));
    T_ASSERT(!S_AttackCanReachFrom(a, &MAKE(vec2_t, -229, -229)));
    a->unit_state->attack1.range = 100;
    a->collision = 32;
    T_ASSERT(S_AttackCanReachFrom(a, &MAKE(vec2_t, -247, -247)));
    T_ASSERT(S_AttackCanReachFrom(a, &MAKE(vec2_t, 247, 247)));
    a->collision = 48;
    T_ASSERT(S_AttackCanReachFrom(a, &MAKE(vec2_t, -247, -247)));
    T_ASSERT(!S_AttackCanReachFrom(a, &MAKE(vec2_t, -259, -259)));
    T_ASSERT(S_AttackCanReachFrom(a, &MAKE(vec2_t, 281, 281)));
    T_ASSERT(S_AttackCanReachFrom(a, &MAKE(vec2_t, 280, -249)));
    b->pathtex = NULL;
    b->data.UnitBalance = G_UnitBalance(b->class_id);
    gi.MemFree(pt);
}
#endif
