/*
 * t_inventory_cover_race.c -- The inventory cover is the viewer's race skin, as the console around it is: a 1.29.2
 * Footman Frenzy capture as a Night Elf shows NightElfUITile-InventoryCover (the owl over two rune pillars) inside
 * the Night Elf console. Ours sent the bare war3skins key, which reached the client unresolved and drew the Default
 * section's Human cover (the lion and crest) for every race.
 */
#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

typedef struct {
    PATHSTR image;
    uint32_t count;
    __typeof__(gi.Write) write;
    __typeof__(gi.unicast) unicast;
    int (*index)(cstring_t);
} coverCap_t;
static coverCap_t ccap;

static int cover_cap_image(cstring_t name) {
    if (!ccap.count) snprintf(ccap.image, sizeof(ccap.image), "%s", name ? name : "");
    return (int)++ccap.count;
}
static void cover_cap_write(pfWriteType_t type, void const *value) { (void)type; (void)value; }
static void cover_cap_unicast(edict_t *ent) { (void)ent; }

/* The image the inventory layer asks for first, written for player 0 seen as `race` with nothing selected. */
static cstring_t cover_for_race(uint32_t race) {
    edict_t *player = &g_edicts[0];
    player->client->ps.race = race;
    ccap = (coverCap_t){ .write = gi.Write, .unicast = gi.unicast, .index = game_test_media.ImageIndex };
    gi.Write = cover_cap_write; gi.unicast = cover_cap_unicast; game_test_media.ImageIndex = cover_cap_image;
    G_RefreshInventoryLayer(player);
    gi.Write = ccap.write; gi.unicast = ccap.unicast; game_test_media.ImageIndex = ccap.index;
    return ccap.image;
}

TEST(wc3_inventory_cover_race, each_race_gets_its_own_skin_cover) {
    setup_test_world();
    UI_ResetHud();
    T_NULL(G_GetMainSelectedUnit(g_edicts[0].client));
    T_STREQ(cover_for_race(kPlayerRaceNightElf), "TestUI\\Textures\\nightelf-inventory-cover.blp");
    T_STREQ(cover_for_race(kPlayerRaceOrc), "TestUI\\Textures\\orc-inventory-cover.blp");
    T_STREQ(cover_for_race(kPlayerRaceUndead), "TestUI\\Textures\\undead-inventory-cover.blp");
    T_STREQ(cover_for_race(kPlayerRaceHuman), "TestUI\\Textures\\human-inventory-cover.blp");
    g_edicts[0].client->ps.race = kPlayerRaceHuman;
}

#endif
