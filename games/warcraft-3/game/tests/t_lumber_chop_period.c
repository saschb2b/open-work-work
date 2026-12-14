#ifdef BZ_TESTS
/*
 * How fast a worker chops a tree, measured in 1.29.2 (#1673): one Peasant and one Ghoul ordered to harvest a tree,
 * its life logged every 0.05 s. The Peasant (Ahar Dur 1.1, dmgpt1 0.433, backSw1 0.567) took a life every 1.10 s,
 * the first 0.43 s after it reached the tree, and walked off 0.57 s after its tenth; the Ghoul (Ahrl Dur 1.35, 2 a
 * chop, dmgpt1 0.39, backSw1 0.44) took 2 every 1.35 s and walked off 0.45 s after its tenth. So a swing lands at the
 * damage point, the worker leaves at the backswing's end, and the next swing starts Dur after the last one began.
 * Open Work Work waited Dur after the swing's animation ended: 2.0 s a chop for a Peasant, 2.2 s for a Ghoul.
 */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

void harvest_start(edict_t *self, edict_t *target);
void SP_monster_tree(edict_t *self);

#define LCP_TICKS 400 // server ticks of 100 ms; longer than the slowest trip below
#define LCP_CHOPS 24 // chops recorded; more than any trip below takes

/* Ahar and Ahrl as 1.29.2 has them, and Anxh, a non-stock Harvest: 3 lumber a trip, a chop every 1.7 s. */
static char const lcp_abilities[] =
    "ID;PWXL;N;EBB;Y4;X10\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Area1\"\n"
    "C;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"DataB1\"\nC;Y1;X8;K\"DataC1\"\nC;Y1;X9;K\"Rng1\"\nC;Y1;X10;K\"Dur1\"\n"
    "C;Y2;X1;K\"Ahar\"\nC;Y2;X2;K\"Ahar\"\nC;Y2;X3;K1\nC;Y2;X4;K\"tree,alive,dead\"\n"
    "C;Y2;X5;K900\nC;Y2;X6;K1\nC;Y2;X7;K10\nC;Y2;X8;K10\nC;Y2;X9;K116\nC;Y2;X10;K1.1\n"
    "C;Y3;X1;K\"Ahrl\"\nC;Y3;X2;K\"Ahrl\"\nC;Y3;X3;K1\nC;Y3;X4;K\"tree,alive,dead\"\n"
    "C;Y3;X5;K900\nC;Y3;X6;K2\nC;Y3;X7;K20\nC;Y3;X8;K0\nC;Y3;X9;K116\nC;Y3;X10;K1.35\n"
    "C;Y4;X1;K\"Anxh\"\nC;Y4;X2;K\"Ahar\"\nC;Y4;X3;K1\nC;Y4;X4;K\"tree,alive,dead\"\n"
    "C;Y4;X5;K900\nC;Y4;X6;K1\nC;Y4;X7;K3\nC;Y4;X8;K10\nC;Y4;X9;K116\nC;Y4;X10;K1.7\nE\n";

static UnitAbilities_t const lcp_ahar = { .abilList = "Ahar" };
static UnitAbilities_t const lcp_ahrl = { .abilList = "Ahrl" };
static UnitAbilities_t const lcp_anxh = { .abilList = "Anxh" };

/* The ticks a trip's chops landed on, counted from the tick the worker reached the tree, and the tick it left. */
typedef struct {
    int32_t chop[LCP_CHOPS], count, leave;
} lcpTrip_t;

/* One trip of a worker with ABIL and a swing of DP and BS seconds, beside a tree, through its own moves' thinks. */
static lcpTrip_t lcp_trip(UnitAbilities_t const *abil, float dp, float bs) {
    static UnitWeapons_t weapons;
    slkTestData_t *rows = parse_slk_string(lcp_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *worker, *tree;
    lcpTrip_t trip = { .leave = -1 };
    float life;

    reset_entities(); setup_test_world(); level.time = 1000;
    weapons = (UnitWeapons_t){ .attack1 = { .damagePoint = dp, .backswingPoint = bs } };
    worker = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0.0f, 0.0f);
    worker->data.UnitAbilities = abil;
    worker->data.UnitWeapons = &weapons;
    worker->movetype = MOVETYPE_STEP;
    worker->stand = unit_stand;
    worker->collision = 0.0f;
    worker->health.value = worker->health.max_value = 250.0f;
    unit_stand(worker);
    tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), 20.0f, 0.0f);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->targtype = TARG_TREE;
    life = tree->health.value = tree->health.max_value = 500.0f;
    harvest_start(worker, tree);
    worker->currentmove->think(worker); /* ai_walktree: in range, the first swing */
    FOR_LOOP(tick, LCP_TICKS) {
        level.time += FRAMETIME; level.framenum++;
        worker->currentmove->think(worker);
        if (tree->health.value < life && trip.count < LCP_CHOPS)
            trip.chop[trip.count++] = tick + 1, life = tree->health.value;
        if (strcmp(worker->currentmove->animation, "attack") && strcmp(worker->currentmove->animation, "stand ready")) {
            trip.leave = tick + 1;
            break;
        }
    }
    reset_entities();
    free_slk_rows(G_SetSLKRows("AbilityData", old));
    setup_test_world();
    return trip;
}

/* Every chop of TRIP comes PERIOD ticks after the one before, the first FIRST ticks in, and the worker leaves AFTER
 * ticks after the last. */
static void lcp_expect(lcpTrip_t const *trip, int32_t chops, int32_t first, int32_t period, int32_t after) {
    T_EQ(trip->count, chops);
    T_EQ(trip->chop[0], first);
    for (int32_t i = 1; i < trip->count; i++) T_EQ(trip->chop[i] - trip->chop[i - 1], period);
    T_EQ(trip->leave - trip->chop[trip->count - 1], after);
}

/* A Peasant: ten chops 1.1 s apart, the first at its 0.433 s damage point (the fifth 100 ms tick), and away at the
 * 0.567 s backswing's end (six ticks). */
TEST(wc3_lumber_chop_period, a_peasant_chops_every_dur) {
    lcpTrip_t const trip = lcp_trip(&lcp_ahar, 0.433f, 0.567f);
    lcp_expect(&trip, 10, 5, 11, 6);
}

/* A Ghoul: ten chops of 2, 1.35 s apart in 1.29.2, which ticks of 100 ms make 1.4; away after its 0.44 s backswing. */
TEST(wc3_lumber_chop_period, a_ghoul_chops_every_dur) {
    lcpTrip_t const trip = lcp_trip(&lcp_ahrl, 0.39f, 0.44f);
    lcp_expect(&trip, 10, 4, 14, 5);
}

/* The period is the ability's Dur and the swing the worker's own: 1.7 s apart, a 0.2 s point and a 0.3 s backswing. */
TEST(wc3_lumber_chop_period, the_period_is_the_abilitys_dur) {
    lcpTrip_t const trip = lcp_trip(&lcp_anxh, 0.2f, 0.3f);
    lcp_expect(&trip, 3, 2, 17, 3);
}

#endif
