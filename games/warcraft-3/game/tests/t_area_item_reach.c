/*
 * t_area_item_reach.c - how far Scroll of Mana (AImr) and Scroll of Healing (AIha) reach (#1694). 1.29.2's Area 600
 * reached a Priest 609 from the user and missed one at 635: a unit is in the area when its collision circle reaches into
 * it, as for area spells (tools/parity/probes/item-aura.j). Ours measured the centre alone and stopped short of 609.
 * docs/games/warcraft-3/area-spell-reach.md
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define AIR_AREA 500.0f // world units; the fixture's non-stock Area (stock 600)
#define AIR_COLL 16.0f // world units; the Priests' collision, as stock hmpr's
#define AIR_MANA 77.0f // mana; the fixture's non-stock DataA (stock 100)
#define AIR_LIFE 66.0f // hit points; the fixture's non-stock DataA (stock 150)

static char const air_abilities[] =
    "ID;PWXL;N;EBB;Y3;X6\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"Area1\"\n"
    "C;Y1;X6;K\"targs1\"\n"
    "C;Y2;X1;K\"AImr\"\nC;X2;K\"AImr\"\nC;X3;K1\nC;X4;K77\nC;X5;K500\nC;X6;K\"air,ground,friend,self,vuln,invu\"\n"
    "C;Y3;X1;K\"AIha\"\nC;X2;K\"AIha\"\nC;X3;K1\nC;X4;K66\nC;X5;K500\nC;X6;K\"air,ground,friend,self,vuln,invu\"\nE\n";

/* The Priests' distances from the user: inside, collision-deep past the edge, and just beyond that. */
static float const air_gaps[] = { AIR_AREA - 20.0f, AIR_AREA + AIR_COLL - 1.0f, AIR_AREA + AIR_COLL + 5.0f };

typedef struct { slkTestData_t *rows, *old; edict_t *user, *priests[3]; } airFix_t;

static edict_t *air_unit(float x) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h','m','p','r'), x, 0);
    u->s.player = 0; u->svflags |= SVF_MONSTER; u->targtype = TARG_GROUND; u->collision = AIR_COLL;
    u->health.max_value = u->mana.max_value = 1000; u->health.value = 50; u->mana.value = 0;
    gi.LinkEntity(u);
    return u;
}

static void air_begin(airFix_t *fix) {
    reset_entities(); setup_test_world();
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(air_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    fix->user = air_unit(0);
    FOR_LOOP(i, 3) fix->priests[i] = air_unit(air_gaps[i]);
}

static void air_end(airFix_t *fix) {
    G_SetSLKRows("AbilityData", fix->old); free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void air_use(airFix_t *fix, uint32_t code) {
    abilityitem_t item = S_AbilityItem(code);
    abilityCall_t call = MAKE(abilityCall_t, .item = &item, .entity = fix->user);
    T_ASSERT(item.ability && S_AbilityMessage(fix->user, A_ITEM_USE, &call));
}

/* Mana reaches the Priest whose collision circle reaches into the area and stops at the one past it. */
TEST(wc3_area_item_reach, the_mana_scroll_reaches_a_unit_by_its_collision) {
    airFix_t fix;
    air_begin(&fix);
    air_use(&fix, MAKEFOURCC('A','I','m','r'));
    T_FEQ(fix.priests[0]->mana.value, AIR_MANA, 0.01f);
    T_FEQ(fix.priests[1]->mana.value, AIR_MANA, 0.01f);
    T_FEQ(fix.priests[2]->mana.value, 0.0f, 0.01f);
    air_end(&fix);
}

/* So does the healing. */
TEST(wc3_area_item_reach, the_healing_scroll_reaches_a_unit_by_its_collision) {
    airFix_t fix;
    air_begin(&fix);
    air_use(&fix, MAKEFOURCC('A','I','h','a'));
    T_FEQ(fix.priests[0]->health.value, 50.0f + AIR_LIFE, 0.01f);
    T_FEQ(fix.priests[1]->health.value, 50.0f + AIR_LIFE, 0.01f);
    T_FEQ(fix.priests[2]->health.value, 50.0f, 0.01f);
    air_end(&fix);
}
#endif
