#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

/* True Sight reaches its Rng plus the target's collision (#1725). 1.29.2's Shade (Atru, Rng 900), probe
 * unit-detection-reach.j: invisible Shades (collision 16) 905 and 912 away were revealed, 916 and 918 were not;
 * Footmen with Permanent Invisibility (collision 31) 917, 920 and 926 away were revealed, 932, 936 and 945 were not. */

#define TSR_ATRU MAKEFOURCC('A', 't', 'r', 'u') // Undead True Sight
#define TSR_RANGE 900.0f // world units; stock Atru Rng1

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static char const tsr_slk[] =
    "ID;PWXL;N;EBB;Y3;X4\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Rng1\"\n"
    "C;Y2;X1;K\"Atru\"\nC;Y2;X2;K\"Atru\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"900\"\n"
    "C;Y3;X1;K\"Adts\"\nC;Y3;X2;K\"Adts\"\nC;Y3;X3;K\"1\"\nC;Y3;X4;K\"900\"\nE\n";

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *shade, *target;
} tsrFix_t;

/* A Shade of player 0 with True Sight at the origin and an invisible enemy of player 1 of the given collision. */
static void tsr_setup(tsrFix_t *fix, float collision) {
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    fix->rows = parse_slk_string(tsr_slk); fix->old = G_SetSLKRows("AbilityData", fix->rows);
    fix->shade = alloc_test_unit(MAKEFOURCC('u', 's', 'h', 'd'), 0, 0);
    fix->target = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), TSR_RANGE, 0);
    fix->shade->s.player = 0; fix->target->s.player = 1;
    fix->shade->svflags |= SVF_MONSTER; fix->target->svflags |= SVF_MONSTER;
    fix->shade->targtype = fix->target->targtype = TARG_GROUND;
    fix->shade->health.value = fix->shade->health.max_value = 300;
    fix->target->health.value = fix->target->health.max_value = 300;
    fix->shade->unit_state->ranks[0] = MAKE(heroability_t, .code = TSR_ATRU, .level = 1);
    fix->target->collision = collision;
    fix->target->s.renderfx |= RF_HIDDEN;
    unit_addtimedstatus(fix->target, "Binv", 1, 5.0f);
}

static void tsr_done(tsrFix_t *fix) { G_SetSLKRows("AbilityData", fix->old); free_slk_rows(fix->rows); }

static bool tsr_seen_at(tsrFix_t *fix, float distance) {
    fix->target->s.origin2 = (vec2_t){ distance, 0 };
    level.time += 500;
    G_RunTimers();
    return S_UnitIsDetectedByPlayer(fix->target, 0);
}

#include "true_sight_first_scan.inc"
#include "true_sight_refresh.inc"

TEST(wc3_true_sight_reach, a_shade_target_counts_its_collision) {
    tsrFix_t fix;
    tsr_setup(&fix, 16.0f);
    T_ASSERT(tsr_seen_at(&fix, 905.0f));
    T_ASSERT(tsr_seen_at(&fix, 912.0f));
    T_ASSERT(!tsr_seen_at(&fix, 916.0f));
    T_ASSERT(!tsr_seen_at(&fix, 918.0f));
    tsr_done(&fix);
}

TEST(wc3_true_sight_reach, a_footman_target_reaches_further) {
    tsrFix_t fix;
    tsr_setup(&fix, 31.0f);
    T_ASSERT(tsr_seen_at(&fix, 917.0f));
    T_ASSERT(tsr_seen_at(&fix, 926.0f));
    T_ASSERT(!tsr_seen_at(&fix, 932.0f));
    T_ASSERT(!tsr_seen_at(&fix, 945.0f));
    tsr_done(&fix);
}

#endif
