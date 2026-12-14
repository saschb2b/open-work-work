/*
 * t_area_items_collision.c - how far the other area items reach (#2302). 1.29.2 took a Footman (collision 31) at
 * Area + 10, + 20 and + 30 and not at + 40 for the Scroll of Regeneration (AIsl), Scroll of Restoration (AIra),
 * Scroll of Speed (AIsa) and Rune of Shielding (ANse), and raised the corpses of the Scroll of Resurrection (AIrs)
 * the same way (tools/parity/probes/area-items.j): a unit counts when its collision circle reaches into the area, as
 * for area spells and Scroll of Mana and Healing (t_area_item_reach.c). Ours measured the centre alone.
 * docs/games/warcraft-3/area-spell-reach.md
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define AIC_AREA 500.0f // world units; the fixture's non-stock Area (stock 600, 900 and 1400)
#define AIC_COLL 31.0f // world units; the Footmen's collision, as stock hfoo's
#define AIC_LIFE 66.0f // hit points; Restoration's non-stock DataA (stock 300)

static char const aic_abilities[] =
    "ID;PWXL;N;EBB;Y6;X9\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"Area1\"\nC;Y1;X7;K\"targs1\"\nC;Y1;X8;K\"Dur1\"\nC;Y1;X9;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AIsl\"\nC;X2;K\"AIsl\"\nC;X3;K1\nC;X4;K225\nC;X5;K0\nC;X6;K500\nC;X7;K\"air,ground,friend,self,vuln,invu\"\nC;X8;K45\nC;X9;K\"BIrg\"\n"
    "C;Y3;X1;K\"AIra\"\nC;X2;K\"AIra\"\nC;X3;K1\nC;X4;K66\nC;X5;K0\nC;X6;K500\nC;X7;K\"air,ground,friend,self,vuln,invu\"\n"
    "C;Y4;X1;K\"AIsa\"\nC;X2;K\"AIsa\"\nC;X3;K1\nC;X4;K2\nC;X6;K500\nC;X7;K\"air,ground,friend,self,vuln,invu\"\nC;X8;K10\nC;X9;K\"Bspe\"\n"
    "C;Y5;X1;K\"ANse\"\nC;X2;K\"ANse\"\nC;X3;K1\nC;X6;K500\nC;X7;K\"air,ground,friend,self,vuln,invu\"\nC;X8;K0\nC;X9;K\"BNss\"\n"
    "C;Y6;X1;K\"AIrs\"\nC;X2;K\"AIrs\"\nC;X3;K1\nC;X4;K6\nC;X5;K0\nC;X6;K500\nC;X7;K\"air,ground,dead,friend\"\nE\n";

/* The Footmen's distances from the user: inside, collision-deep past the edge, and just beyond that. */
static float const aic_gaps[] = { AIC_AREA - 20.0f, AIC_AREA + AIC_COLL - 1.0f, AIC_AREA + AIC_COLL + 5.0f };
static UnitData_t aic_corpse_data = { .deathType = UNIT_DEATH_TYPE_RAISE };
static UnitBalance_t aic_corpse_balance = { .level = 1 };

typedef struct { slkTestData_t *rows, *old; edict_t *user, *foot[3]; } aicFix_t;

static edict_t *aic_unit(float x, bool dead) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    u->s.player = 0; u->svflags |= SVF_MONSTER; u->targtype = TARG_GROUND; u->collision = AIC_COLL;
    u->health.max_value = 1000; u->health.value = dead ? 0 : 50;
    if (dead) u->svflags |= SVF_DEADMONSTER, u->data.UnitData = &aic_corpse_data, u->data.UnitBalance = &aic_corpse_balance;
    gi.LinkEntity(u);
    return u;
}

/* Player 0's user at the origin and three Footmen of its own east, corpses when `dead`; then the item's use. */
static void aic_use(aicFix_t *fix, uint32_t code, bool dead) {
    abilityitem_t item;
    abilityCall_t call;
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(aic_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    fix->user = aic_unit(0, false);
    FOR_LOOP(i, 3) fix->foot[i] = aic_unit(aic_gaps[i], dead);
    item = S_AbilityItem(code);
    call = MAKE(abilityCall_t, .item = &item, .entity = fix->user);
    T_ASSERT(item.ability && S_AbilityMessage(fix->user, A_ITEM_USE, &call));
}

static void aic_end(aicFix_t *fix) {
    G_SetSLKRows("AbilityData", fix->old); free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

/* The first two Footmen carry BUFF and the third does not. */
static void aic_buffed(aicFix_t *fix, uint32_t buff) {
    T_NOT_NULL(unit_findstatus(fix->foot[0], buff));
    T_NOT_NULL(unit_findstatus(fix->foot[1], buff));
    T_NULL(unit_findstatus(fix->foot[2], buff));
}

TEST(wc3_area_items_collision, regeneration_reaches_a_unit_by_its_collision) {
    aicFix_t fix;
    aic_use(&fix, MAKEFOURCC('A','I','s','l'), false);
    aic_buffed(&fix, MAKEFOURCC('B','I','r','g'));
    aic_end(&fix);
}

TEST(wc3_area_items_collision, restoration_reaches_a_unit_by_its_collision) {
    aicFix_t fix;
    aic_use(&fix, MAKEFOURCC('A','I','r','a'), false);
    T_FEQ(fix.foot[0]->health.value, 50.0f + AIC_LIFE, 0.01f);
    T_FEQ(fix.foot[1]->health.value, 50.0f + AIC_LIFE, 0.01f);
    T_FEQ(fix.foot[2]->health.value, 50.0f, 0.01f);
    aic_end(&fix);
}

TEST(wc3_area_items_collision, speed_reaches_a_unit_by_its_collision) {
    aicFix_t fix;
    aic_use(&fix, MAKEFOURCC('A','I','s','a'), false);
    aic_buffed(&fix, MAKEFOURCC('B','s','p','e'));
    aic_end(&fix);
}

TEST(wc3_area_items_collision, shielding_reaches_a_unit_by_its_collision) {
    aicFix_t fix;
    aic_use(&fix, MAKEFOURCC('A','N','s','e'), false);
    aic_buffed(&fix, MAKEFOURCC('B','N','s','s'));
    aic_end(&fix);
}

TEST(wc3_area_items_collision, resurrection_reaches_a_corpse_by_its_collision) {
    aicFix_t fix;
    aic_use(&fix, MAKEFOURCC('A','I','r','s'), true);
    T_ASSERT(!M_IsDead(fix.foot[0]));
    T_ASSERT(!M_IsDead(fix.foot[1]));
    T_ASSERT(M_IsDead(fix.foot[2]));
    aic_end(&fix);
}
#endif
