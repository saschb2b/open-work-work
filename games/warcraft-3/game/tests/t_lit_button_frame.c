#ifdef BZ_TESTS
/* #3316: the green frame round the button of what a unit does is a picture in 1.29.2, the skin's
 * CommandButtonActiveHighlight, added over the whole icon. The game names it in the button's second image, and the client
 * draws it while the button is lit (client_layout.command_glow_requires_the_current_action). Ours was a shader effect of
 * another colour that covered the icon's own border, and no map's skin could change it. See "The look of the frame" in
 * docs/games/warcraft-3/command-card-layout.md. */
#include "t_utils.h"

#define LBF_IMAGE 77 // image index; stands for the highlight, any value other than an unset 0
#define LBF_PLAIN 5 // image index; stands for every other picture

static uiFrame_t lbf_button;

static int lbf_image(cstring_t name) { return name && !strcmp(name, "Map\\lit.blp") ? LBF_IMAGE : LBF_PLAIN; }
static void lbf_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type == PF_UIFRAME && data && (frame->flags.type == FT_COMMANDBUTTON || frame->flags.type == FT_TEXTURE))
        lbf_button = *frame;
}

/* The second image of `button` as it is sent, with `skin` as the map's. */
static uint16_t lbf_sent(gameCommandButton_t button, cstring_t skin) {
    stbIniCache_t const old_theme = game.config.theme, old_skin = game.config.map_skin;
    void (*const old_write)(pfWriteType_t, void const *) = gi.Write;
    int (*const old_index)(cstring_t) = game_test_media.ImageIndex;
    reset_entities(), setup_test_world();
    game.config.theme = game.config.map_skin = (stbIniCache_t){0};
    if (skin) T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.map_skin, skin));
    memset(&lbf_button, 0, sizeof(lbf_button));
    snprintf(button.art, sizeof(button.art), "icon.blp");
    snprintf(button.command, sizeof(button.command), "CmdStop");
    gi.Write = lbf_write, game_test_media.ImageIndex = lbf_image;
    UI_WriteCommandButtonFrame(&button);
    gi.Write = old_write, game_test_media.ImageIndex = old_index;
    Stb_IniCacheFree(&game.config.map_skin);
    game.config.theme = old_theme, game.config.map_skin = old_skin;
    T_EQ(lbf_button.tex.index, LBF_PLAIN);
    return lbf_button.tex.index2;
}

static char const lbf_skin[] = "[CustomSkin]\nCommandButtonActiveHighlight=Map\\lit.blp\n";

/* A button that is lit, and one that lights by the unit's running move, which only the client sees. */
TEST(wc3_lit_button_frame, a_button_that_can_be_lit_names_the_skins_picture) {
    T_EQ(lbf_sent(MAKE(gameCommandButton_t, .active = UINT8_MAX, .engaged = true), lbf_skin), LBF_IMAGE);
    T_EQ(lbf_sent(MAKE(gameCommandButton_t, .active = 0), lbf_skin), LBF_IMAGE);
}

/* Nor one that never lights, a passive's picture, or a skin without the key. */
TEST(wc3_lit_button_frame, any_other_names_none) {
    T_EQ(lbf_sent(MAKE(gameCommandButton_t, .active = UINT8_MAX), lbf_skin), 0);
    T_EQ(lbf_sent(MAKE(gameCommandButton_t, .active = 0, .indicator = true), lbf_skin), 0);
    T_EQ(lbf_sent(MAKE(gameCommandButton_t, .active = 0, .engaged = true), NULL), 0);
}
#endif
