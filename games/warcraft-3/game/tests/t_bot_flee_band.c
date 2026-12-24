#ifdef BZ_TESTS

/* A computer's unit also steps back from hits taken high above 150 life (#1372). 1.29.2, measured on Plunder Isle
 * splices (build/probe fleebandA and fleebandB, docs/games/warcraft-3/ai-unit-flee.md): units held at one life each
 * while a Peasant hit them stepped 190 away on every hit taken at 200 to 209.9, 300.5, 400 to 409.9, 500 to 509 and
 * 600 to 605 life, whatever their type or maximum life, and never at 199.9, 410.1, 610.1, 700, 709, 800, 809 or from
 * 1000 to 2000. The engine stepped only under 150. The units that stayed at 410 and 610 had been given that life a moment
 * before and had a hair more by the hit; one with exactly 410 stepped (ai-hit-step.j, #3395). */

#include "test.h"
#include "t_step_rows.h"

#define BFB_BOT 2 // player slot; the computer whose units flee
#define BFB_FOE 1 // player slot; the enemy hitting them
#define BFB_X 500.0f // distance; the unit's place east of the origin
#define BFB_GAP 60.0f // distance; the Peasant stands this far west of it
#define BFB_HIT 5 // hit points; a Peasant's hit
#define BFB_MAX 2000.0f // hit points; every unit's maximum life, above every life tested

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);

/* An armed live unit of `player` at `life` of BFB_MAX. */
static edict_t *bfb_unit(uint32_t class_id, float x, uint32_t player, float life) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->health.max_value = BFB_MAX, unit->health.value = life, unit->stand = unit_stand;
    step_rows(unit, false);
    G_InitUnitOrders(unit);
    return unit;
}

/* A computer's Footman at `life` takes one Peasant hit: was it sent away? */
static bool bfb_steps(float life) {
    edict_t *unit, *foe;
    reset_entities();
    memset(level.bots + BFB_BOT, 0, sizeof(level.bots[BFB_BOT]));
    unit = bfb_unit(MAKEFOURCC('h', 'f', 'o', 'o'), BFB_X, BFB_BOT, life);
    foe = bfb_unit(MAKEFOURCC('h', 'p', 'e', 'a'), BFB_X - BFB_GAP, BFB_FOE, BFB_MAX);
    G_SetPlayerAlliance(&game.clients[BFB_BOT].ps, &game.clients[BFB_FOE].ps, ALLIANCE_PASSIVE, false);
    level.bots[BFB_BOT].flags = BOT_UNITS_FLEE;
    level.time = 1000;
    T_DamageEx(unit, foe, BFB_HIT, true); /* an attack's hit */
    return unit->currentmove && unit->currentmove->proc == CAbilityMove && unit->goalentity &&
        fabsf(unit->goalentity->s.origin2.x - (BFB_X + 190.0f)) < 0.1f;
}

TEST(wc3_bot_flee_band, hits_just_above_a_hundred_from_200_to_600_step_the_unit_back) {
    static float const yes[] = { 200, 209.9f, 300.5f, 400, 405, 409.9f, 410, 500, 509, 600, 605, 610 };
    FOR_LOOP(i, sizeof(yes) / sizeof(yes[0])) T_ASSERT(bfb_steps(yes[i]));
}

TEST(wc3_bot_flee_band, hits_elsewhere_above_150_leave_it_fighting) {
    static float const no[] = { 150, 199.9f, 250, 350, 398, 410.1f, 412, 610.1f, 700, 709, 800, 1000, 1005, 1909 };
    FOR_LOOP(i, sizeof(no) / sizeof(no[0])) T_ASSERT(!bfb_steps(no[i]));
}

#endif
