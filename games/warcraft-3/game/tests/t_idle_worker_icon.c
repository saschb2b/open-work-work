#ifdef BZ_TESTS
/* The idle-worker button shows the viewer's race skin IdlePeon icon in 1.29.2 (war3skins.txt: Human BTNPeasant, Night
 * Elf BTNWisp), whatever the idle unit is: Footman Wars X gives a Human player a Wisp-based builder and retail draws
 * the Peasant. A map's war3mapSkin.txt IdlePeon wins. The HUD drew the idle unit's own icon. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

#define IWI_MAX_IMAGES 64 // names the stub ImageIndex hands out indices for; a shortcut layer registers a few

static char iwi_images[IWI_MAX_IMAGES][MAX_PATHLEN];
static uint32_t iwi_image_count;
static int iwi_button_image; /* the idle-worker button's tex.index, 0 when it was not written */

static int iwi_image(cstring_t name) {
    if (!name || !*name) return 0;
    FOR_LOOP(i, iwi_image_count) if (!strcmp(iwi_images[i], name)) return (int)i + 1;
    if (iwi_image_count >= IWI_MAX_IMAGES) return 0;
    snprintf(iwi_images[iwi_image_count], MAX_PATHLEN, "%s", name);
    return (int)++iwi_image_count;
}

static void iwi_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type == PF_UIFRAME && frame && frame->onclick && !strncmp(frame->onclick, "idleworker ", 11))
        iwi_button_image = (int)frame->tex.index;
}

static int iwi_font(cstring_t name, uint32_t size) { (void)size; return name && *name; }
static void iwi_unicast(edict_t *ent) { (void)ent; }

/* Writes client 0's shortcut layer as a player of `race` and returns the image name its idle-worker button shows. */
static cstring_t iwi_button_art(playerRace_t race) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    int (*old_image)(cstring_t) = game_test_media.ImageIndex;
    int (*old_font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    game.clients[0].ps.race = race;
    iwi_button_image = 0;
    gi.Write = iwi_write;
    gi.unicast = iwi_unicast;
    game_test_media.ImageIndex = iwi_image;
    game_test_media.FontIndex = iwi_font;
    UI_WriteUnitShortcutLayer(&g_edicts[0]);
    gi.Write = old_write;
    gi.unicast = old_unicast;
    game_test_media.ImageIndex = old_image;
    game_test_media.FontIndex = old_font;
    G_ClearUnitShortcutVitals(&game.clients[0]);
    return iwi_button_image > 0 ? iwi_images[iwi_button_image - 1] : "";
}

TEST(wc3_idle_worker_icon, the_button_shows_the_viewers_race_idle_peon_not_the_unit) {
    static char const theme_text[] =
        "[Human]\nIdlePeon=TestUI\\Textures\\test-human-idle.blp\n"
        "[NightElf]\nIdlePeon=TestUI\\Textures\\test-nightelf-idle.blp\n";
    static char const skin_text[] = "[CustomSkin]\nIdlePeon=TestUI\\Textures\\solid_white.blp\n";
    stbIniCache_t old_theme = game.config.theme, old_skin = game.config.map_skin, theme = { 0 }, skin = { 0 };
    gameClient_t *client = &game.clients[0];
    UnitProfile_t profile;
    edict_t *worker;

    reset_entities();
    setup_test_world();
    T_ASSERT(Stb_IniCacheLoadBuffer(&theme, theme_text));
    T_ASSERT(Stb_IniCacheLoadBuffer(&skin, skin_text));
    game.config.theme = theme;
    game.config.map_skin = (stbIniCache_t){ 0 };
    iwi_image_count = 0;
    client->ps.number = 0;
    client->connected = true;
    g_edicts[0].client = client;
    worker = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 96.0f, 96.0f);
    worker->svflags |= SVF_MONSTER;
    worker->s.player = 0;
    T_NOT_NULL(worker->data.UnitProfile);
    profile = *worker->data.UnitProfile;
    profile.art = "TestUI\\Textures\\test-unit-own-icon.blp"; /* the idle unit's icon, which the button must not show */
    worker->data.UnitProfile = &profile;
    worker->stand = unit_stand;
    unit_stand(worker);
    T_ASSERT(G_UnitShowsIdleWorkerShortcut(client, worker));

    T_STREQ(iwi_button_art(kPlayerRaceHuman), "TestUI\\Textures\\test-human-idle.blp");
    T_STREQ(iwi_button_art(kPlayerRaceNightElf), "TestUI\\Textures\\test-nightelf-idle.blp");
    game.config.map_skin = skin; /* a map's war3mapSkin.txt IdlePeon whose texture exists wins */
    T_STREQ(iwi_button_art(kPlayerRaceHuman), "TestUI\\Textures\\solid_white.blp");

    game.config.theme = old_theme;
    game.config.map_skin = old_skin;
    Stb_IniCacheFree(&theme);
    Stb_IniCacheFree(&skin);
}
#endif
