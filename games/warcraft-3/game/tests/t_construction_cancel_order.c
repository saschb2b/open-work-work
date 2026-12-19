#ifdef BZ_TESTS
/*
 * t_construction_cancel_order.c — a script cancels a building under construction by ordering it to cancel, as
 * 1.29.2 answers IssueImmediateOrderById(site, 851976) (tools/parity/probes/construct-refund.j, issue #700): true,
 * the construction refunded as by the Cancel button (ConstructionRefundRate 0.75: a Barracks' 160 gold and 60 lumber
 * give back 120 and 45) and the site removed. It returned false and the site kept building.
 */
#include "../g_local.h"
#include "t_utils.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

/* 1.29.2's Barracks: price and full life. */
static const char cco_balance_slk[] =
    "ID;PWXL;N;E\nB;X6;Y2;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"HP\"\nC;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\n"
    "C;X1;Y2;K\"hbar\"\nC;X2;K160\nC;X3;K60\nC;X4;K1500\nC;X5;K60\nC;X6;K1\nE\n";
static const char cco_misc[] = "[Misc]\nConstructionRefundRate=0.75\nConstructionDamageRefundPenalty=1\n";
static const char cco_jass[] =
    "function cancel takes unit site returns nothing\n"
    "  call BJassAssert(IssueImmediateOrderById(site, 851976), \"the site takes cancel\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\nendfunction\n";

TEST(wc3_construction_cancel_order, a_site_ordered_to_cancel_is_refunded_and_removed) {
    slkTestData_t *balance = parse_slk_string(cco_balance_slk), *old_balance;
    stbIniCache_t old_misc;
    gameClient_t *client = &game.clients[0];
    edict_t *site;
    construction_t *build;

    reset_entities();
    setup_test_world();
    old_balance = G_SetSLKRows("UnitBalance", balance);
    old_misc = game.config.misc;
    game.config.misc = (stbIniCache_t){0};
    Stb_IniCacheLoadBuffer(&game.config.misc, cco_misc);
    client->ps.number = 0;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    site = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 0, 0);
    site->svflags |= SVF_MONSTER;
    site->s.flags |= EF_BUILDING;
    site->stand = unit_stand;
    site->health.max_value = 1500.0f, site->health.value = 900.0f;
    gi.LinkEntity(site);
    build = G_AddConstruction(site);
    build->paid = true, build->payer = 0, build->gold = 160, build->lumber = 60;
    T_ASSERT(run_test_jass(cco_jass));
    level.events.read = level.events.write;
    uint32_t const issued = level.events.write;
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "cancel"));
    jass_pushlighthandle(level.vm, site, "unit");
    jass_call(level.vm, 1);
    T_ASSERT(!jass_rterror_pending(level.vm));
    /* 1.29.2 raises the order itself first (order-bare.j, #3096); ours raised only the construction's cancel. */
    T_EQ(G_QueuedEvent(issued)->type, EVENT_PLAYER_UNIT_ISSUED_ORDER);
    T_EQ(G_QueuedEvent(issued)->value, 851976);
    T_EQ((int32_t)client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 120);
    T_EQ((int32_t)client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 45);
    T_ASSERT(M_IsDead(site));
    reset_entities();
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = old_misc;
    G_SetSLKRows("UnitBalance", old_balance);
    free_slk_rows(balance);
}
#endif
