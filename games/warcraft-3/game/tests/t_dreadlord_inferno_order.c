#ifdef BZ_TESTS
/*
 * t_dreadlord_inferno_order.c - The Dreadlord's Inferno (AUin) answers "dreadlordinferno" (852224), not "inferno".
 *
 * 1.29.2's UndeadAbilityFunc.txt gives AUin `Order=inferno`, but Warcraft III.exe binds the Dreadlord's class to
 * "dreadlordinferno": the hero-effects-follow probe's IssuePointOrder(dreadlord, "inferno") and its id 852232 were
 * refused at every range and hero level, IssueImmediateOrder "inferno" too, while "dreadlordinferno" and 852224 cast
 * it with GetUnitCurrentOrder 852224 (tools/parity/probes/hero-effects-follow.j). The engine bound AUin to
 * "inferno", so it took the order retail refuses and refused the one retail casts (issue #1851).
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define DIO_AUIN MAKEFOURCC('A', 'U', 'i', 'n') // rawcode; the Dreadlord's Inferno
#define DIO_ORDER 852224u // order id; 1.29.2's "dreadlordinferno"
#define DIO_OLD 852232u // order id; "inferno", which 1.29.2 refuses for AUin

/* AUin as 1.29.2's AbilityData.slk shapes it, with a non-stock range and cost; the unit is a Footman the fixture has. */
static char const dio_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"UnitID1\"\n"
    "C;X1;Y2;K\"AUin\"\nC;X2;K\"AUin\"\nC;X3;K1\nC;X4;K\"ground,structure,debris,enemy,neutral\"\nC;X5;K140\n"
    "C;X6;K170\nC;X7;K800\nC;X8;K\"hfoo\"\n"
    "E\n";
static char const dio_profile[] = "[AUin]\nOrder=inferno\n"; /* 1.29.2's UndeadAbilityFunc.txt */

typedef struct { slkTestData_t *rows, *old; edict_t *hero; vec2_t point; } dioWorld_t;

/* A Dreadlord of player 0 with Inferno learned and full mana, under the retail profile; the point is in range. */
static dioWorld_t dio_begin(void) {
    static UnitData_t const data = { .castPoint = 0.5f }; /* a cast point: a cast over at once ends its order inside the call (#3065) */
    dioWorld_t w = { parse_slk_string(dio_abilities) };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    reset_entities(); setup_test_world(); level.time = 1000;
    T_ASSERT(G_TestPushAbilityConfig(dio_profile));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    w.hero = alloc_test_unit(MAKEFOURCC('U','d','r','e'), 0, 0);
    w.hero->svflags |= SVF_MONSTER, w.hero->targtype = TARG_GROUND, w.hero->s.player = 0;
    w.hero->health.value = w.hero->health.max_value = 1000;
    w.hero->mana.value = w.hero->mana.max_value = 1000;
    w.hero->stand = unit_stand; w.hero->think = monster_think; w.hero->collision = 16.0f;
    w.hero->data.UnitData = &data;
    w.hero->unit_state->ranks[0] = MAKE(heroability_t, .code = DIO_AUIN, .level = 1);
    gi.LinkEntity(w.hero);
    w.hero->stand(w.hero);
    w.point = MAKE(vec2_t, .x = 300, .y = 0);
    return w;
}

static void dio_end(dioWorld_t *w) {
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* The ability's own order, the one its button and the AI issue, is "dreadlordinferno". */
TEST(wc3_dreadlord_inferno_order, its_order_is_dreadlordinferno) {
    dioWorld_t w = dio_begin();
    T_STREQ(S_AbilityOrder(w.hero, DIO_AUIN), "dreadlordinferno");
    T_EQ(G_OrderId("dreadlordinferno"), DIO_ORDER);
    dio_end(&w);
}

/* IssuePointOrder(dreadlord, "dreadlordinferno") and its id cast it, with 852224 the current order. */
TEST(wc3_dreadlord_inferno_order, dreadlordinferno_casts_it) {
    dioWorld_t w = dio_begin();
    T_ASSERT(G_IssueUnitPointOrder(w.hero, "dreadlordinferno", &w.point, false, 0, 0.0f));
    T_EQ(G_GetCurrentOrderId(w.hero), DIO_ORDER);
    dio_end(&w);
    w = dio_begin();
    T_ASSERT(G_IssueUnitPointOrder(w.hero, G_OrderId2String(DIO_ORDER), &w.point, false, 0, 0.0f));
    T_EQ(G_GetCurrentOrderId(w.hero), DIO_ORDER);
    dio_end(&w);
}

/* "inferno" (852232) is refused, as a point order and as an immediate one. */
TEST(wc3_dreadlord_inferno_order, inferno_is_refused) {
    dioWorld_t w = dio_begin();
    T_ASSERT(!G_IssueUnitPointOrder(w.hero, "inferno", &w.point, false, 0, 0.0f));
    T_ASSERT(!G_IssueUnitPointOrder(w.hero, G_OrderId2String(DIO_OLD), &w.point, false, 0, 0.0f));
    T_ASSERT(!unit_issueimmediateorder(w.hero, "inferno"));
    T_ASSERT(G_GetCurrentOrderId(w.hero) != DIO_OLD);
    dio_end(&w);
}

#endif
