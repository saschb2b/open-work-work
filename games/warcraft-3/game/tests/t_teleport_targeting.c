/*
 * t_teleport_targeting.c -- Retail 1.29.2 parity tests for Scroll of Town Portal (AItp),
 * Mass Teleport (AHmt), Staff of Teleportation (AImt), Staff of Preservation (ANpr),
 * Staff of Sanctuary (ANsa), and Dark Summoning (AUds). Issue #2779.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "../player/quick_cast.h"
#include "../units/point_order.h"
#include "games/warcraft-3/common/cursor.h"

void unit_stand(edict_t *self);

static char const tp_abilities_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\n"
    "C;X5;K\"Cast1\"\nC;X6;K\"Dur1\"\nC;X7;K\"Cool1\"\nC;X8;K\"Cost1\"\n"
    "C;X9;K\"Area1\"\nC;X10;K\"Rng1\"\nC;X11;K\"DataA1\"\nC;X12;K\"DataB1\"\n"
    "C;X13;K\"DataC1\"\nC;X14;K\"DataD1\"\nC;X15;K\"DataE1\"\nC;X16;K\"BuffID1\"\nC;X17;K\"item\"\n"
    "C;X1;Y2;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K1\nC;X4;K\"\"\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K0\nC;X9;K0\nC;X10;K0\nC;X11;K6\nC;X12;K1\nC;X13;K1\nC;X14;K1\nC;X15;K1\nC;X16;K\"\"\n"
    "C;X1;Y3;K\"AItp\"\nC;X2;K\"AItp\"\nC;X3;K1\nC;X4;K\"structure,vuln,invu\"\nC;X5;K5\nC;X6;K0\nC;X7;K0\nC;X8;K0\nC;X9;K1100\nC;X10;K99999\nC;X11;K90\nC;X12;K1\nC;X13;K0\nC;X14;K0\nC;X15;K0\nC;X16;K\"\"\n"
    "C;X1;Y4;K\"A0tp\"\nC;X2;K\"AItp\"\nC;X3;K1\nC;X4;K\"ground,vuln,invu,player\"\nC;X5;K2\nC;X6;K0\nC;X7;K0\nC;X8;K0\nC;X9;K1100\nC;X10;K99999\nC;X11;K90\nC;X12;K1\nC;X13;K0\nC;X14;K0\nC;X15;K0\nC;X16;K\"\"\n"
    "C;X1;Y5;K\"AHmt\"\nC;X2;K\"AHmt\"\nC;X3;K1\nC;X4;K\"ground,structure,vuln,invu,player,neutral,ally\"\nC;X5;K0\nC;X6;K0\nC;X7;K20\nC;X8;K100\nC;X9;K700\nC;X10;K99999\nC;X11;K24\nC;X12;K3\nC;X13;K1\nC;X14;K0\nC;X15;K0\nC;X16;K\"\"\n"
    "C;X1;Y6;K\"AImt\"\nC;X2;K\"AHmt\"\nC;X3;K1\nC;X4;K\"ground,structure,vuln,invu,player,neutral,ally\"\nC;X5;K0\nC;X6;K0\nC;X7;K90\nC;X8;K0\nC;X9;K50\nC;X10;K99999\nC;X11;K1\nC;X12;K3\nC;X13;K1\nC;X14;K0\nC;X15;K0\nC;X16;K\"\"\nC;X17;K1\n"
    "C;X1;Y7;K\"A0mt\"\nC;X2;K\"AHmt\"\nC;X3;K1\nC;X4;K\"air,vuln,invu,player\"\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K0\nC;X9;K50\nC;X10;K99999\nC;X11;K1\nC;X12;K3\nC;X13;K1\nC;X14;K0\nC;X15;K0\nC;X16;K\"\"\nC;X17;K1\n"
    "C;X1;Y8;K\"ANpr\"\nC;X2;K\"ANpr\"\nC;X3;K1\nC;X4;K\"ground,air,vuln,invu,player,neutral\"\nC;X5;K0\nC;X6;K0\nC;X7;K30\nC;X8;K0\nC;X9;K0\nC;X10;K700\nC;X11;K15\nC;X12;K0\nC;X13;K0\nC;X14;K0\nC;X15;K0\nC;X16;K\"\"\n"
    "C;X1;Y9;K\"ANsa\"\nC;X2;K\"ANsa\"\nC;X3;K1\nC;X4;K\"ground,air,vuln,invu,player,neutral\"\nC;X5;K0\nC;X6;K0\nC;X7;K45\nC;X8;K0\nC;X9;K0\nC;X10;K700\nC;X11;K15\nC;X12;K1\nC;X13;K0\nC;X14;K0\nC;X15;K0\nC;X16;K\"BNsa\"\n"
    "C;X1;Y10;K\"A0sa\"\nC;X2;K\"ANsa\"\nC;X3;K1\nC;X4;K\"ground,air,vuln,invu,player,neutral\"\nC;X5;K0\nC;X6;K0\nC;X7;K45\nC;X8;K0\nC;X9;K0\nC;X10;K700\nC;X11;K15\nC;X12;K1\nC;X13;K0\nC;X14;K0\nC;X15;K0\nC;X16;K\"BNsa\"\n"
    "C;X1;Y11;K\"AUds\"\nC;X2;K\"AUds\"\nC;X3;K1\nC;X4;K\"air,ground,vuln,invu,player\"\nC;X5;K0\nC;X6;K0\nC;X7;K90\nC;X8;K0\nC;X9;K700\nC;X10;K99999\nC;X11;K12\nC;X12;K1\nC;X13;K1\nC;X14;K0\nC;X15;K0\nC;X16;K\"\"\n"
    "E\n";

static char const tp_items_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"abilList\"\nC;X4;K\"cooldownID\"\nC;X5;K\"uses\"\nC;X6;K\"usable\"\nC;X7;K\"perishable\"\nC;X8;K\"droppable\"\n"
    "C;X1;Y2;K\"stwp\"\nC;X2;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdx\"\nC;X3;K\"AItp\"\nC;X4;K\"AItp\"\nC;X5;K2\nC;X6;K1\nC;X7;K1\nC;X8;K1\n"
    "C;X1;Y3;K\"I0tp\"\nC;X2;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdx\"\nC;X3;K\"A0tp\"\nC;X4;K\"A0tp\"\nC;X5;K1\nC;X6;K1\nC;X7;K1\nC;X8;K1\n"
    "C;X1;Y4;K\"stel\"\nC;X2;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdx\"\nC;X3;K\"AImt\"\nC;X4;K\"AHmt\"\nC;X5;K2\nC;X6;K1\nC;X7;K1\nC;X8;K1\n"
    "C;X1;Y5;K\"I0mt\"\nC;X2;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdx\"\nC;X3;K\"A0mt\"\nC;X4;K\"A0mt\"\nC;X5;K2\nC;X6;K1\nC;X7;K1\nC;X8;K1\n"
    "C;X1;Y6;K\"spre\"\nC;X2;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdx\"\nC;X3;K\"ANpr\"\nC;X4;K\"ANpr\"\nC;X5;K0\nC;X6;K1\nC;X7;K0\nC;X8;K1\n"
    "C;X1;Y7;K\"ssan\"\nC;X2;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdx\"\nC;X3;K\"ANsa\"\nC;X4;K\"ANsa\"\nC;X5;K0\nC;X6;K1\nC;X7;K0\nC;X8;K1\n"
    "C;X1;Y8;K\"I0sa\"\nC;X2;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdx\"\nC;X3;K\"A0sa\"\nC;X4;K\"A0sa\"\nC;X5;K0\nC;X6;K1\nC;X7;K0\nC;X8;K1\n"
    "C;X1;Y9;K\"dsum\"\nC;X2;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdx\"\nC;X3;K\"AUds\"\nC;X4;K\"AUds\"\nC;X5;K0\nC;X6;K1\nC;X7;K1\nC;X8;K1\n"
    "E\n";

static char const tp_unit_data_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"unitID\"\nC;X2;K\"buffType\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K\"townhall\"\n"
    "C;X1;Y3;K\"hkee\"\nC;X2;K\"townhall\"\n"
    "C;X1;Y4;K\"hcas\"\nC;X2;K\"townhall\"\n"
    "C;X1;Y5;K\"hbar\"\nC;X2;K\"factory\"\n"
    "C;X1;Y6;K\"h000\"\nC;X2;K\"factory\"\n"
    "E\n";

static char const tp_unit_bal_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"type\"\nC;X3;K\"isbldg\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K\"TownHall,Mechanical\"\nC;X3;K1\n"
    "C;X1;Y3;K\"hkee\"\nC;X2;K\"TownHall,Mechanical\"\nC;X3;K1\n"
    "C;X1;Y4;K\"hcas\"\nC;X2;K\"TownHall,Mechanical\"\nC;X3;K1\n"
    "C;X1;Y5;K\"hbar\"\nC;X2;K\"Mechanical\"\nC;X3;K1\n"
    "C;X1;Y6;K\"h000\"\nC;X2;K\"mechanical,townhall\"\nC;X3;K1\n"
    "E\n";

typedef struct {
    slkTestData_t *ab, *old_ab;
    slkTestData_t *it, *old_it;
    slkTestData_t *ud, *old_ud;
    slkTestData_t *ub, *old_ub;
} tpFix_t;

static tpFix_t tp_setup(void) {
    tpFix_t f = { 0 };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[2].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    level.alliances[0][1] = level.alliances[1][0] =
        (1u << ALLIANCE_PASSIVE) | (1u << ALLIANCE_SHARED_VISION) | (1u << ALLIANCE_SHARED_SPELLS);
    f.ab = parse_slk_string(tp_abilities_slk); f.old_ab = G_SetSLKRows("AbilityData", f.ab);
    f.it = parse_slk_string(tp_items_slk); f.old_it = G_SetSLKRows("ItemData", f.it);
    f.ud = parse_slk_string(tp_unit_data_slk); f.old_ud = G_SetSLKRows("UnitData", f.ud);
    f.ub = parse_slk_string(tp_unit_bal_slk); f.old_ub = G_SetSLKRows("UnitBalance", f.ub);
    return f;
}

static void tp_teardown(tpFix_t *f) {
    G_SetSLKRows("UnitBalance", f->old_ub); free_slk_rows(f->ub);
    G_SetSLKRows("UnitData", f->old_ud); free_slk_rows(f->ud);
    G_SetSLKRows("ItemData", f->old_it); free_slk_rows(f->it);
    G_SetSLKRows("AbilityData", f->old_ab); free_slk_rows(f->ab);
}

static edict_t *tp_unit(uint32_t id, uint32_t player, float x, float y, bool bldg) {
    edict_t *u = alloc_test_unit(id, x, y);
    u->s.player = player;
    u->svflags |= SVF_MONSTER;
    u->targtype = bldg ? TARG_STRUCTURE : TARG_GROUND;
    if (bldg) u->s.flags |= EF_BUILDING;
    u->health.value = u->health.max_value = 600.0f;
    u->mana.value = u->mana.max_value = 300.0f;
    u->data.UnitData = G_UnitData(id);
    u->data.UnitBalance = G_UnitBalance(id);
    u->stand = unit_stand;
    unit_stand(u);
    return u;
}

static edict_t *tp_hero(uint32_t player, float x, float y, cstring_t abils) {
    static UnitAbilities_t ab_inv = { .abilList = "AInv" };
    static UnitAbilities_t ab_am = { .abilList = "AInv,AHmt" };
    edict_t *h = tp_unit(MAKEFOURCC('H','p','a','l'), player, x, y, false);
    h->data.UnitAbilities = abils && strstr(abils, "AHmt") ? &ab_am : &ab_inv;
    G_InitInventory(h);
    return h;
}

static edict_t *tp_give(edict_t *hero, uint32_t item_id) {
    edict_t *item = SP_SpawnAtLocation(item_id, hero->s.player, &hero->s.origin2);
    T_NOT_NULL(item);
    T_ASSERT(G_PickupItem(hero, item));
    return item;
}

/* Retail 1.29.2: AItp accepts ground/minimap points within 1000 units of a valid
 * Town Hall, sets CURSOR_INPUT_MINIMAP_POINT without a cursor AoE splat, snaps to
 * the hall nearest the clicked point (not caster), and rejects points > 1000 away. */
TEST(wc3_teleport_targeting, aitp_ground_and_minimap_point_snap_to_nearest_townhall) {
    tpFix_t f = tp_setup();
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    edict_t *hero = tp_hero(0, -800, 0, "AInv");
    edict_t *hall_west = tp_unit(MAKEFOURCC('h','t','o','w'), 0, -1000, 0, true);
    edict_t *hall_east = tp_unit(MAKEFOURCC('h','t','o','w'), 0, 1000, 0, true);
    edict_t *scroll = tp_give(hero, MAKEFOURCC('s','t','w','p'));
    (void)hall_west;

    G_SelectEntity(clent->client, hero);
    cstring_t inv0[] = { "inventory", "0" };
    G_ClientCommand(clent, 2, inv0);
    T_ASSERT(clent->client->menu.on_entity_selected != NULL);
    T_ASSERT(clent->client->menu.on_location_selected != NULL);
    UI_UpdateCursorPresentation(clent->client);
    T_ASSERT((clent->client->ps.stats[UI_PLAYERSTAT_CURSOR_FLAGS] & CURSOR_INPUT_MINIMAP_POINT) != 0);
    T_ASSERT((clent->client->ps.stats[UI_PLAYERSTAT_CURSOR_FLAGS] & CURSOR_INPUT_LOCATION_POINT) == 0);

    /* Click > 1000 away from both halls: refused, target mode stays open. */
    cstring_t pt_far[] = { "point", "0", "1500" };
    G_ClientCommand(clent, 3, pt_far);
    T_ASSERT(!S_UnitInvulnerable(hero));
    T_ASSERT(clent->client->menu.on_location_selected != NULL);

    /* Click at (200, 0): 800 from hall_east (<=1000), 1200 from hall_west (>1000). */
    cstring_t pt_east[] = { "point", "200", "0" };
    G_ClientCommand(clent, 3, pt_east);
    T_ASSERT(S_UnitInvulnerable(hero));
    T_EQ(G_ItemCharges(scroll), 2u); /* Charge not yet spent at channel start. */

    level.time = 6000;
    G_RunEntities();
    T_ASSERT(Vector2_distance(&hero->s.origin2, &hall_east->s.origin2) < 200.0f);
    T_ASSERT(!S_UnitInvulnerable(hero));
    T_EQ(G_ItemCharges(scroll), 1u);

    /* Scripted UnitUseItemPoint snaps to hall_west too. */
    spellTarget_t pt_west = MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = { -900, 50 });
    T_ASSERT(G_OrderUseItem(hero, scroll, &pt_west));
    level.time = 11000;
    G_RunEntities();
    T_ASSERT(Vector2_distance(&hero->s.origin2, &hall_west->s.origin2) < 200.0f);
    tp_teardown(&f);
}

/* Retail 1.29.2: AItp checks UNIT_TYPE_TOWNHALL (UnitBalance.type / UnitAddType /
 * UnitRemoveType), rejects incomplete halls, allows allied halls, rejects direct
 * clicks on non-halls without snapping, and combines targs with UNIT_TYPE_TOWNHALL. */
TEST(wc3_teleport_targeting, aitp_classification_custom_utyp_incomplete_ally_and_targs) {
    tpFix_t f = tp_setup();
    edict_t *hero = tp_hero(0, -900, 0, "AInv");
    edict_t *scroll = tp_give(hero, MAKEFOURCC('s','t','w','p'));
    edict_t *custom_bar = tp_unit(MAKEFOURCC('h','0','0','0'), 0, 900, 0, true); /* utyp=townhall, buffType=factory */
    edict_t *plain_bar = tp_unit(MAKEFOURCC('h','b','a','r'), 0, 900, 600, true);
    edict_t *removed_hall = tp_unit(MAKEFOURCC('h','t','o','w'), 0, 0, 900, true);
    edict_t *incomp_hall = tp_unit(MAKEFOURCC('h','t','o','w'), 0, -900, 900, true);
    edict_t *ally_hall = tp_unit(MAKEFOURCC('h','t','o','w'), 1, 0, -900, true);
    edict_t *foot = tp_unit(MAKEFOURCC('h','f','o','o'), 0, 500, -900, false);

    removed_hall->script_unit_types_removed |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    G_AddConstruction(incomp_hall);

    /* Direct click on plain Barracks or UnitRemoveType hall or incomplete hall: rejected. */
    T_ASSERT(!G_OrderUseItem(hero, scroll, &MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = plain_bar)));
    T_ASSERT(!G_OrderUseItem(hero, scroll, &MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = removed_hall)));
    T_ASSERT(!G_OrderUseItem(hero, scroll, &MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = incomp_hall)));
    T_ASSERT(!G_OrderUseItem(hero, scroll, &MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = { -900, 900 })));

    /* Custom utyp=townhall Barracks (h000) is valid. */
    T_ASSERT(G_OrderUseItem(hero, scroll, &MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = { 850, 0 })));
    level.time = 6000;
    G_RunEntities();
    T_ASSERT(Vector2_distance(&hero->s.origin2, &custom_bar->s.origin2) < 200.0f);

    /* Allied Town Hall is accepted via point snap. */
    T_ASSERT(G_OrderUseItem(hero, scroll, &MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = { 50, -900 })));
    level.time = 11000;
    G_RunEntities();
    T_ASSERT(Vector2_distance(&hero->s.origin2, &ally_hall->s.origin2) < 200.0f);

    /* Custom w3a AItp alias A0tp (targs=ground,vuln,invu,player) requires BOTH targs AND UNIT_TYPE_TOWNHALL. */
    edict_t *scroll_ground = tp_give(hero, MAKEFOURCC('I','0','t','p'));
    edict_t *scroll_stock = tp_give(hero, MAKEFOURCC('s','t','w','p'));
    T_ASSERT(!G_OrderUseItem(hero, scroll_ground, &MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = foot)));
    foot->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    /* Stock AItp (targs=structure) still rejects ground Footman even with UNIT_TYPE_TOWNHALL. */
    T_ASSERT(!G_OrderUseItem(hero, scroll_stock, &MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = foot)));
    /* Custom ground A0tp accepts Footman with UNIT_TYPE_TOWNHALL. */
    T_ASSERT(G_OrderUseItem(hero, scroll_ground, &MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = foot)));
    level.time = 13000;
    G_RunEntities();
    T_ASSERT(Vector2_distance(&hero->s.origin2, &foot->s.origin2) < 200.0f);
    tp_teardown(&f);
}

/* Retail 1.29.2: AItp does not pause the destination Town Hall, cannot be cancelled
 * by stop/move orders, and refunds (does not consume) its charge if the hall dies mid-channel. */
TEST(wc3_teleport_targeting, aitp_uninterruptible_hall_unpaused_and_charge_refunded_on_hall_death) {
    tpFix_t f = tp_setup();
    edict_t *hero = tp_hero(0, -1000, 0, "AInv");
    edict_t *hall = tp_unit(MAKEFOURCC('h','t','o','w'), 0, 1000, 0, true);
    edict_t *scroll = tp_give(hero, MAKEFOURCC('s','t','w','p'));

    T_ASSERT(G_OrderUseItem(hero, scroll, &MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = hall)));
    T_ASSERT(S_UnitInvulnerable(hero));
    T_ASSERT(!G_UnitHasFlag(hall, UNIT_FLAG_PAUSED));
    T_EQ(G_ItemCharges(scroll), 2u);

    /* Stop and Move during AItp channel do not interrupt it. */
    unit_issueimmediateorder(hero, "stop");
    T_ASSERT(!unit_issue_point_order(hero, "move", &MAKE(pointOrderParams_t, .point = &(vec2_t){ -500, 0 })));
    level.time = 3000;
    G_RunEntities();
    T_ASSERT(S_UnitInvulnerable(hero));
    T_EQ(G_ItemCharges(scroll), 2u);

    /* Killing the destination hall mid-channel aborts AItp without spending the charge. */
    hall->health.value = 0.0f;
    hall->svflags |= SVF_DEADMONSTER;
    level.time = 3100;
    G_RunEntities();
    T_ASSERT(!S_UnitInvulnerable(hero));
    T_ASSERT(Vector2_distance(&hero->s.origin2, &hall->s.origin2) > 1000.0f);
    T_EQ(G_ItemCharges(scroll), 2u);
    tp_teardown(&f);
}

/* Retail 1.29.2: AHmt and AImt snap ground points within 1000 to nearest valid
 * non-self ground/structure target, reject flying targets even with custom air targs,
 * and perishable AImt consumes its charge only on completion (not on stop cancel). */
TEST(wc3_teleport_targeting, ahmt_and_aimt_point_snap_self_snap_air_reject_and_charge_timing) {
    tpFix_t f = tp_setup();
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    edict_t *am = tp_hero(0, -1500, 0, "AInv,AHmt");
    edict_t *ally = tp_unit(MAKEFOURCC('h','f','o','o'), 0, 1000, 0, false);
    edict_t *enemy = tp_unit(MAKEFOURCC('h','f','o','o'), 2, 1000, -500, false);
    edict_t *flyer = tp_unit(MAKEFOURCC('h','g','r','y'), 0, 1000, 500, false);
    flyer->targtype = TARG_AIR;
    flyer->aiflags |= AI_FLYING;

    /* AHmt ground-point order near enemy skips enemy and snaps to ally within 1000. */
    T_ASSERT(S_IssuePointTargetSpell(am, MAKEFOURCC('A','H','m','t'), &(vec2_t){ 1000, -450 }));
    level.time = 4000;
    G_RunEntities();
    T_ASSERT(Vector2_distance(&am->s.origin2, &ally->s.origin2) < 200.0f);

    /* AHmt ground-point order > 1000 from any valid non-self target is rejected. */
    level.time = 30000; /* past 20s cooldown */
    T_ASSERT(!S_IssuePointTargetSpell(am, MAKEFOURCC('A','H','m','t'), &(vec2_t){ -1500, -1500 }));
    /* Direct click on enemy or air unit is rejected. */
    T_ASSERT(!S_IssueUnitTargetSpell(am, MAKEFOURCC('A','H','m','t'), enemy));
    T_ASSERT(!S_IssueUnitTargetSpell(am, MAKEFOURCC('A','H','m','t'), flyer));

    /* Self-targeting AHmt skips self and snaps to nearest other valid unit within 1000. */
    am->s.origin2 = (vec2_t){ 200, 0 };
    T_ASSERT(S_CastUnitTargetSpell(am, MAKEFOURCC('A','H','m','t'), am));
    level.time = 33000;
    G_RunEntities();
    T_ASSERT(Vector2_distance(&am->s.origin2, &ally->s.origin2) < 200.0f);

    /* Staff of Teleportation (stel / AImt): sets minimap cursor flag, snaps point,
     * keeps charge on stop cancel, consumes charge on completion. */
    edict_t *pal = tp_hero(0, -1000, 0, "AInv");
    edict_t *staff = tp_give(pal, MAKEFOURCC('s','t','e','l'));
    G_SelectEntity(clent->client, pal);
    cstring_t inv0[] = { "inventory", "0" };
    G_ClientCommand(clent, 2, inv0);
    UI_UpdateCursorPresentation(clent->client);
    T_ASSERT((clent->client->ps.stats[UI_PLAYERSTAT_CURSOR_FLAGS] & CURSOR_INPUT_MINIMAP_POINT) != 0);
    G_CancelTargetMode(clent);

    T_ASSERT(G_OrderUseItem(pal, staff, &MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = { 900, 0 })));
    T_EQ(G_ItemCharges(staff), 2u);
    S_SpellCancelChannel(pal);
    T_EQ(G_ItemCharges(staff), 2u); /* Cancelled channel keeps charge. */

    level.time = 130000; /* past 90s cooldown */
    T_ASSERT(G_OrderUseItem(pal, staff, &MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = { 900, 0 })));
    T_EQ(G_ItemCharges(staff), 2u);
    level.time = 133000;
    G_RunEntities();
    T_ASSERT(Vector2_distance(&pal->s.origin2, &ally->s.origin2) < 200.0f);
    T_EQ(G_ItemCharges(staff), 1u);

    /* #3063: the staff on its own user goes nowhere, where the Archmage's spell on himself snaps to the unit nearby. */
    level.time = 240000;
    T_ASSERT(!G_OrderUseItem(pal, staff, &MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = pal)));

    /* Custom AImt with air targs still rejects flying targets (retail 1.29.2). */
    edict_t *air_staff = tp_give(pal, MAKEFOURCC('I','0','m','t'));
    T_ASSERT(!G_OrderUseItem(pal, air_staff, &MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = flyer)));
    T_ASSERT(!G_OrderUseItem(pal, air_staff, &MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = { 1000, 500 })));
    tp_teardown(&f);
}

/* Retail 1.29.2: ANpr and ANsa reject self-targeting, pick highest-tier Town Hall
 * breaking ties by nearest distance, recognize custom utyp=townhall halls, and
 * support custom w3a aliases of ANsa. */
TEST(wc3_teleport_targeting, anpr_and_ansa_townhall_tier_nearest_custom_utyp_and_no_self) {
    tpFix_t f = tp_setup();
    edict_t *hero = tp_hero(0, -900, 0, "AInv");
    edict_t *f1 = tp_unit(MAKEFOURCC('h','f','o','o'), 0, -850, 0, false);
    edict_t *hall_first = tp_unit(MAKEFOURCC('h','t','o','w'), 0, 0, 0, true);
    edict_t *hall_near = tp_unit(MAKEFOURCC('h','t','o','w'), 0, -1000, 0, true);
    edict_t *spre = tp_give(hero, MAKEFOURCC('s','p','r','e'));

    /* Reject self-target and ground point. */
    T_ASSERT(!G_OrderUseItem(hero, spre, &MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = hero)));
    T_ASSERT(!G_OrderUseItem(hero, spre, &MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = { -850, 0 })));

    /* Equal tier (two htow): nearest hall (-1000,0) wins over earlier-created (0,0). */
    T_ASSERT(G_OrderUseItem(hero, spre, &MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = f1)));
    T_ASSERT(Vector2_distance(&f1->s.origin2, &hall_near->s.origin2) < 200.0f);
    (void)hall_first;

    /* Higher tier (hkee, terminal in test fixture HumanUnitFunc.txt) beats closer htow. */
    edict_t *keep = tp_unit(MAKEFOURCC('h','k','e','e'), 0, 900, 900, true);
    f1->s.origin2 = (vec2_t){ -850, 0 };
    level.time = 40000;
    T_ASSERT(G_OrderUseItem(hero, spre, &MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = f1)));
    T_ASSERT(Vector2_distance(&f1->s.origin2, &keep->s.origin2) < 200.0f);

    /* Remove stock halls; custom utyp=townhall Barracks (h000) works for custom ANsa alias A0sa. */
    G_FreeEdict(hall_first); G_FreeEdict(hall_near); G_FreeEdict(keep);
    edict_t *custom_bar = tp_unit(MAKEFOURCC('h','0','0','0'), 0, -900, 900, true);
    edict_t *sanc = tp_give(hero, MAKEFOURCC('I','0','s','a'));
    f1->s.origin2 = (vec2_t){ -850, 0 };
    f1->health.value = 100.0f;
    T_ASSERT(!G_OrderUseItem(hero, sanc, &MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = hero)));
    T_ASSERT(G_OrderUseItem(hero, sanc, &MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = f1)));
    T_ASSERT(Vector2_distance(&f1->s.origin2, &custom_bar->s.origin2) < 200.0f);
    T_EQ(G_UnitStatusLevel(f1, MAKEFOURCC('B','N','s','a')), 1u);
    float const hp_after_first = f1->health.value;
    level.time += 1000;
    S_RunAbilityUpdates(f1);
    T_ASSERT(f1->health.value > hp_after_first);
    tp_teardown(&f);
}

/* Retail 1.29.2: AUds (Diamond of Summoning) sets minimap cursor flag, rejects
 * empty ground without starting cooldown, and summons only own units. */
TEST(wc3_teleport_targeting, auds_rejects_empty_ground_and_sets_minimap_point) {
    tpFix_t f = tp_setup();
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    edict_t *hero = tp_hero(0, -1000, 0, "AInv");
    edict_t *own = tp_unit(MAKEFOURCC('h','f','o','o'), 0, 1000, 0, false);
    edict_t *ally = tp_unit(MAKEFOURCC('h','f','o','o'), 1, 1000, 50, false);
    edict_t *dsum = tp_give(hero, MAKEFOURCC('d','s','u','m'));

    G_SelectEntity(clent->client, hero);
    cstring_t inv0[] = { "inventory", "0" };
    G_ClientCommand(clent, 2, inv0);
    UI_UpdateCursorPresentation(clent->client);
    T_ASSERT((clent->client->ps.stats[UI_PLAYERSTAT_CURSOR_FLAGS] & CURSOR_INPUT_MINIMAP_POINT) != 0);
    G_CancelTargetMode(clent);

    /* Empty ground rejected; cooldown stays ready. */
    T_ASSERT(!G_OrderUseItem(hero, dsum, &MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = { 0, -1500 })));
    T_ASSERT(S_SpellCooldownReady(hero, MAKEFOURCC('A','U','d','s')));

    /* Point near own unit succeeds and pulls own unit, leaving ally behind. */
    T_ASSERT(G_OrderUseItem(hero, dsum, &MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = { 1000, 0 })));
    T_ASSERT(Vector2_distance(&own->s.origin2, &hero->s.origin2) < 300.0f);
    T_ASSERT(Vector2_distance(&ally->s.origin2, &hero->s.origin2) > 1000.0f);
    tp_teardown(&f);
}
#endif
