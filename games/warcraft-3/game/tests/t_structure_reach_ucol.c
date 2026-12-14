#ifdef BZ_TESTS
/* An attack on a building measures to the building's authored collision size (ucol in UnitBalance.slk), not to the
 * edict's collision, which a spawned building takes from its pathing footprint (half the no-walk core: a Barracks'
 * 8x8 cells 128, a Town Hall's 12x12 192). 1.29.2's Tauren (collision 48, range 100) swung at a Barracks (ucol 144)
 * from 284 between centres on its diagonal and 285 on its axis, at circle + collision + range (292) less a step
 * (tools/parity/probes/melee-reach-building.j, attack-reach.md#reach-on-a-building). The engine measured to the
 * 128 footprint circle, so the Tauren walked on to 256, 28 short of retail. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

typedef struct {
    float acol, range;  // attacker collision, weapon range (world units)
    float ucol;         // the building's authored collision size (UnitBalance.collision)
    int cells;          // side of the building's square no-walk core, in pathing cells
    float x, y;         // attacker position; the building stands at the origin
} sruCase_t;

/* Spawn the building as SP_SpawnUnit leaves it (edict collision = half its core, ucol in its UnitBalance row), order
 * the attack and run one think: "attack" when the swing starts, "walk" when the attacker must close in. */
static cstring_t sru_reach(sruCase_t const *rc) {
    edict_t *a = make_combat_unit(MAKEFOURCC('o','t','a','u'), 420, rc->x, rc->y);
    edict_t *b = make_combat_unit(MAKEFOURCC('h','b','a','r'), 1500, 0, 0);
    UnitBalance_t row = *b->data.UnitBalance;
    pathTex_t *pt = gi.MemAlloc(sizeof(*pt) + rc->cells * rc->cells * sizeof(color32_t));
    cstring_t anim;
    b->s.player = a->s.player;
    b->collision = rc->cells * 16.0f;
    b->targtype = TARG_STRUCTURE;
    row.collision = rc->ucol;
    b->data.UnitBalance = &row;
    a->collision = rc->acol;
    a->facing = atan2f(-rc->y, -rc->x);
    a->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = rc->range, .rangeBuffer = 250, .cooldown = 1.0f, .damagePoint = 0.3f, .damageBase = 1, .targetsAllowed = WC3_TARGET_FLAG_STRUCTURE);
    pt->width = pt->height = rc->cells;
    FOR_LOOP(i, rc->cells * rc->cells)
        pt->map[i] = (color32_t){ 0, 0, 255, 255 };
    b->pathtex = pt;
    order_attack(a, b);
    a->currentmove->think(a);
    anim = a->currentmove->animation;
    b->pathtex = NULL;
    b->data.UnitBalance = G_UnitBalance(b->class_id); /* the row on the stack dies here */
    gi.MemFree(pt);
    return anim;
}

TEST(wc3_structure_reach_ucol, a_tauren_reaches_a_barracks_at_its_authored_collision) {
    /* Retail's swing on the diagonal: 284 between centres, (-201, -201). The 128 footprint circle is 276 away. */
    setup_test_world();
    T_STREQ(sru_reach(&MAKE(sruCase_t, 48, 100, 144, 8, -201, -201)), "attack");
    setup_test_world();
    /* And on the axis, 285 west. */
    T_STREQ(sru_reach(&MAKE(sruCase_t, 48, 100, 144, 8, -285, 0)), "attack");
    setup_test_world();
    /* Beyond circle + collision + range (292) it walks on. */
    T_STREQ(sru_reach(&MAKE(sruCase_t, 48, 100, 144, 8, -210, -210)), "walk");
    setup_test_world();
    T_STREQ(sru_reach(&MAKE(sruCase_t, 48, 100, 144, 8, -295, 0)), "walk");
}

TEST(wc3_structure_reach_ucol, a_map_given_collision_size_moves_the_reach) {
    /* Not the stock 144: a map that gives its Barracks ucol 100 is reached at 248, not at the footprint's 276. */
    setup_test_world();
    T_STREQ(sru_reach(&MAKE(sruCase_t, 48, 100, 100, 8, -260, 0)), "walk");
    setup_test_world();
    T_STREQ(sru_reach(&MAKE(sruCase_t, 48, 100, 100, 8, -246, 0)), "attack");
}
#endif
