#ifdef BZ_TESTS
/* An attack on a building reaches its collision circle (ucol), as in 1.29.2 (tools/parity/probes/
 * melee-reach-building.j, attack-reach.md#reach-on-a-building). A Footman (collision 31, range 90) swung at a
 * Barracks (collision 144, an 8x8-cell no-walk core) from 260 between centres on its axis and on its diagonal alike,
 * at a Town Hall (176, a 12x12 core) from 293 on its axis, and a Rifleman (32, range 400) fired at the Barracks from
 * 576 both ways: each the collision circle's reach, not the footprint's. Where the circle stays out of reach behind a
 * corner of the footprint, the attacker swung once pressed against it. The engine measured to the footprint, so on
 * a diagonal it swung from up to 50 farther than retail and on a Barracks' axis walked closer than it. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

typedef struct {
    float acol, range, bcol;   // attacker collision, weapon range, building collision (world units)
    int cells;                 // side of the building's square no-walk core, in pathing cells
    float x, y;                // attacker position; the building stands at the origin
} srCase_t;

/* Order the attack and run one think: "attack" when the swing starts, "walk" when the attacker must close in. */
static cstring_t sr_reach(srCase_t const *rc) {
    edict_t *a = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, rc->x, rc->y);
    edict_t *b = make_combat_unit(MAKEFOURCC('h','b','a','r'), 1500, 0, 0);
    unitAttack_t *atk = &a->unit_state->attack1;
    UnitBalance_t row = *b->data.UnitBalance; /* ucol lives in the building's row; its edict collision is the core's */
    pathTex_t *pt = gi.MemAlloc(sizeof(*pt) + rc->cells * rc->cells * sizeof(color32_t));
    cstring_t anim;
    b->s.player = a->s.player;
    b->collision = rc->cells * 16.0f;
    row.collision = rc->bcol;
    b->data.UnitBalance = &row;
    b->targtype = TARG_STRUCTURE;
    a->collision = rc->acol;
    a->facing = atan2f(-rc->y, -rc->x);
    *atk = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = rc->range, .rangeBuffer = 250,
                .cooldown = 1.35f, .damagePoint = 0.5f, .damageBase = 1, .targetsAllowed = WC3_TARGET_FLAG_STRUCTURE);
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

TEST(wc3_structure_reach, a_barracks_is_reached_at_its_collision_circle) {
    setup_test_world();
    /* On the axis the circle (144) lies outside the 128 core: 260 is in reach, as retail swung there. */
    T_STREQ(sr_reach(&MAKE(srCase_t, 31, 90, 144, 8, -260, 0)), "attack");
    setup_test_world();
    /* On the diagonal the core's corner (181) lies outside the circle: 283 between centres is beyond it. */
    T_STREQ(sr_reach(&MAKE(srCase_t, 31, 90, 144, 8, -200, -200)), "walk");
    setup_test_world();
    T_STREQ(sr_reach(&MAKE(srCase_t, 31, 90, 144, 8, -184, -184)), "attack");
}

TEST(wc3_structure_reach, a_town_hall_is_reached_at_its_circle_or_against_its_corner) {
    setup_test_world();
    /* 300 on the axis: 77 from the 192 core, 93 from the circle (176). Retail swung only from 293. */
    T_STREQ(sr_reach(&MAKE(srCase_t, 31, 90, 176, 12, -300, 0)), "walk");
    setup_test_world();
    T_STREQ(sr_reach(&MAKE(srCase_t, 31, 90, 176, 12, -293, 0)), "attack");
    setup_test_world();
    /* Pressed against the corner, where the circle stays 110 away: retail swung from (-218, -218). */
    T_STREQ(sr_reach(&MAKE(srCase_t, 31, 90, 176, 12, -224, -224)), "attack");
    setup_test_world();
    /* A Grunt (32) stopped at (-247, -247) and swung, 46 from the corner. */
    T_STREQ(sr_reach(&MAKE(srCase_t, 32, 100, 176, 12, -247, -247)), "attack");
    setup_test_world();
    /* Farther off the corner, still within weapon range of the core, it walks on. */
    T_STREQ(sr_reach(&MAKE(srCase_t, 31, 90, 176, 12, -250, -250)), "walk");
    setup_test_world();
    /* Beside a wall, 37 off it but free to step closer and 93 from the circle: it walks on. */
    T_STREQ(sr_reach(&MAKE(srCase_t, 31, 90, 176, 12, -260, -150)), "walk");
}

TEST(wc3_structure_reach, a_ranged_weapon_reaches_the_same_circle) {
    setup_test_world();
    /* A Rifleman (32, range 400) 410 off a Barracks on both axes: 367 from the core, 404 from the circle. */
    T_STREQ(sr_reach(&MAKE(srCase_t, 32, 400, 144, 8, -410, -410)), "walk");
    setup_test_world();
    T_STREQ(sr_reach(&MAKE(srCase_t, 32, 400, 144, 8, -405, -405)), "attack");
}
#endif
