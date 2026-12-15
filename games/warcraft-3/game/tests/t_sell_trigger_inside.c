#ifdef BZ_TESTS
/* A script's sale runs its SELL triggers before the order native returns (#1774). In 1.29.2 (probe
 * tavern-hire-view.j, all four Tavern and Mercenary Camp sales) the SELL trigger's row came before the row logging
 * IssueNeutralImmediateOrderById's result; the engine queued the events, so the script read the sold unit before the
 * trigger had run. */
#include "test.h"
#include "../g_local.h"
#include "../units/stock.h"
#include "jass/jass.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);
void reset_entities(void);

TEST(wc3_custom_maps, sell_trigger_runs_inside_the_sale_order) {
    int32_t const zero = 0, five = 5, cost = 30;
    float const life = 250.0f; /* the fixture's Farm has no hit points */
    unitModification_t owned_mods[] = {
        { .modID = MAKEFOURCC('u','s','e','u'), .type = mod_string, .data = "h01C" },
        { .modID = MAKEFOURCC('u','h','p','m'), .type = mod_real, .data = (void *)&life },
        { .modID = MAKEFOURCC('u','a','b','i'), .type = mod_string, .data = "" },
    };
    unitModification_t neutral_mods[] = {
        { .modID = MAKEFOURCC('u','s','e','u'), .type = mod_string, .data = "h01C" },
        { .modID = MAKEFOURCC('u','h','p','m'), .type = mod_real, .data = (void *)&life },
        { .modID = MAKEFOURCC('u','a','b','i'), .type = mod_string, .data = "Aneu" },
    };
    unitModification_t creep_mods[] = {
        { .modID = MAKEFOURCC('u','g','o','l'), .type = mod_int, .data = (void *)&cost },
        { .modID = MAKEFOURCC('u','l','u','m'), .type = mod_int, .data = (void *)&zero },
        { .modID = MAKEFOURCC('u','f','o','o'), .type = mod_int, .data = (void *)&zero },
        { .modID = MAKEFOURCC('u','s','m','a'), .type = mod_int, .data = (void *)&five },
        { .modID = MAKEFOURCC('u','s','s','t'), .type = mod_int, .data = (void *)&zero },
    };
    unitData_t custom[] = {
        { .originalUnitID = MAKEFOURCC('h','h','o','u'), .newUnitID = MAKEFOURCC('h','0','0','3'), .numbeOfModifications = 3, .modifications = owned_mods },
        { .originalUnitID = MAKEFOURCC('h','h','o','u'), .newUnitID = MAKEFOURCC('h','0','0','4'), .numbeOfModifications = 3, .modifications = neutral_mods },
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .newUnitID = MAKEFOURCC('h','0','1','C'), .numbeOfModifications = 5, .modifications = creep_mods },
    };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 3, .userCreatedUnits = custom };
    mapInfo_t const *saved = level.mapinfo;
    bool ok;

    reset_entities(); setup_test_world();
    mapinfo.players[0] = level.mapinfo->players[0];
    level.mapinfo = &mapinfo;
    G_SetMapUnitOverrides(&mapinfo);
    ok = run_test_jass(
        "globals\n"
        "    integer sold = 0\n"
        "    real soldx = 0.0\n"
        "    unit owned = null\n"
        "    unit neutral = null\n"
        "endglobals\n"
        "function OnSell takes nothing returns nothing\n"
        "    set sold = sold + 1\n"
        "    call SetUnitX(GetSoldUnit(), 2000.0)\n" /* as Footman Frenzy's "Hero Is Sold" moves the Hero */
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local trigger t = CreateTrigger()\n"
        /* The two shops' owners; a slot this test world has no player for resolves to Neutral Passive's edict
         * and would register that player twice. */
        "    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SELL, null)\n"
        "    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_PASSIVE), EVENT_PLAYER_UNIT_SELL, null)\n"
        "    call TriggerAddAction(t, function OnSell)\n"
        "    call SetAllUnitTypeSlots(11)\n"
        "    set owned = CreateUnit(Player(0), 'h003', 256.0, 192.0, 270.0)\n"
        "    set neutral = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'h004', -1024.0, 192.0, 270.0)\n"
        "    call CreateUnit(Player(0), 'hfoo', -1024.0, 64.0, 90.0)\n"
        "    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 100)\n"
        "endfunction\n"
        "function BuyFromShops takes nothing returns nothing\n"
        "    call BJassAssert(IssueNeutralImmediateOrderById(Player(0), neutral, 'h01C'), \"a customer buys\")\n"
        "    call BJassAssert(sold == 1, \"the neutral sale's SELL trigger has run when the order returns\")\n"
        "    call BJassAssert(IssueImmediateOrderById(owned, 'h01C'), \"the owner buys from its own shop\")\n"
        "    call BJassAssert(sold == 2, \"the owned sale's SELL trigger has run when the order returns\")\n"
        "endfunction\n");
    T_ASSERT(ok);
    level.time += SHOP_OPEN_DELAY + 1;
    jass_callbyname(level.vm, "BuyFromShops", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    unsigned sold_count = 0;
    FILTER_EDICTS(ent, ent->inuse && !M_IsDead(ent) && ent->class_id == MAKEFOURCC('h','0','1','C')) {
        sold_count++;
        T_FEQ(ent->s.origin2.x, 2000.0f, 0.5f);
    }
    T_EQ(sold_count, 2);
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    reset_entities(); setup_test_world();
}

#endif
