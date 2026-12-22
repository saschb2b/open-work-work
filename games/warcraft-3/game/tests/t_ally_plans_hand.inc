/* What an ally has in the hand, an armed order, an item or a structure, and that it goes with what put it there. */
#include "units/stock.h"

/* What the machines were last sent for their own cursors. */
static struct {
    int32_t message;
    float area;              /* the circle's radius, world units */
    entityState_t structure; /* the held building */
} apl_own;
static void (*apl_old_write)(pfWriteType_t, void const *);

static void apl_write(pfWriteType_t type, void const *value) {
    if (type == PF_BYTE) apl_own.message = *(int32_t const *)value;
    else if (type == PF_FLOAT && apl_own.message == svc_cursor_splat) apl_own.area = *(float const *)value, apl_own.message = 0;
    else if (type == PF_ENTITY && apl_own.message == svc_cursor) apl_own.structure = *(entityState_t const *)value;
    apl_old_write(type, value);
}

static void apl_spy(bool on) {
    if (on) memset(&apl_own, 0, sizeof(apl_own)), apl_old_write = gi.Write;
    gi.Write = on ? apl_write : apl_old_write;
}

/* A ping about to be given is not shown beforehand, as every ally gets the ping itself. */
TEST(wc3_ally_plans, a_ping_about_to_be_given_shows_the_hand) {
    stbIniCache_t const skin = game.config.map_skin;
    apl_world();
    game.config.map_skin = (stbIniCache_t){ 0 };
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.map_skin, "[CustomSkin]\nTeamColors=7\nTeamColor=TestUI\\Textures\\swatch\n"));
    apl_point(2, 100, 100);
    G_ClientCommand(g_edicts + 2, 1, (cstring_t[]){ "signal" });
    apl_run(1);
    T_EQ(game.clients[2].ps.stats[UI_PLAYERSTAT_CURSOR_INTERACTION], WC3_POINTER_SIGNALING);
    T_EQ(apl_seen(0).pointers[0].interaction, WC3_POINTER_IDLE);
    G_ClientCommand(g_edicts + 2, 1, (cstring_t[]){ "cancel" });
    Stb_IniCacheFree(&game.config.map_skin), game.config.map_skin = skin;
}

/* The icon is looked up as the arming player's own card shows it, in the middle of writing somebody's interface, whose
 * player stays the one it is written for. */
TEST(wc3_ally_plans, looking_up_an_icon_leaves_the_interface_with_its_player) {
    gameClient_t *const old = ui_current_client;
    apl_world(), apl_see(0, false);
    G_SelectEntity(game.clients + 2, apl_unit(2, 0, 0));
    apl_button(2, "CmdAttack");
    apl_see(0, true), G_RunAllyPlans(false);
    UI_SetCurrentClient(game.clients + 1);
    G_PlanCursor(game.clients + 2);
    T_ASSERT(ui_current_client == game.clients + 1);
    UI_SetCurrentClient(old);
    apl_point(2, 100, 100), apl_run(1);
    T_STREQ(apl_image(apl_seen(0).pointers[0].icon), APL_ART);
}

/* Cloud and two of a map's copies of it, A000 with a circle and an icon of its own and A001 with an area that takes in
 * any map; a ward and a bolt; a Tiny Barracks, Root, six slots whose items can be used and a shop that sells to a unit
 * the player picks. */
static char const apl_abilities[] =
    "ID;PWXL;N;E\nB;X12;Y10;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataC1\"\nC;X9;K\"DataE1\"\nC;X10;K\"UnitID1\"\nC;X11;K\"Dur1\"\nC;X12;K\"DataB1\"\n"
    "C;X1;Y2;K\"Aclf\"\nC;X2;K\"Aclf\"\nC;X3;K1\nC;X4;K\"vuln,invu,structure\"\nC;X5;K1000\nC;X6;K300\n"
    "C;X1;Y3;K\"A000\"\nC;X2;K\"Aclf\"\nC;X3;K1\nC;X4;K\"vuln,invu,structure\"\nC;X5;K1000\nC;X6;K450\n"
    "C;X1;Y4;K\"A001\"\nC;X2;K\"Aclf\"\nC;X3;K1\nC;X4;K\"vuln,invu,structure\"\nC;X5;K1000\nC;X6;K99999\n"
    "C;X1;Y5;K\"Ahwd\"\nC;X2;K\"Ahwd\"\nC;X3;K1\nC;X4;K\"ground\"\nC;X5;K600\nC;X6;K200\nC;X10;K\"hfoo\"\nC;X11;K30\n"
    "C;X1;Y6;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K1\nC;X4;K\"ground,enemy\"\nC;X5;K600\n"
    "C;X1;Y7;K\"AIbl\"\nC;X2;K\"AIbl\"\nC;X3;K1\nC;X4;K\"ground\"\nC;X5;K600\nC;X10;K\"hbar\"\nC;X11;K3\n"
    "C;X1;Y8;K\"Aroo\"\nC;X2;K\"Aroo\"\nC;X3;K1\nC;X11;K2\n"
    "C;X1;Y9;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K1\nC;X7;K6\nC;X8;K1\nC;X9;K1\n"
    "C;X1;Y10;K\"Aneu\"\nC;X2;K\"Aneu\"\nC;X3;K1\nC;X7;K450\nC;X8;K1\nC;X12;K1\nE\n";

/* apl_pack's Hero again, knowing `spells` and with an item that casts `item`, both out of the list above. */
static aplPack_t apl_kit(cstring_t spells, cstring_t item) {
    static UnitAbilities_t known;
    static ItemData_t data;
    aplPack_t kit = { .rows = parse_slk_string(apl_abilities) };
    known = (UnitAbilities_t){ .abilList = spells }, data = (ItemData_t){ .abilList = item, .uses = 2, .usable = true };
    kit.old = G_SetSLKRows("AbilityData", kit.rows);
    T_ASSERT(G_TestPushAbilityConfig("[Aclf]\nOrder=cloudoffog\nArt=" APL_ART "\n[A000]\nOrder=cloudoffog\nArt=" APL_SPELL_ART
                                     "\n[A001]\nOrder=cloudoffog\nArt=" APL_ART "\n[Ahwd]\nOrder=healingward\nArt=" APL_SPELL_ART
                                     "\n[AHtb]\nOrder=thunderbolt\nArt=" APL_ART "\n[stwp]\nArt=" APL_ITEM_ART "\n"));
    apl_world();
    kit.hero = apl_unit(2, 0, 0), kit.hero->data.UnitAbilities = &known;
    kit.hero->health.value = kit.hero->health.max_value = kit.hero->mana.value = kit.hero->mana.max_value = 500;
    kit.item = alloc_test_unit(MAKEFOURCC('s','t','w','p'), 0, 0);
    kit.item->targtype = TARG_ITEM, kit.item->data.ItemData = &data;
    G_AddItem(kit.item);
    G_GetItem(kit.item)->inventory_slot = -1, G_GetItem(kit.item)->in_world = true, G_GetItem(kit.item)->charges = 2;
    T_ASSERT(G_AddItemToSlot(kit.hero, kit.item, 0));
    G_SelectEntity(game.clients + 2, kit.hero);
    apl_point(2, 100, 100);
    return kit;
}

/* One registry row serves every spell made from it: the icon and the circle are those of the one clicked. A circle wider
 * than the record can say is the widest it can: cut to its 16 bits a map's 99999 would be 34463, and 65600 only 64. */
TEST(wc3_ally_plans, a_maps_copy_of_a_spell_shows_its_own_icon) {
    aplPack_t const kit = apl_kit("AInv,Aclf,A000,A001", "Aclf");
    apl_button(2, "A000"), apl_run(1);
    T_STREQ(apl_image(apl_seen(0).pointers[0].icon), APL_SPELL_ART);
    T_EQ(apl_seen(0).pointers[0].area_radius, 450);
    apl_button(2, "CmdCancel"), apl_button(2, "A001"), apl_run(1);
    T_EQ(apl_seen(0).pointers[0].area_radius, UINT16_MAX);
    apl_unpack(&kit);
}

/* A ward's spell names a unit as a Tiny Structure does, but the caster holds nothing: its crosshair and icon show. */
TEST(wc3_ally_plans, a_spell_that_summons_shows_no_structure) {
    aplPack_t const kit = apl_kit("AInv,Ahwd", "Aclf");
    aplSeen_t seen;
    apl_button(2, "Ahwd"), apl_run(1);
    seen = apl_seen(0);
    T_EQ(seen.count.pointers, 1); T_EQ(seen.count.ghosts, 0);
    T_NE(seen.pointers[0].model, 0); T_EQ(seen.pointers[0].interaction, WC3_POINTER_TARGETING);
    T_STREQ(apl_image(seen.pointers[0].icon), APL_SPELL_ART);
    apl_unpack(&kit);
}

/* A shop's Select User aims without an order of a unit's behind it, so its crosshair carries no icon. It would carry that
 * of the last command the player gave, if that one's name outlived it, or its icon: an order that is over is still shown
 * for half a second, and the crosshair may be there sooner. */
TEST(wc3_ally_plans, a_shops_crosshair_carries_no_earlier_orders_icon) {
    static UnitProfile_t const wares = { .sellItems = "spro" };
    static UnitAbilities_t const merchant = { .abilList = "Aneu" };
    FOR_LOOP(at_once, 2) {
        aplPack_t const kit = apl_kit("AInv,Aclf", "Aclf");
        edict_t *shop = alloc_test_unit(MAKEFOURCC('n','g','m','e'), 64, 0);

        shop->s.player = PLAYER_NEUTRAL_PASSIVE, shop->spawn_time = G_Time() - SHOP_OPEN_DELAY - 1;
        shop->data.UnitProfile = &wares, shop->data.UnitAbilities = &merchant;
        apl_button(2, "Aclf"), apl_run(1);
        T_STREQ(apl_image(apl_seen(0).pointers[0].icon), APL_ART);
        apl_button(2, "CmdCancel"), apl_run(at_once ? 0 : 10);
        G_DeselectEntity(game.clients + 2, kit.hero), G_SelectEntity(game.clients + 2, shop);
        apl_button(2, SHOP_SELECT_USER_COMMAND), apl_run(1);
        T_EQ(apl_seen(0).pointers[0].interaction, WC3_POINTER_TARGETING);
        T_EQ(apl_seen(0).pointers[0].icon, 0);
        apl_button(2, "CmdCancel"), G_DeselectEntity(game.clients + 2, shop);
        apl_unpack(&kit);
    }
}

/* What the ally sees of a structure of `type` that player 2 holds at 100,100: the structure on the grid under the name,
 * without a hand and without the icon of the command that took it up. */
static void apl_expect_held(uint32_t type) {
    vec2_t at = { 100, 100 };
    aplSeen_t const seen = apl_seen(0);
    G_SnapBuildingPoint(type, &at);
    T_EQ(seen.count.pointers, 1); T_EQ(seen.count.ghosts, 1);
    T_EQ(seen.pointers[0].model, 0); T_EQ(seen.pointers[0].icon, 0);
    T_ASSERT(apl_named(seen.pointers, "Cem"));
    T_EQ(seen.ghosts[0].model, G_UnitModel(G_UnitUI(type)));
    T_EQ(seen.ghosts[0].x, (int16_t)at.x); T_EQ(seen.ghosts[0].y, (int16_t)at.y);
}

/* Structures come into the hand in two more ways than from a builder's menu: from an item, and as an Ancient about to
 * root, which is the structure itself. */
TEST(wc3_ally_plans, a_tiny_structure_and_an_ancient_show_the_structure) {
    aplPack_t kit = apl_kit("AInv", "AIbl");
    ancientRoot_t *root;
    G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "inventory", "0" }), apl_run(1);
    T_EQ(game.clients[2].menu.ability_item, kit.item);
    apl_expect_held(APL_BARRACKS);
    apl_unpack(&kit);

    kit = apl_kit("AInv,Aroo", "AIbl");
    kit.hero->class_id = kit.hero->s.class_id = APL_BARRACKS; /* the fixture has no Ancient's row */
    root = G_AddAncientRoot(kit.hero);
    root->ability = MAKEFOURCC('A','r','o','o'), root->unit_type = APL_BARRACKS, root->mode = ANCIENT_UPROOTED;
    apl_button(2, "Aroo"), apl_run(1);
    T_ASSERT(S_AncientRootPlacing(game.clients + 2));
    apl_expect_held(APL_BARRACKS);
    apl_unpack(&kit);
}

/* An ally sees the structure as its player's own cursor has it, in the hand and on the site it was ordered to: the same
 * model, size and direction, standing in the pose it will stand in, which is not the first frame of every model. */
TEST(wc3_ally_plans, a_structure_looks_as_on_its_players_own_screen) {
    UnitUI_t *type = (UnitUI_t *)G_UnitUI(APL_BARRACKS);
    cstring_t const old_model = type->modelFile;
    aplSeen_t seen;

    type->modelFile = "Buildings\\Other\\ElvenFishVillageBuilding0\\ElvenFishVillageBuilding0.mdx"; /* stands from 4167 on */
    apl_world(), apl_spy(true), apl_builder(), apl_spy(false);
    G_ClientCommand(g_edicts + 2, 4, (cstring_t[]){ "point", "64", "64", "queue" });
    apl_point(2, 300, 200), apl_run(1);
    seen = apl_seen(0);
    T_EQ(apl_own.structure.frame, 4167);
    T_EQ(seen.count.ghosts, 2);
    FOR_LOOP(i, 2) {
        T_EQ(seen.ghosts[i].model, apl_own.structure.model); T_EQ(seen.ghosts[i].frame, apl_own.structure.frame);
        T_FEQ(seen.ghosts[i].scale, apl_own.structure.scale, 0.001f); T_FEQ(seen.ghosts[i].angle, apl_own.structure.angle, 0.001f);
    }
    type->modelFile = old_model;
}

/* A structure that is built on another one, as a Haunted Gold Mine on the mine, goes where that one stands, wherever in
 * its cell the pointer is. */
TEST(wc3_ally_plans, a_structure_built_on_a_mine_stands_on_the_mine) {
    static UnitData_t const ground = { .canBuildOn = true };
    UnitData_t *type = (UnitData_t *)G_UnitData(APL_BARRACKS);
    bool const old = type->isBuildOn;
    edict_t *mine;
    type->isBuildOn = true;
    apl_world(), apl_builder();
    mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 210, 130);
    mine->data.UnitData = &ground, mine->s.flags |= EF_BUILDING;
    apl_point(2, 190, 150), apl_run(1);
    T_EQ(apl_seen(0).ghosts[0].x, 210); T_EQ(apl_seen(0).ghosts[0].y, 130);
    type->isBuildOn = old;
}

/* A structure put away stays away: the next order aims with the crosshair and its own icon, not with the structure. */
TEST(wc3_ally_plans, a_structure_put_away_is_not_in_the_next_orders_hand) {
    aplSeen_t seen;
    apl_world(), apl_builder();
    apl_point(2, 100, 100), apl_run(1);
    T_EQ(apl_seen(0).count.ghosts, 1);
    apl_button(2, "CmdCancel"), apl_run(1), apl_button(2, "CmdAttack"), apl_run(1);
    seen = apl_seen(0);
    T_EQ(seen.count.pointers, 1); T_EQ(seen.count.ghosts, 0);
    T_NE(seen.pointers[0].model, 0); T_EQ(seen.pointers[0].interaction, WC3_POINTER_TARGETING);
    T_STREQ(apl_image(seen.pointers[0].icon), APL_ART);
}

/* An order is shown for half a second after its click. A structure needs none of that: it stands on as an ordered one, and
 * a viewer who sees orders but no cursors has no use for the empty hand, whatever was armed a moment before. */
TEST(wc3_ally_plans, a_placed_structure_leaves_no_hand_behind) {
    aplSeen_t seen;
    apl_world(), apl_choose(0, "cl_ally_cursors", false);
    apl_builder(), apl_point(2, 64, 64), apl_run(1);
    apl_button(2, "CmdAttack"), apl_run(1);
    T_EQ(apl_seen(0).count.pointers, 1); T_EQ(apl_seen(0).count.ghosts, 0);
    build_menu_selectlocation(g_edicts + 2, APL_BARRACKS), apl_run(1);
    T_EQ(apl_seen(0).count.pointers, 1); T_EQ(apl_seen(0).count.ghosts, 1);
    G_ClientCommand(g_edicts + 2, 3, (cstring_t[]){ "point", "64", "64" }), apl_run(1);
    seen = apl_seen(0);
    T_NULL(game.clients[2].menu.on_location_selected);
    T_EQ(seen.count.pointers, 0); T_EQ(seen.count.ghosts, 1);
}

/* Its place is looked for once a tick, for all who see it, and again in the next one: it goes where the pointer goes. */
TEST(wc3_ally_plans, a_structure_in_hand_moves_with_its_pointer) {
    static vec2_t const places[] = { { 100, 100 }, { 900, -300 }, { -500, 700 } };
    apl_world(), apl_builder();
    FOR_LOOP(i, sizeof(places) / sizeof(*places)) {
        vec2_t at = places[i];
        aplSeen_t seen;
        apl_point(2, at.x, at.y), apl_run(1);
        G_SnapBuildingPoint(APL_BARRACKS, &at);
        seen = apl_seen(0);
        T_EQ(seen.count.ghosts, 1);
        T_EQ(seen.ghosts[0].x, (int16_t)at.x); T_EQ(seen.ghosts[0].y, (int16_t)at.y);
    }
}

/* A structure in hand goes with the pointer that holds it, and comes back with it. */
TEST(wc3_ally_plans, a_structure_in_hand_fades_with_its_pointer) {
    uint8_t whole, fading;
    apl_world(), apl_builder();
    apl_point(2, 100, 100), apl_run(1);
    whole = apl_seen(0).ghosts[0].alpha;
    apl_leave(2), apl_run(1);
    fading = apl_seen(0).ghosts[0].alpha;
    T_ASSERT(whole && fading && fading < whole);
    apl_run(2);
    T_EQ(apl_seen(0).count.pointers, 0); T_EQ(apl_seen(0).count.ghosts, 0);
    T_EQ(apl_seen(0).count.marks, 1); /* the builder is still selected */
    apl_point(2, 100, 100), apl_run(1);
    T_EQ(apl_seen(0).ghosts[0].alpha, whole);
}

/* Attack Ground's circle goes with the order, also where something else ends it: another unit selected, Stop, or a Meat
 * Wagon's Get Corpse, which asks for no target. Only a spell cleared its area there, so the circle stayed under the
 * player's own cursor. */
TEST(wc3_ally_plans, an_area_goes_with_its_order) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    static cstring_t const ends[] = { NULL, "CmdStop", "Amel" };
    FOR_LOOP(i, 3) {
        edict_t *siege, *other;
        char number[8];
        apl_world();
        siege = apl_unit(2, 0, 0), siege->data.UnitWeapons = &weapons, other = apl_unit(2, 128, 0);
        siege->unit_state->attack1.type = ATK_SIEGE, siege->unit_state->attack1.weapon = WPN_ARTILLERY;
        siege->unit_state->attack1.areaSmall = 175;
        G_SelectEntity(game.clients + 2, siege);
        apl_spy(true);
        apl_point(2, 100, 100), apl_button(2, "CmdAttackGround"), apl_run(1);
        T_FEQ(apl_own.area, 175, 0.001f); T_EQ(apl_seen(0).pointers[0].area_radius, 175);
        snprintf(number, sizeof(number), "%u", (unsigned)other->s.number);
        if (ends[i]) apl_button(2, ends[i]);
        else G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "select", number });
        T_NULL(game.clients[2].menu.on_location_selected);
        T_FEQ(apl_own.area, 0, 0.001f);
        apl_run(10);
        T_EQ(apl_seen(0).count.pointers, 1);
        T_EQ(apl_seen(0).pointers[0].area, 0); T_EQ(apl_seen(0).pointers[0].area_radius, 0);
        apl_spy(false);
    }
}

/* While a spell is aimed the inventory still takes clicks: a right one picks the item up, a left one aims it. The spell
 * is over then, and its circle goes with it, under the player's own cursor and under the one the ally sees. */
TEST(wc3_ally_plans, an_item_taken_over_an_aimed_spell_takes_its_area_away) {
    static cstring_t const clicks[] = { "itemdrag", "inventory" };
    FOR_LOOP(i, 2) {
        aplPack_t const kit = apl_kit("AInv,Aclf", "AHtb");
        aplSeen_t seen;
        apl_spy(true);
        apl_button(2, "Aclf"), apl_run(1);
        T_FEQ(apl_own.area, 300, 0.001f); T_EQ(apl_seen(0).pointers[0].area_radius, 300);
        G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ clicks[i], "0" });
        T_FEQ(apl_own.area, 0, 0.001f);
        apl_run(10);
        seen = apl_seen(0);
        T_STREQ(apl_image(seen.pointers[0].icon), APL_ITEM_ART);
        T_EQ(seen.pointers[0].area, 0); T_EQ(seen.pointers[0].area_radius, 0);
        apl_spy(false);
        apl_unpack(&kit);
    }
}

/* The same for the building a Tiny item puts there: picked up instead of placed, the item is all there is in the hand. */
TEST(wc3_ally_plans, an_item_picked_up_takes_its_structure_out_of_the_hand) {
    aplPack_t const kit = apl_kit("AInv", "AIbl");
    aplSeen_t seen;
    apl_spy(true);
    G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "inventory", "0" }), apl_run(1);
    T_EQ(apl_own.structure.model, G_UnitModel(G_UnitUI(APL_BARRACKS))); T_EQ(apl_seen(0).count.ghosts, 1);
    G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "itemdrag", "0" });
    T_EQ(apl_own.structure.model, 0);
    apl_run(10);
    seen = apl_seen(0);
    T_EQ(seen.count.pointers, 1); T_EQ(seen.count.ghosts, 0);
    T_EQ(seen.pointers[0].interaction, WC3_POINTER_HOLDING);
    apl_spy(false);
    apl_unpack(&kit);
}

/* Two keys may be faster than the card that says the first order waits for its target: the second order opens over it,
 * and the first is over. Its circle or its building stayed under the second one's cursor, for the player and its allies,
 * and a click the second order has no use for still went to the first. */
TEST(wc3_ally_plans, an_order_opened_over_another_starts_with_an_empty_hand) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    aplPack_t const kit = apl_kit("AInv,A000", "AIbl");
    menu_t const *menu = &game.clients[2].menu;
    aplSeen_t seen;
    kit.hero->data.UnitWeapons = &weapons;
    kit.hero->unit_state->attack1.type = ATK_SIEGE, kit.hero->unit_state->attack1.weapon = WPN_ARTILLERY;
    kit.hero->unit_state->attack1.areaSmall = 175;
    apl_spy(true);

    apl_button(2, "A000");
    T_FEQ(apl_own.area, 450, 0.001f);
    apl_button(2, "CmdAttack"), apl_run(1);
    seen = apl_seen(0);
    T_FEQ(apl_own.area, 0, 0.001f); T_EQ(seen.pointers[0].area_radius, 0);
    T_STREQ(apl_image(seen.pointers[0].icon), APL_ART);

    T_NOT_NULL(menu->on_entity_selected);
    apl_button(2, "CmdAttackGround"), apl_run(1); /* takes a place, never a unit */
    T_NULL(menu->on_entity_selected); T_NOT_NULL(menu->on_location_selected);
    T_FEQ(apl_own.area, 175, 0.001f); T_EQ(apl_seen(0).pointers[0].area_radius, 175);

    G_ClientCommand(g_edicts + 2, 2, (cstring_t[]){ "inventory", "0" }), apl_run(1); /* a structure of its own stays */
    T_FEQ(apl_own.area, 0, 0.001f); T_EQ(apl_own.structure.model, G_UnitModel(G_UnitUI(APL_BARRACKS)));
    apl_expect_held(APL_BARRACKS);
    apl_button(2, "CmdAttack"), apl_run(1);
    T_EQ(apl_own.structure.model, 0); T_EQ(apl_seen(0).count.ghosts, 0);
    apl_spy(false);
    apl_unpack(&kit);

    apl_world(), apl_spy(true), apl_builder(), apl_point(2, 100, 100), apl_run(1);
    T_NE(apl_own.structure.model, 0); T_EQ(apl_seen(0).count.ghosts, 1);
    apl_button(2, "CmdAttack"), apl_run(1);
    T_EQ(apl_own.structure.model, 0); T_EQ(apl_seen(0).count.ghosts, 0);
    apl_spy(false);
}

/* While Shift is held Attack stays in the hand for the next click. A spell opened over it took that over: it was cast,
 * but stayed aimed. It is over with its click, whatever was open before. */
TEST(wc3_ally_plans, a_spell_opened_over_an_attack_is_over_with_its_click) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    menu_t const *menu = &game.clients[2].menu;
    FOR_LOOP(i, 2) {
        aplPack_t const kit = apl_kit("AInv,A000", "AHtb");
        kit.hero->data.UnitWeapons = &weapons;
        if (i) apl_button(2, "CmdAttack");
        T_EQ(menu->supports_order_queue, i);
        apl_button(2, "A000"), apl_run(1);
        T_EQ(apl_seen(0).pointers[0].area_radius, 450);
        G_ClientCommand(g_edicts + 2, 4, (cstring_t[]){ "point", "64", "64", "queue" });
        qc_expect_point(kit.hero, 64, 64);
        T_NULL(menu->on_location_selected);
        apl_run(10);
        T_EQ(apl_seen(0).count.pointers, 1);
        T_EQ(apl_seen(0).pointers[0].area_radius, 0); T_EQ(apl_seen(0).pointers[0].icon, 0);
        apl_unpack(&kit);
    }
}
