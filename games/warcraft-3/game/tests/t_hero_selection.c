#ifdef BZ_TESTS
#include "t_utils.h"
#include "../hud/command_card_refresh.h"
#include "../units/inventory_size.h"

/* Read the command strings while the HUD writer still owns them. */
static struct {
    bool icon, tooltip, price, use, drag, learn;
} hsel;

static void hsel_write(pfWriteType_t type, void const *data) {
    if (type != PF_UIFRAME) return;
    uiFrame_t const *f = data;
    if (f->flags.type != FT_COMMANDBUTTON) return;
    hsel.icon = true;
    hsel.tooltip |= f->tooltip && *f->tooltip;
    hsel.price |= f->tooltip && strstr(f->tooltip, "<Icon,");
    hsel.use |= f->onclick && !strcmp(f->onclick, "inventory 0");
    hsel.drag |= f->text && !strcmp(f->text, "itemdrag 0");
    hsel.learn |= f->onclick && !strcmp(f->onclick, "research AHhb");
}

static void hsel_unicast(edict_t *ent) { (void)ent; }

static edict_t *hsel_hero(uint32_t owner) {
    setup_test_world();
    game.clients[0].connected = true;
    game.clients[0].ps.number = 0;
    edict_t *hero = make_combat_unit(FS_SLKKey("Hpal"), 500, 0, 0);
    hero->s.player = owner;
    G_SelectEntity(&game.clients[0], hero);
    return hero;
}

/* The same selection shows an enemy's and an ally's item, but only shared control adds the actions. */
TEST(wc3_hero_selection, inspect_inventory_without_control) {
    edict_t *hero = hsel_hero(1), *player = &g_edicts[0];
    edict_t *item = alloc_test_unit(FS_SLKKey("spro"), 0, 0);
    SP_SpawnItem(item);
    G_ItemState(item)->pawnable_set = G_ItemState(item)->pawnable = true;
    T_ASSERT(G_ItemIsPawnable(item));
    G_InitInventory(hero);
    T_ASSERT(G_AddItemToSlot(hero, item, 0));
    __typeof__(gi.Write) write = gi.Write;
    __typeof__(gi.unicast) unicast = gi.unicast;
    gi.Write = hsel_write;
    gi.unicast = hsel_unicast;
    FOR_LOOP(i, 3) {
        level.alliances[0][1] = level.alliances[1][0] = i ? 1u << ALLIANCE_PASSIVE : 0;
        if (i == 2) level.alliances[1][0] |= 1u << ALLIANCE_SHARED_CONTROL;
        T_EQ(G_UnitCanControl(player->client, hero), i == 2);
        memset(&hsel, 0, sizeof(hsel));
        G_RefreshInventoryUI(hero);
        T_ASSERT(hsel.icon && hsel.tooltip);
        T_EQ(hsel.price, i == 2);
        T_EQ(hsel.use, i == 2);
        T_EQ(hsel.drag, i == 2);
    }
    level.alliances[0][1] = level.alliances[1][0] = 0;
    hero->s.renderfx |= RF_HIDDEN;
    memset(&hsel, 0, sizeof(hsel));
    G_RefreshInventoryUI(hero);
    T_ASSERT(!hsel.icon && !hsel.tooltip);
    gi.Write = write;
    gi.unicast = unicast;
}

/* Use the actual learn button's research command, including the end-of-tick card refresh. */
TEST(wc3_hero_selection, spend_two_points_without_reopening) {
    edict_t *hero = hsel_hero(0), *player = &g_edicts[0];
    hero->unit_state->hero.level = 3;
    hero->unit_state->hero.skillpoints = 2;
    T_ASSERT(G_TestPushAbilityConfig("[AHhb]\nArt=Test.blp\nResearchArt=Test.blp\nResearchbuttonpos=0,0\n"));
    __typeof__(gi.Write) write = gi.Write;
    __typeof__(gi.unicast) unicast = gi.unicast;
    gi.Write = hsel_write;
    gi.unicast = hsel_unicast;
    hsel.learn = false;
    G_ClientCommand(player, 2, (cstring_t[]){ "button", STR_CmdSelectSkill });
    T_ASSERT(hsel.learn);
    FOR_LOOP(i, 2) {
        hsel.learn = false;
        G_ClientCommand(player, 2, (cstring_t[]){ "research", "AHhb" });
        G_UpdateClientCommandCards();
        T_EQ(G_UnitAbilityLevel(hero, FS_SLKKey("AHhb")), i + 1);
        T_EQ(hero->unit_state->hero.skillpoints, 1 - i);
        T_EQ(hsel.learn, i == 0);
        T_EQ(player->client->menu.refresh != NULL, i == 0);
    }
    gi.Write = write;
    gi.unicast = unicast;
    G_TestPopAbilityConfig();
}
#endif
