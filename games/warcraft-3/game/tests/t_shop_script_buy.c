#ifdef BZ_TESTS
/* A script buys from a shop as the shop's command button does. Retail's common.j has two ways: IssueImmediateOrderById
 * on the shop with the sold unit's rawcode, for the shop's owner (Line Tower Wars' send shops belong to the player),
 * and IssueNeutralImmediateOrderById for a player buying from a neutral shop through a customer of theirs in range. */
#include "test.h"
#include "../g_local.h"
#include "../units/stock.h"
#include "jass/jass.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);
void reset_entities(void);

static uint32_t count_units(uint32_t class_id, uint32_t player) {
    uint32_t count = 0;
    FILTER_EDICTS(ent, ent->inuse && !M_IsDead(ent) && ent->class_id == class_id && ent->s.player == player) count++;
    return count;
}

/* Both natives returned false: the immediate order knew training, upgrades and research but not a sale, and the
 * neutral ones were stubs. Nothing was bought, and a map sending creeps by script sent none. */
TEST(wc3_custom_maps, script_buys_from_owned_and_neutral_shops) {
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
        "    unit neutral = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "    local unit owned = null\n"
        "    call SetAllUnitTypeSlots(11)\n" /* what InitBlizzard sets, bj_MAX_STOCK_UNIT_SLOTS */
        "    set owned = CreateUnit(Player(0), 'h003', 256.0, 192.0, 270.0)\n"
        "    set neutral = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'h004', -1024.0, 192.0, 270.0)\n"
        "    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 100)\n"
        "    call BJassAssert(IssueImmediateOrderById(owned, 'h01C'), \"the owner buys from its own shop\")\n"
        "    call BJassAssert(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) == 70, \"the sale costs its gold\")\n"
        "    call BJassAssert(not IssueImmediateOrderById(owned, 'hfoo'), \"a shop sells only its own stock\")\n"
        "endfunction\n"
        "function BuyFromNeutral takes nothing returns nothing\n"
        "    call BJassAssert(not IssueNeutralImmediateOrderById(Player(0), neutral, 'h01C'), \"no customer in range\")\n"
        "    call CreateUnit(Player(0), 'hfoo', -1024.0, 64.0, 90.0)\n"
        "    call BJassAssert(IssueNeutralImmediateOrderById(Player(0), neutral, 'h01C'), \"a customer buys\")\n"
        "    call BJassAssert(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) == 40, \"the neutral sale costs gold\")\n"
        "endfunction\n");
    T_ASSERT(ok);
    level.time += SHOP_OPEN_DELAY + 1;
    jass_callbyname(level.vm, "BuyFromNeutral", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(count_units(MAKEFOURCC('h','0','1','C'), 0), 2);
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved;
    reset_entities(); setup_test_world();
}

#endif
