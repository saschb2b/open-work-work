#ifdef BZ_TESTS
/* How a selected shop's wares and its customer's items look, as photographed in 1.29.2 with
 * tools/parity/probes/input-shop-bag.j (docs/games/warcraft-3/shop-looks.md, #2941): which icons are
 * the DIS art, which are dimmed by their restock alone, where a count stands, and what a tooltip says. */
#include "t_utils.h"
#include "../units/stock.h"

#define SPL_FRAMES 64 // frames; a card of three wares with their counts writes about 12, a bag of three items 14

static struct { uiFrame_t frame; char text[1024], onclick[64], tip[1024]; } spl[SPL_FRAMES];
static uint32_t spl_count;
static char spl_images[32][96]; /* registered art; a frame's tex.index is the place, from 1 */

static int spl_image(cstring_t name) {
    FOR_LOOP(i, 32) {
        if (!*spl_images[i]) strlcpy(spl_images[i], name ? name : "", sizeof(spl_images[i]));
        if (!strcmp(spl_images[i], name ? name : "")) return (int)i + 1;
    }
    return 0;
}

static void spl_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type != PF_UIFRAME || !frame || spl_count >= SPL_FRAMES) return;
    spl[spl_count].frame = *frame;
    snprintf(spl[spl_count].text, sizeof(spl[0].text), "%s", frame->text ? frame->text : "");
    snprintf(spl[spl_count].onclick, sizeof(spl[0].onclick), "%s", frame->onclick ? frame->onclick : "");
    snprintf(spl[spl_count].tip, sizeof(spl[0].tip), "%s", frame->tooltip ? frame->tooltip : "");
    spl_count++;
}

static void spl_unicast(edict_t *ent) { (void)ent; }
/* Every dimmed icon exists; anything else is the fixture archive's to answer. */
static bool (*spl_old_access)(cstring_t, gameAssetMode_t, gameAssetIO_t *);
static bool spl_access(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    return (mode == GAME_ASSET_PROBE && path && strstr(path, "DISBTN")) || spl_old_access(path, mode, io);
}

/* The place of the last button showing `art` (a name within its path), -1 when none does. Drawing the card may send the
 * inventory before it, as a customer found draws its arrow and its bag. */
static int spl_button(cstring_t art) {
    int found = -1;
    FOR_LOOP(i, spl_count)
        if (spl[i].frame.flags.type == FT_COMMANDBUTTON && spl[i].frame.tex.index &&
            strstr(spl_images[spl[i].frame.tex.index - 1], art)) found = (int)i;
    return found;
}

/* The count written over button `at`: its digit, with the box behind it, or "" when it has none. */
static cstring_t spl_number(int at) {
    FOR_LOOP(i, spl_count) {
        uiFrame_t const *digit = &spl[i].frame, *box = i ? &spl[i - 1].frame : NULL;
        if (digit->flags.type != FT_TEXT || at < 0 || digit->parent != spl[at].frame.number) continue;
        T_ASSERT(digit->flagsvalue & UIFLAG_TEXT_OVERLAY);
        T_ASSERT(box && box->flags.type == FT_TEXTURE && (box->flagsvalue & UIFLAG_TEXTURE_OVERLAY));
        T_ASSERT(box && strstr(spl_images[box->tex.index - 1], "CountBox.blp"));
        T_FEQ(box->size.width, 0.016f, 0.0001f);
        return spl[i].text;
    }
    return "";
}

static char const spl_items[] =
    "C;Y1;X1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"goldcost\"\nC;X4;K\"stockMax\"\nC;X5;K\"stockRegen\"\nC;X6;K\"uses\"\n"
    "C;Y2;X1;K\"wscr\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K150\nC;X4;K2\nC;X5;K60\nC;X6;K3\n"
    "C;Y3;X1;K\"wboo\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K250\nC;X4;K1\nC;X5;K60\nC;X6;K0\n"
    "C;Y4;X1;K\"wpot\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K175\nC;X4;K1\nC;X5;K60\nC;X6;K0\nE\n";
static char const spl_config[] =
    "[wscr]\nArt=Icons\\BTNScroll.blp\nTip=Fixture Scroll\nName=Fixture Scroll\nUbertip=Fixture armor.\nButtonpos=0,0\n"
    "[wboo]\nArt=Icons\\BTNBoots.blp\nTip=Fixture Boots\nUbertip=Fixture speed.\nButtonpos=1,0\n"
    "[wpot]\nArt=Icons\\BTNPotion.blp\nTip=Fixture Potion\nUbertip=Fixture life.\nButtonpos=2,0\nRequires=WKEE,WALT\n"
    "[WKEE]\nName=Fixture Keep or Stronghold\nDependencyOr=hkee,ostr\n"
    "[WALT]\nName=Fixture Altar\nDependencyOr=halt,oalt\n"
    "[hkee]\nName=Fixture Human Keep\n";
static char const spl_theme[] =
    "[Default]\nCommandButtonNumberOverlay=CountBox.blp\nCommandButtonDisabledArtPath=Dimmed\\\n";
static char const spl_inventory[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;Y2;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K6\nE\n";

typedef struct {
    slkTestData_t *items, *old_items, *abil, *old_abil;
    stbIniCache_t theme, old_theme;
    void (*write)(pfWriteType_t, void const *);
    void (*unicast)(edict_t *);
    int (*image)(cstring_t);
    edict_t *player, *shop, *hero;
    gameClient_t *client;
} splFixture_t;

/* A shop of `owner` selling the Scroll, the sold-out Boots and the Potion that asks for a Keep and an Altar, and the
 * player's Paladin `away` from it with a Scroll of three charges. */
static void spl_begin(splFixture_t *f, uint32_t owner, float away) {
    static UnitProfile_t const wares = { .sellItems = "wscr,wboo,wpot" };
    static UnitAbilities_t const shop_abilities = { .abilList = "Apit" }, bag = { .abilList = "AInv" };

    memset(f, 0, sizeof(*f));
    reset_entities();
    setup_test_world();
    T_ASSERT(G_TestPushAbilityConfig(spl_config));
    f->items = parse_slk_string(spl_items), f->old_items = G_SetSLKRows("ItemData", f->items);
    f->abil = parse_slk_string(spl_inventory), f->old_abil = G_SetSLKRows("AbilityData", f->abil);
    f->old_theme = game.config.theme;
    T_ASSERT(Stb_IniCacheLoadBuffer(&f->theme, spl_theme));
    game.config.theme = f->theme;
    f->write = gi.Write, f->unicast = gi.unicast, f->image = game_test_media.ImageIndex;
    spl_old_access = gi.AccessAsset;
    gi.Write = spl_write, gi.unicast = spl_unicast, game_test_media.ImageIndex = spl_image, gi.AccessAsset = spl_access;
    memset(spl_images, 0, sizeof(spl_images));

    f->player = G_GetPlayerEntityByNumber(0), f->client = f->player->client;
    f->client->connected = true;
    f->client->ps.race = kPlayerRaceHuman;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    f->shop = alloc_test_unit(FS_SLKKey("ngme"), 0, 0);
    f->shop->data.UnitProfile = &wares, f->shop->data.UnitAbilities = &shop_abilities;
    f->shop->s.player = owner;
    f->shop->spawn_time = G_Time() - SHOP_OPEN_DELAY - 1;
    G_SetStockSlots(f->shop, true, 11);
    G_UpdateShopItemStock(f->shop);
    FOR_LOOP(i, G_GetStock(f->shop)->item_count) {
        shopStockItem_t *ware = &G_GetStock(f->shop)->items[i];
        ware->current = ware->id == FS_SLKKey("wboo") ? 0 : 1;
        if (!ware->current) ware->delay_start = G_Time(), ware->delay_end = G_Time() + 60000;
    }
    f->hero = alloc_test_unit(FS_SLKKey("Hpal"), away, 0);
    f->hero->data.UnitAbilities = &bag;
    f->hero->s.player = 0;
    edict_t *scroll = SP_SpawnAtLocation(FS_SLKKey("wscr"), 0, &f->hero->s.origin2);
    T_ASSERT(G_AddItemToSlot(f->hero, scroll, 0));
    G_SetItemCharges(scroll, 3);
}

static void spl_end(splFixture_t *f) {
    gi.Write = f->write, gi.unicast = f->unicast, game_test_media.ImageIndex = f->image, gi.AccessAsset = spl_old_access;
    game.config.theme = f->old_theme;
    Stb_IniCacheFree(&f->theme);
    reset_entities();
    G_TestPopAbilityConfig();
    free_slk_rows(G_SetSLKRows("ItemData", f->old_items)), free_slk_rows(f->old_items);
    free_slk_rows(G_SetSLKRows("AbilityData", f->old_abil)), free_slk_rows(f->old_abil);
}

static void spl_draw(splFixture_t *f, edict_t *selected, void (*draw)(edict_t *)) {
    G_DeselectEntity(f->client, selected == f->shop ? f->hero : f->shop);
    G_SelectEntity(f->client, selected);
    spl_count = 0;
    draw(f->player);
}

/* With the shop selected the Hero's items are there to look at: the DIS icon, no use and no drag, the name alone in the
 * tooltip. Their charges keep the box. Selecting the Hero brings the icon, the commands and the description back. */
TEST(wc3_shop_panel_look, customers_items_are_dimmed_and_say_only_their_name) {
    splFixture_t f;
    int at;

    spl_begin(&f, PLAYER_NEUTRAL_PASSIVE, 64.0f);
    spl_draw(&f, f.shop, G_RefreshInventoryLayer);
    at = spl_button("Scroll.blp");
    T_ASSERT(at >= 0);
    if (at >= 0) {
        T_STREQ(spl_images[spl[at].frame.tex.index - 1], "Dimmed\\DISBTNScroll.blp");
        T_EQ(spl[at].frame.color.r, 255);
        T_STREQ(spl[at].onclick, "");
        T_STREQ(spl[at].text, "");
        T_STREQ(spl[at].tip, "Fixture Scroll");
        T_STREQ(spl_number(at), "3");
    }
    spl_draw(&f, f.hero, G_RefreshInventoryLayer);
    at = spl_button("Scroll.blp");
    T_ASSERT(at >= 0);
    if (at >= 0) {
        T_STREQ(spl_images[spl[at].frame.tex.index - 1], "Icons\\BTNScroll.blp");
        T_STREQ(spl[at].onclick, "inventory 0");
        T_STREQ(spl[at].text, "itemdrag 0");
        T_NOT_NULL(strstr(spl[at].tip, "Fixture armor."));
        T_STREQ(spl_number(at), "3");
    }
    spl_end(&f);
}

/* Sold out: the enabled icon under its restock shade, still clickable, and "Coming soon" between price and description.
 * Without a Hero near, the DIS icon and no click; the line stays, and only a ware in stock asks for a patron. */
TEST(wc3_shop_panel_look, sold_out_is_told_before_a_missing_patron) {
    splFixture_t f;
    FOR_LOOP(near, 2) {
        spl_begin(&f, PLAYER_NEUTRAL_PASSIVE, near ? 64.0f : 4000.0f);
        spl_draw(&f, f.shop, Get_Commands_f);
        int const boots = spl_button("Boots.blp"), scroll = spl_button("Scroll.blp");
        T_ASSERT(boots >= 0 && scroll >= 0);
        if (boots >= 0 && scroll >= 0) {
            cstring_t const soon = strstr(spl[boots].tip, "Fixture soon");
            T_STREQ(spl_images[spl[boots].frame.tex.index - 1], near ? "Icons\\BTNBoots.blp" : "Dimmed\\DISBTNBoots.blp");
            T_ASSERT(spl[boots].frame.flagsvalue & UIFLAG_RADIAL_SHADE);
            T_STREQ(spl[boots].onclick, near ? "button wboo" : "");
            T_STREQ(spl_number(boots), "0");
            T_NOT_NULL(soon);
            T_ASSERT(soon && strstr(spl[boots].tip, "250") < soon && strstr(soon, "Fixture speed."));
            T_NULL(strstr(spl[boots].tip, "Nearby Patron"));
            T_STREQ(spl_images[spl[scroll].frame.tex.index - 1], near ? "Icons\\BTNScroll.blp" : "Dimmed\\DISBTNScroll.blp");
            T_EQ(strstr(spl[scroll].tip, "Nearby Patron") != NULL, !near);
            T_STREQ(spl_number(scroll), "1");
        }
        spl_end(&f);
    }
}

/* The player's own shop lists each building a ware lacks by the alias's own name, whatever the player's race, in place
 * of the price, and shows no count. Meeting one leaves the other. */
TEST(wc3_shop_panel_look, locked_item_lists_its_requirements_without_price_or_count) {
    splFixture_t f;
    FOR_LOOP(keep, 2) {
        spl_begin(&f, 0, 64.0f);
        if (keep) alloc_test_unit(FS_SLKKey("hkee"), 600, 600)->s.player = 0;
        spl_draw(&f, f.shop, Get_Commands_f);
        int const at = spl_button("Potion.blp");
        T_ASSERT(at >= 0);
        if (at >= 0) {
            T_STREQ(spl_images[spl[at].frame.tex.index - 1], "Dimmed\\DISBTNPotion.blp");
            T_STREQ(spl[at].onclick, "");
            T_STREQ(spl_number(at), "");
            T_NOT_NULL(strstr(spl[at].tip, keep ? "Requires:|n - Fixture Altar|r" :
                                                  "Requires:|n - Fixture Keep or Stronghold|n - Fixture Altar|r"));
            T_NULL(strstr(spl[at].tip, "175"));
            T_NOT_NULL(strstr(spl[at].tip, "Fixture life."));
        }
        T_ASSERT(!G_ShopPurchaseItem(f.player, f.shop, FS_SLKKey("wpot")));
        spl_end(&f);
    }
}

/* A neutral shop asks for no building: a Human buys what Requires names without owning it. */
TEST(wc3_shop_panel_look, neutral_shop_sells_without_the_required_building) {
    splFixture_t f;
    spl_begin(&f, PLAYER_NEUTRAL_PASSIVE, 64.0f);
    spl_draw(&f, f.shop, Get_Commands_f);
    int const at = spl_button("Potion.blp");
    T_ASSERT(at >= 0);
    if (at >= 0) {
        T_STREQ(spl[at].onclick, "button wpot");
        T_NULL(strstr(spl[at].tip, "Requires:"));
        T_NOT_NULL(strstr(spl[at].tip, "175"));
        T_STREQ(spl_number(at), "1");
    }
    T_ASSERT(G_ShopPurchaseItem(f.player, f.shop, FS_SLKKey("wpot")));
    T_NOT_NULL(G_InventoryItem(f.hero, 1));
    spl_end(&f);
}
#endif
