#ifdef BZ_TESTS
/*
 * t_window_state.c — what an open window changes on the HUD, as photographed in 1.29.2 with
 * tools/parity/probes/input-menu-grey.j and input-menu-keys.j (#2957): the upper bar, the command card, the inventory
 * and the Hero and idle worker icons grey while the Game Menu, Quests, the Log or a script's dialog is open, and the
 * key that opens a window closes it. Ours greyed the bar alone, and that only under a dialog.
 */
#include "t_utils.h"
#include "../hud/hud_local.h"
#include "../hud/hud_window_state.h"

static char wst_images[32][96]; /* registered art; a frame's tex.index is the place, from 1 */
static char wst_layer[MAX_LAYOUT_LAYERS][1024]; /* a layer's button art and commands, in the order written */
static char wst_key[64]; /* what the window's own key runs */
static uint32_t wst_want, wst_at, wst_key_at;
static bool wst_start;
static bool (*wst_old_access)(cstring_t, gameAssetMode_t, gameAssetIO_t *);

static int wst_image(cstring_t name) {
    FOR_LOOP(i, 32) {
        if (!*wst_images[i]) strlcpy(wst_images[i], name ? name : "", sizeof(wst_images[i]));
        if (!strcmp(wst_images[i], name ? name : "")) return (int)i + 1;
    }
    return 0;
}

static bool wst_access(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    return (mode == GAME_ASSET_PROBE && path && strstr(path, "Dimmed\\DIS")) || wst_old_access(path, mode, io);
}

static void wst_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type == PF_BYTE) {
        int32_t const byte = *(int32_t const *)value;
        if (wst_start && (uint32_t)byte < MAX_LAYOUT_LAYERS) wst_at = (uint32_t)byte, wst_layer[wst_at][0] = '\0';
        wst_start = byte == svc_layout;
    }
    /* A window's strings follow its frames, which hold their places. */
    if (type == PF_UIWINDOWFRAME && frame->hotkey && frame->hotkey == wst_want)
        wst_key_at = (uint32_t)(uintptr_t)frame->onclick;
    if (type == PF_DATA && wst_key_at) {
        snprintf(wst_key, sizeof(wst_key), "%s", (cstring_t)((pfWriteData_t const *)value)->data + wst_key_at);
        wst_key_at = 0;
    }
    if (type != PF_UIFRAME || frame->flags.type != FT_COMMANDBUTTON || !frame->tex.index) return;
    size_t const used = strlen(wst_layer[wst_at]);
    cstring_t const art = strrchr(wst_images[frame->tex.index - 1], '\\');
    snprintf(wst_layer[wst_at] + used, sizeof(wst_layer[0]) - used, "%s %s|", art ? art + 1 : "?",
             frame->onclick ? frame->onclick : "-");
}

static void wst_unicast(edict_t *ent) { (void)ent; }

static char const wst_items[] =
    "C;Y1;X1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"uses\"\nC;Y2;X1;K\"wscr\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K3\nE\n";
static char const wst_config[] =
    "[wscr]\nArt=Icons\\BTNScroll.blp\nTip=Fixture Scroll\nName=Fixture Scroll\n"
    "[Hpal]\nArt=Icons\\BTNPaladin.blp\nName=Fixture Paladin\n[CmdStop]\nArt=Icons\\BTNStop.blp\nTip=Stop\nButtonpos=1,0\n";
static char const wst_theme[] = "[Default]\nCommandButtonDisabledArtPath=Dimmed\\\nIdlePeon=Icons\\BTNPeasant.blp\n";
static char const wst_inventory[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;Y2;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K6\nE\n";

/* How many of a layer's buttons are grey: the DIS art and no command, or the enabled art and one. -1 for a mix. */
static int wst_grey(cstring_t layer, uint32_t *buttons) {
    int grey = 0;
    *buttons = 0;
    for (cstring_t end; (end = strchr(layer, '|')); layer = end + 1, ++*buttons) {
        bool const art = !strncmp(layer, "DIS", 3), dead = end[-1] == '-' && end[-2] == ' ';
        if (art != dead) return -1;
        grey += art;
    }
    return grey;
}

/* A selected Paladin with a Scroll and an idle Peasant: all grey as `set` opens its window, none once it shuts it. */
static void wst_check(edict_t *player, void (*set)(edict_t *, bool)) {
    struct { uint32_t layer, buttons; } const layers[] = {
        { LAYER_COMMANDBAR, 3 }, { LAYER_INVENTORY, 1 }, { LAYER_UNIT_SHORTCUTS, 2 },
    };
    uint32_t buttons;

    FOR_LOOP(shut, 2) {
        memset(wst_layer, 0, sizeof(wst_layer));
        set(player, !shut);
        FOR_LOOP(i, sizeof(layers) / sizeof(*layers)) {
            int const grey = wst_grey(wst_layer[layers[i].layer], &buttons);
            T_EQ(grey, shut ? 0 : (int)buttons);
            T_ASSERT(buttons >= layers[i].buttons); /* sent by the window alone: no tick runs in between */
        }
        T_ASSERT(UI_HudBlocked(player->client) == !shut);
    }
}

static void wst_window(edict_t *player, bool open) {
    G_ClientCommand(player, 2, (cstring_t[]){ "pause", open ? "1" : "0" }); /* the client's signal for a modal window */
}

static void wst_dialog(edict_t *player, bool open) { G_SetClientModal(player, WC3_MODAL_DIALOG, open); }

TEST(wc3_window_state, the_hud_greys_while_a_window_is_open) {
    static UnitAbilities_t const bag = { .abilList = "AInv" };
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.unicast) const unicast = gi.unicast;
    int (*const image)(cstring_t) = game_test_media.ImageIndex;
    stbIniCache_t theme = { 0 }, const_theme;
    slkTestData_t *items, *old_items, *abil, *old_abil;
    edict_t *player, *hero, *worker, *scroll;

    reset_entities();
    setup_test_world();
    T_ASSERT(G_TestPushAbilityConfig(wst_config));
    items = parse_slk_string(wst_items), old_items = G_SetSLKRows("ItemData", items);
    abil = parse_slk_string(wst_inventory), old_abil = G_SetSLKRows("AbilityData", abil);
    const_theme = game.config.theme;
    T_ASSERT(Stb_IniCacheLoadBuffer(&theme, wst_theme));
    game.config.theme = theme;
    wst_old_access = gi.AccessAsset;
    gi.Write = wst_write, gi.unicast = wst_unicast, gi.AccessAsset = wst_access;
    game_test_media.ImageIndex = wst_image;
    memset(wst_images, 0, sizeof(wst_images));

    player = G_GetPlayerEntityByNumber(0);
    player->client->connected = true;
    player->client->modal_flags = 0;
    hero = alloc_test_unit(FS_SLKKey("Hpal"), 0, 0);
    hero->data.UnitAbilities = &bag;
    hero->s.player = 0;
    hero->svflags |= SVF_MONSTER;
    worker = alloc_test_unit(FS_SLKKey("hpea"), 96, 96);
    worker->s.player = 0;
    worker->svflags |= SVF_MONSTER;
    worker->stand = unit_stand;
    unit_stand(worker);
    scroll = SP_SpawnAtLocation(FS_SLKKey("wscr"), 0, &hero->s.origin2);
    T_ASSERT(G_AddItemToSlot(hero, scroll, 0));
    G_SelectEntity(player->client, hero);

    wst_check(player, wst_window);
    wst_check(player, wst_dialog);

    gi.Write = write, gi.unicast = unicast, gi.AccessAsset = wst_old_access;
    game_test_media.ImageIndex = image;
    game.config.theme = const_theme;
    Stb_IniCacheFree(&theme);
    reset_entities();
    G_TestPopAbilityConfig();
    free_slk_rows(G_SetSLKRows("ItemData", old_items)), free_slk_rows(old_items);
    free_slk_rows(G_SetSLKRows("AbilityData", old_abil)), free_slk_rows(old_abil);
}

/* Each window closes by the key that opened it, and by no other one's. The Game Menu's is in t_menu_escape_back.c. */
TEST(wc3_window_state, quests_and_the_log_close_by_their_own_key) {
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.unicast) const unicast = gi.unicast;
    struct { cstring_t command; uint32_t key; } const windows[] = { { "quests", HUD_KEY_F9 }, { "log", HUD_KEY_F12 } };
    uint32_t const keys[] = { HUD_KEY_F9, HUD_KEY_F10, HUD_KEY_F11, HUD_KEY_F12 };
    edict_t *player;

    setup_test_world();
    UI_ClearTemplates();
    memset(&hud.quest, 0, sizeof(hud.quest)), memset(&hud.log, 0, sizeof(hud.log));
    UI_LoadHudQuests(), UI_LoadHudLog();
    memset(level.quests, 0, sizeof(level.quests)); /* the dialog opens for a listed quest only */
    level.quests[0] = (quest_t){ .inuse = true, .enabled = true, .required = true, .discovered = true,
        .title = "Main", .description = "First" };
    player = G_GetPlayerEntityByNumber(0);
    player->client->connected = true;
    gi.Write = wst_write, gi.unicast = wst_unicast;
    FOR_LOOP(i, sizeof(windows) / sizeof(*windows)) FOR_LOOP(k, sizeof(keys) / sizeof(*keys)) FOR_LOOP(again, 2) {
        wst_key[0] = '\0', wst_want = keys[k];
        G_ClientCommand(player, 1, (cstring_t[]){ windows[i].command });
        T_STREQ(wst_key, windows[i].key == keys[k] ? UI_WINDOW_CLOSE_NOTIFY_ACTION : "");
    }
    gi.Write = write, gi.unicast = unicast;
    memset(level.quests, 0, sizeof(level.quests));
    UI_ClearTemplates();
    memset(&hud.quest, 0, sizeof(hud.quest)), memset(&hud.log, 0, sizeof(hud.log));
}
#endif
