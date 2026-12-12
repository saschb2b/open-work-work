#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);
void reset_entities(void);

/* A map that gives a unit a model texture as its icon (Battle Tanks: Vulture.blp, SiegeTank.blp) ships no
 * CommandButtonsDisabled\DIS<name> for it; the disabled button then named a file that does not exist. */
static cstring_t dis_art_existing;
static PATHSTR dis_art_image;
static uiFrame_t dis_art_frame;

static bool dis_art_access(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    (void)io;
    return mode == GAME_ASSET_PROBE && dis_art_existing && !strcmp(path, dis_art_existing);
}

static int dis_art_image_index(cstring_t name) {
    snprintf(dis_art_image, sizeof(dis_art_image), "%s", name);
    return 7;
}

static void dis_art_write(pfWriteType_t type, void const *value) {
    if (type == PF_UIFRAME && value && ((uiFrame_t const *)value)->flags.type == FT_COMMANDBUTTON)
        dis_art_frame = *(uiFrame_t const *)value;
}

static void dis_art_button(gameCommandButton_t *button, cstring_t art, bool disabled) {
    memset(button, 0, sizeof(*button));
    snprintf(button->command, sizeof(button->command), "H009");
    snprintf(button->art, sizeof(button->art), "%s", art);
    button->disabled = disabled;
    memset(&dis_art_frame, 0, sizeof(dis_art_frame));
    dis_art_image[0] = '\0';
    UI_WriteCommandButtonFrame(button);
}

TEST(wc3_command_button_dis_art, missing_disabled_art_dims_the_enabled_icon) {
    static char const theme_data[] = "[Default]\nCommandButtonDisabledArtPath=ReplaceableTextures\\CommandButtonsDisabled\\\n";
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    bool (*old_access)(cstring_t, gameAssetMode_t, gameAssetIO_t *) = gi.AccessAsset;
    int (*old_image_index)(cstring_t) = game_test_media.ImageIndex;
    stbIniCache_t old_theme = game.config.theme, custom = {0};
    gameClient_t *old_ui_client = ui_current_client;
    gameCommandButton_t button;

    reset_entities(); setup_test_world();
    T_ASSERT(Stb_IniCacheLoadBuffer(&custom, theme_data));
    game.config.theme = custom;
    UI_SetCurrentClient(&game.clients[0]);
    gi.Write = dis_art_write;
    gi.AccessAsset = dis_art_access;
    game_test_media.ImageIndex = dis_art_image_index;

    /* No DIS art: the enabled icon, darkened, instead of the missing-texture checkerboard. */
    dis_art_existing = NULL;
    dis_art_button(&button, "Vulture.blp", true);
    T_STREQ(dis_art_image, "Vulture.blp");
    T_NULL(dis_art_frame.onclick);
    T_ASSERT(dis_art_frame.color.r < 255);
    T_ASSERT(dis_art_frame.color.r > 0);
    T_EQ(dis_art_frame.color.g, dis_art_frame.color.r);
    T_EQ(dis_art_frame.color.b, dis_art_frame.color.r);
    T_EQ(dis_art_frame.color.a, 255);

    /* Authored DIS art still wins, undimmed. */
    dis_art_existing = "ReplaceableTextures\\CommandButtonsDisabled\\DISBTNGoblinZeppelin.blp";
    dis_art_button(&button, "ReplaceableTextures\\CommandButtons\\BTNGoblinZeppelin.blp", true);
    T_STREQ(dis_art_image, dis_art_existing);
    T_EQ(dis_art_frame.color.r, 255);

    /* An enabled button never looks for DIS art. */
    dis_art_existing = NULL;
    dis_art_button(&button, "Vulture.blp", false);
    T_STREQ(dis_art_image, "Vulture.blp");
    T_EQ(dis_art_frame.color.r, 255);
    T_NOT_NULL(dis_art_frame.onclick);

    gi.Write = old_write;
    gi.AccessAsset = old_access;
    game_test_media.ImageIndex = old_image_index;
    game.config.theme = old_theme;
    Stb_IniCacheFree(&custom);
    UI_SetCurrentClient(old_ui_client);
}

#endif
