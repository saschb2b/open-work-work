#ifdef BZ_TESTS

#include "t_utils.h"

static char const ist_hint[] = "|cff808080Gegenstand auf dem Laden ablegen, um ihn zu verkaufen|r";
static char ist_tooltips[4][1024];
static cstring_t const ist_script =
    "globals\n item boots = null\n item loose = null\nendglobals\n"
    "function main takes nothing returns nothing\n"
    "  local group units = CreateGroup()\n"
    "  call GroupEnumUnitsOfPlayer(units, Player(0), null)\n"
    "  set boots = UnitItemInSlot(FirstOfGroup(units), 1)\n"
    "  call DestroyGroup(units)\n"
    "  set loose = CreateItem('bspd', 600.0, 0.0)\n"
    "endfunction\n"
    "function unpawnable takes nothing returns nothing\n"
    "  call SetItemPawnable(boots, false)\n"
    "endfunction\n"
    "function pawnable takes nothing returns nothing\n"
    "  call SetItemPawnable(boots, true)\n"
    "endfunction\n"
    "function change_loose takes nothing returns nothing\n"
    "  call SetItemPawnable(loose, false)\n"
    "  call BJassAssert(not IsItemPawnable(loose), \"Loose item's flag can change\")\n"
    "endfunction\n";

static void ist_capture(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    uint32_t slot;
    if (type != PF_UIFRAME || !frame || !frame->onclick || !frame->tooltip) return;
    if (sscanf(frame->onclick, "inventory %u", &slot) != 1 || slot >= sizeof(ist_tooltips) / sizeof(*ist_tooltips)) return;
    strlcpy(ist_tooltips[slot], frame->tooltip, sizeof(ist_tooltips[slot]));
}

static int ist_image(cstring_t name) { return name && *name ? 73 : 0; }
static void ist_unicast(edict_t *ent) { (void)ent; }

static void ist_expect(uint32_t slot, cstring_t title, cstring_t value, cstring_t description) {
    cstring_t const text = ist_tooltips[slot];
    cstring_t const cost = strstr(text, "<Icon,73>");
    cstring_t const hint = strstr(text, ist_hint);
    cstring_t const body = strstr(text, description);
    cstring_t const detail = strchr(text, UI_TOOLTIP_DETAIL_BEGIN);
    T_ASSERT(!strncmp(text, title, strlen(title)));
    T_NOT_NULL(body);
    T_NOT_NULL(detail);
    if (detail && body) T_ASSERT(detail < body);
    if (value) {
        T_NOT_NULL(cost);
        T_NOT_NULL(hint);
        if (cost) T_ASSERT(!strncmp(cost, value, strlen(value)));
        /* Enhanced Tooltips off removes the detail span. The name, price and hint stay visible. */
        if (cost && hint && detail) T_ASSERT(cost < hint && hint < detail);
    } else {
        T_NULL(cost);
        T_NULL(hint);
    }
}

TEST(wc3_inventory_sale_tooltip, localized_titles_and_pawn_values_are_authored_in_inventory) {
    static char const rows_text[] =
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"comment\"\nC;Y1;X3;K\"goldcost\"\n"
        "C;Y1;X4;K\"uses\"\nC;Y1;X5;K\"pawnable\"\n"
        "C;Y2;X1;K\"rat6\"\nC;X2;K\"Claws of Attack +6\"\nC;X3;K125\nC;X4;K0\nC;X5;K1\n"
        "C;Y3;X1;K\"bspd\"\nC;X2;K\"Boots of Speed\"\nC;X3;K250\nC;X4;K0\nC;X5;K1\n"
        "C;Y4;X1;K\"cnob\"\nC;X2;K\"Circlet of Nobility\"\nC;X3;K175\nC;X4;K0\nC;X5;K1\n"
        "C;Y5;X1;K\"hslv\"\nC;X2;K\"Healing Salve\"\nC;X3;K100\nC;X4;K3\nC;X5;K1\nE\n";
    static char const profiles[] =
        "[rat6]\nName=Klauen des Angriffs +6\nArt=Claws.blp\nUbertip=Erhöht den Angriffsschaden um 6.\n"
        "[bspd]\nName=Stiefel der Geschwindigkeit\nArt=Boots.blp\nUbertip=Erhöht die Bewegungsgeschwindigkeit.\n"
        "[cnob]\nArt=Circlet.blp\nUbertip=Erhöht die Attribute.\n"
        "[hslv]\nArt=Salve.blp\nUbertip=Heilt über Zeit.\n";
    static UnitAbilities_t const pack = { .abilList = "AInv", .heroAbilList = "" };
    uint32_t const ids[] = { FS_SLKKey("rat6"), FS_SLKKey("bspd"), FS_SLKKey("cnob"), FS_SLKKey("hslv") };
    unitModification_t mod = { .modID = MAKEFOURCC('u','n','a','m'), .type = mod_string, .data = "Stiefel des Boten" };
    unitData_t override = { .originalUnitID = ids[1], .numbeOfModifications = 1, .modifications = &mod };
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    int (*old_image)(cstring_t) = game_test_media.ImageIndex;
    stbIniCache_t old_skin = game.config.map_skin, old_misc = game.config.misc;
    slkTestData_t *rows = parse_slk_string(rows_text), *old_items = G_SetSLKRows("ItemData", rows);
    edict_t *viewer = &g_edicts[0], *hero, *items[4];
    mapInfo_t *map;

    reset_entities();
    setup_test_world();
    map = (mapInfo_t *)level.mapinfo;
    game.config.map_skin = (stbIniCache_t){ 0 };
    game.config.misc = (stbIniCache_t){ 0 };
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.map_skin,
        "[FrameDef]\nITEM_PAWN_TOOLTIP=|cff808080Gegenstand auf dem Laden ablegen, um ihn zu verkaufen|r\n"));
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc, "[Misc]\nPawnItemRate=0.5\n"));
    T_ASSERT(G_TestPushAbilityConfig(profiles));

    gi.Write = ist_capture;
    gi.unicast = ist_unicast;
    game_test_media.ImageIndex = ist_image;
    hero = alloc_test_unit(FS_SLKKey("Hpal"), 0, 0);
    hero->data.UnitAbilities = &pack;
    hero->s.model = 1;
    hero->svflags |= SVF_MONSTER;
    viewer->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1234;
    FOR_LOOP(i, 4) {
        items[i] = alloc_test_unit(ids[i], 64, 0);
        items[i]->s.model = 1;
        items[i]->movetype = MOVETYPE_NONE;
        items[i]->targtype = TARG_ITEM;
        G_AddItem(items[i]);
        G_GetItem(items[i])->inventory_slot = -1;
        G_GetItem(items[i])->in_world = true;
        gi.LinkEntity(items[i]);
        T_ASSERT(G_AddItemToSlot(hero, items[i], i));
    }
    G_GetItem(items[3])->charges = 1;
    viewer->client->connected = true;
    G_SelectEntity(viewer->client, hero);
    memset(ist_tooltips, 0, sizeof(ist_tooltips));
    G_RefreshInventoryLayer(viewer);
    ist_expect(0, "Klauen des Angriffs +6", "<Icon,73> |cffffcc0062|r", "Erhöht den Angriffsschaden um 6.");
    ist_expect(1, "Stiefel der Geschwindigkeit", "<Icon,73> |cffffcc00125|r", "Erhöht die Bewegungsgeschwindigkeit.");
    ist_expect(2, "Circlet of Nobility", "<Icon,73> |cffffcc0087|r", "Erhöht die Attribute.");
    ist_expect(3, "Healing Salve", "<Icon,73> |cffffcc0016|r", "Heilt über Zeit.");

    map->num_originalItems = 1;
    map->originalItems = &override;
    T_ASSERT(run_test_jass(ist_script));
    memset(ist_tooltips, 0, sizeof(ist_tooltips));
    jass_callbyname(level.vm, "unpawnable", false);
    T_ASSERT(!G_ItemIsPawnable(items[1]));
    ist_expect(1, "Stiefel des Boten", NULL, "Erhöht die Bewegungsgeschwindigkeit.");
    memset(ist_tooltips, 0, sizeof(ist_tooltips));
    jass_callbyname(level.vm, "pawnable", false);
    T_ASSERT(G_ItemIsPawnable(items[1]));
    ist_expect(1, "Stiefel des Boten", "<Icon,73> |cffffcc00125|r", "Erhöht die Bewegungsgeschwindigkeit.");
    memset(ist_tooltips, 0, sizeof(ist_tooltips));
    jass_callbyname(level.vm, "change_loose", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_STREQ(ist_tooltips[1], "");
    T_EQ(viewer->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1234);
    T_EQ(G_ItemCharges(items[3]), 1);
    FOR_LOOP(i, 4) T_EQ(G_InventoryItem(hero, i), items[i]);

    map->originalItems = NULL;
    map->num_originalItems = 0;
    game_test_media.ImageIndex = old_image;
    gi.unicast = old_unicast;
    gi.Write = old_write;
    Stb_IniCacheFree(&game.config.map_skin);
    Stb_IniCacheFree(&game.config.misc);
    game.config.map_skin = old_skin;
    game.config.misc = old_misc;
    G_TestPopAbilityConfig();
    G_SetSLKRows("ItemData", old_items);
    free_slk_rows(rows);
}

#endif
