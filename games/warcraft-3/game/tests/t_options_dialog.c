#ifdef BZ_TESTS
/* The in-game Options dialog for the tests of its pages (t_options_dialog.h). */
#include "t_utils.h"
#include "t_options_dialog.h"

#define ODF_FONT "FrameFont \"MasterFont\", 0.011, \"\", " /* the dialog's texts; its titles' and buttons' are larger */
#define ODF_TEXT(NAME, WORDS, POINT) "Frame \"TEXT\" \"" NAME "\" { " ODF_FONT "Text \"" WORDS "\", SetPoint " POINT ", }\n"
/* EscMenuInfoTextTemplate's: its words are centred, which shows once a copy is given a width. */
#define ODF_INFO(NAME, WORDS, POINT) \
    "Frame \"TEXT\" \"" NAME "\" { " ODF_FONT "Text \"" WORDS "\", FontJustificationH JUSTIFYCENTER, SetPoint " POINT ", }\n"
#define ODF_BOX(NAME, POINT) \
    "Frame \"GLUECHECKBOX\" \"" NAME "\" { Width 0.024, Height 0.024, SetPoint " POINT ", }\n"
#define ODF_SLIDER(NAME, WIDTH, POINT) \
    "Frame \"SLIDER\" \"" NAME "\" { Width " WIDTH ", Height 0.012, SliderMinValue 0, SliderMaxValue 100, SetPoint " POINT ", }\n"
#define ODF_POPUP(SLOT, POINT) \
    "Frame \"POPUPMENU\" \"EscOptions" SLOT "Menu\" { Width 0.1375, Height 0.0245, SetPoint " POINT ",\n" \
    "  PopupMenuFrame \"EscOptions" SLOT "PopupMenuMenu\",\n" \
    "  Frame \"MENU\" \"EscOptions" SLOT "PopupMenuMenu\" { MenuItemHeight 0.014, MenuBorder 0.009, MenuItem \"LOW\", -2, }\n" \
    "}\n"
/* WORDS: with its hotkey's letter in white, as GlobalStrings.fdf writes the KEY_* labels. */
#define ODF_BUTTON(NAME, TEXTNAME, WIDTH, WORDS, KEY, NEXT, POINT) \
    "Frame \"GLUETEXTBUTTON\" \"" NAME "\" { Width " WIDTH ", Height 0.035, SetPoint " POINT ",\n" \
    "  ControlShortcutKey \"" KEY "\", TabFocusNext \"" NEXT "\", ButtonText \"" TEXTNAME "\",\n" \
    "  Frame \"TEXT\" \"" TEXTNAME "\" { FrameFont \"MasterFont\", 0.013, \"\", FontJustificationH JUSTIFYCENTER,\n" \
    "    FontJustificationOffset 0.0 -0.002, Text \"" WORDS "\", }\n" \
    "}\n"

/* EscMenuOptionsPanel.fdf's frames that a page is made of, copies or hides: their names, sizes and anchors, and the words
 * a page takes from GlobalStrings.fdf, one of them in two lines as the German file has it. The retail files are not in
 * the fixture data. */
static char const odf_dialog[] =
    "StringList {\n"
    " KEY_MULTIPLAYER \"|CffffffffM|Rultiplayer\",\n COLON_PARTICLES \"Particles:\",\n COLON_SHADOWS \"Unit-|nShadows:\",\n"
    " OFF \"Off\",\n ON \"On\",\n LOW \"Low\",\n MEDIUM \"Medium\",\n HIGH \"High\",\n"
    " AUTOSAVE_REPLAY \"Automatically Save Replays\",\n SUBTITLES \"Subtitles\",\n UNIT_SOUNDS \"Unit Responses\",\n"
    "}\n"
    "Frame \"FRAME\" \"EscMenuOptionsPanel\" {\n"
    "  Width 0.288, Height 0.384,\n"
    "  Frame \"FRAME\" \"OptionsPanel\" {\n"
    ODF_TEXT("OptionsTitleText", "Options", "TOP, \"EscMenuOptionsPanel\", TOP, 0.0, -0.03")
    ODF_BUTTON("GameplayButton", "GameplayButtonText", "0.228", "|CffffffffG|Rameplay", "G", "VideoButton",
               "TOP, \"EscMenuOptionsPanel\", TOP, 0.0, -0.067")
    ODF_BUTTON("VideoButton", "VideoButtonText", "0.228", "|CffffffffV|Rideo", "V", "SoundButton",
               "TOP, \"GameplayButton\", BOTTOM, 0.0, -0.002")
    ODF_BUTTON("SoundButton", "SoundButtonText", "0.228", "|CffffffffS|Round", "S", "NetworkButton",
               "TOP, \"VideoButton\", BOTTOM, 0.0, -0.002")
    ODF_BUTTON("NetworkButton", "NetworkButtonText", "0.228", "|CffffffffN|Retwork", "N", "OptionsPreviousButton",
               "TOP, \"SoundButton\", BOTTOM, 0.0, -0.002")
    ODF_BUTTON("OptionsPreviousButton", "OptionsPreviousButtonText", "0.228", "Previous |CffffffffM|Renu", "M", "",
               "BOTTOM, \"EscMenuOptionsPanel\", BOTTOM, 0.0, 0.03")
    "  }\n"
    "  Frame \"FRAME\" \"GameplayPanel\" {\n"
    ODF_TEXT("GameplayTitleText", "Gameplay Options", "TOP, \"EscMenuOptionsPanel\", TOP, 0.0, -0.03")
    ODF_INFO("GameSpeedLabel", "Game Speed:", "TOPLEFT, \"EscMenuOptionsPanel\", TOPLEFT, 0.035, -0.05")
    ODF_SLIDER("GameSpeedSlider", "0.209", "TOPLEFT, \"GameSpeedLabel\", BOTTOMLEFT, 0.00375, -0.0025")
    ODF_INFO("MouseScrollLabel", "Mouse Scroll:", "TOPLEFT, \"GameSpeedLabel\", BOTTOMLEFT, 0.0, -0.025")
    ODF_SLIDER("MouseScrollSlider", "0.139", "TOPLEFT, \"MouseScrollLabel\", BOTTOMLEFT, 0.04275, -0.0025")
    ODF_TEXT("MouseScrollSlowLabel", "Slow", "RIGHT, \"MouseScrollSlider\", LEFT, -0.00375, 0.0")
    ODF_BOX("MouseScrollDisable", "TOPLEFT, \"MouseScrollSlowLabel\", BOTTOMLEFT, -0.00375, -0.01")
    ODF_TEXT("MouseScrollDisableLabel", "Disable Mouse Scroll", "LEFT, \"MouseScrollDisable\", RIGHT, 0.005, 0.0")
    ODF_INFO("KeyScrollLabel", "Keyboard Scroll:", "TOPLEFT, \"MouseScrollLabel\", BOTTOMLEFT, 0.0, -0.05")
    ODF_SLIDER("KeyScrollSlider", "0.139", "TOPLEFT, \"KeyScrollLabel\", BOTTOMLEFT, 0.04275, -0.0025")
    ODF_BOX("TooltipsCheckBox", "TOPLEFT, \"KeyScrollLabel\", BOTTOMLEFT, 0.0, -0.023")
    ODF_TEXT("TooltipsLabel", "Enhanced Tooltips", "LEFT, \"TooltipsCheckBox\", RIGHT, 0.003, 0.0")
    ODF_BOX("SubgroupCheckBox", "TOPLEFT, \"TooltipsCheckBox\", BOTTOMLEFT, 0.0, 0.0")
    ODF_TEXT("SubgroupLabel", "Subgroup order modifier key", "LEFT, \"SubgroupCheckBox\", RIGHT, 0.003, 0.0")
    ODF_BOX("FormationToggleCheckBox", "TOPLEFT, \"SubgroupCheckBox\", BOTTOMLEFT, 0.0, 0.0")
    ODF_TEXT("FormationToggleLabel", "Formation toggle", "LEFT, \"FormationToggleCheckBox\", RIGHT, 0.003, 0.0")
    ODF_BOX("HealthBarsCheckBox", "TOPLEFT, \"FormationToggleCheckBox\", BOTTOMLEFT, 0.0, 0.0")
    ODF_TEXT("HealthBarsLabel", "Always show Health Bars", "LEFT, \"HealthBarsCheckBox\", RIGHT, 0.003, 0.0")
    ODF_INFO("CustomKeysLabel", "Custom Keyboard Shortcuts:", "TOPLEFT, \"HealthBarsCheckBox\", BOTTOMLEFT, 0.0, -0.01125")
    ODF_TEXT("CustomKeysValue", "", "TOPRIGHT, \"CustomKeysLabel\", TOPLEFT, 0.216, 0.0")
    ODF_TEXT("DifficultyLabel", "Difficulty:", "TOPLEFT, \"CustomKeysLabel\", BOTTOMLEFT, 0.0, -0.01125")
    ODF_TEXT("DifficultyValue", "", "TOPRIGHT, \"DifficultyLabel\", TOPLEFT, 0.216, 0.0")
    "  }\n"
    "  Frame \"FRAME\" \"VideoPanel\" {\n"
    ODF_TEXT("VideoTitleText", "Video Options", "TOP, \"EscMenuOptionsPanel\", TOP, 0.0, -0.03")
    ODF_INFO("GammaLabel", "Gamma:", "TOPLEFT, \"EscMenuOptionsPanel\", TOPLEFT, 0.035, -0.05")
    ODF_SLIDER("GammaSlider", "0.125", "TOPLEFT, \"GammaLabel\", BOTTOMLEFT, 0.04275, -0.0025")
    "Frame \"BACKDROP\" \"GammaNotch\" { Width 0.007, Height 0.007, SetPoint BOTTOMLEFT, \"GammaSlider\", TOPLEFT, 0.025, 0.00225, }\n"
    ODF_TEXT("GammaDarkLabel", "Dark", "RIGHT, \"GammaSlider\", LEFT, -0.00375, 0.0")
    ODF_TEXT("GammaBrightLabel", "Bright", "LEFT, \"GammaSlider\", RIGHT, 0.00375, 0.0")
    ODF_INFO("ParticlesLabel", "Particles:", "TOPLEFT, \"GammaLabel\", BOTTOMLEFT, 0.0, -0.03")
    ODF_INFO("LightsLabel", "Lights:", "TOPLEFT, \"ParticlesLabel\", BOTTOMLEFT, 0.0, -0.017625")
    ODF_INFO("ShadowsLabel", "Unit Shadows:", "TOPLEFT, \"LightsLabel\", BOTTOMLEFT, 0.0, -0.017625")
    ODF_INFO("OcclusionLabel", "Occlusion:", "TOPLEFT, \"ShadowsLabel\", BOTTOMLEFT, 0.0, -0.017625")
    ODF_TEXT("ResolutionLabel", "Resolution:", "TOPLEFT, \"OcclusionLabel\", BOTTOMLEFT, 0.0, -0.03125")
    ODF_TEXT("ResolutionValue", "", "TOPRIGHT, \"ResolutionLabel\", TOPLEFT, 0.216, 0.0")
    ODF_TEXT("ModelDetailLabel", "Model Detail:", "TOPLEFT, \"ResolutionLabel\", BOTTOMLEFT, 0.0, -0.00625")
    ODF_TEXT("ModelDetailValue", "", "TOPRIGHT, \"ModelDetailLabel\", TOPLEFT, 0.216, 0.0")
    ODF_TEXT("AnimQualityLabel", "Animation Quality:", "TOPLEFT, \"ModelDetailLabel\", BOTTOMLEFT, 0.0, -0.00625")
    ODF_TEXT("AnimQualityValue", "", "TOPRIGHT, \"AnimQualityLabel\", TOPLEFT, 0.216, 0.0")
    ODF_TEXT("TextureQualityLabel", "Texture Quality:", "TOPLEFT, \"AnimQualityLabel\", BOTTOMLEFT, 0.0, -0.00625")
    ODF_TEXT("TextureQualityValue", "", "TOPRIGHT, \"TextureQualityLabel\", TOPLEFT, 0.216, 0.0")
    ODF_INFO("SpellFilterLabel", "Spell Detail:", "TOPLEFT, \"TextureQualityLabel\", BOTTOMLEFT, 0.0, -0.00625")
    ODF_TEXT("SpellFilterValue", "", "TOPRIGHT, \"SpellFilterLabel\", TOPLEFT, 0.216, 0.0")
    ODF_POPUP("Particles", "LEFT, \"ParticlesLabel\", RIGHT, 0.037, 0.0")
    ODF_POPUP("Lights", "TOPLEFT, \"EscOptionsParticlesMenu\", BOTTOMLEFT, 0.0, -0.004")
    ODF_POPUP("Shadows", "TOPLEFT, \"EscOptionsLightsMenu\", BOTTOMLEFT, 0.0, -0.004")
    ODF_POPUP("Occlusion", "TOPLEFT, \"EscOptionsShadowsMenu\", BOTTOMLEFT, 0.0, -0.004")
    "  }\n"
    "  Frame \"FRAME\" \"SoundPanel\" {\n"
    ODF_TEXT("SoundTitleText", "Sound Options", "TOP, \"EscMenuOptionsPanel\", TOP, 0.0, -0.03")
    ODF_BOX("SoundCheckBox", "TOPLEFT, \"EscMenuOptionsPanel\", TOPLEFT, 0.035, -0.05")
    ODF_INFO("SoundVolumeLabel", "Sound Effects Volume:", "LEFT, \"SoundCheckBox\", RIGHT, 0.005, 0.0")
    ODF_SLIDER("SoundVolumeSlider", "0.139", "TOPLEFT, \"SoundCheckBox\", BOTTOMLEFT, 0.04275, -0.003")
    ODF_BOX("UnitCheckBox", "TOPLEFT, \"SoundCheckBox\", BOTTOMLEFT, 0.0, -0.05")
    ODF_TEXT("UnitLabel", "Unit Responses", "LEFT, \"UnitCheckBox\", RIGHT, 0.005, 0.0")
    ODF_BOX("SubtitlesCheckBox", "TOPLEFT, \"UnitCheckBox\", BOTTOMLEFT, 0.0, 0.0")
    ODF_TEXT("SubtitlesLabel", "Subtitles", "LEFT, \"SubtitlesCheckBox\", RIGHT, 0.005, 0.0")
    ODF_TEXT("ProviderLabel", "Sound Provider:", "TOPLEFT, \"SubtitlesCheckBox\", BOTTOMLEFT, 0.0, -0.004")
    ODF_BOX("EnviroCheckBox", "TOPLEFT, \"ProviderLabel\", BOTTOMLEFT, 0.0, -0.005")
    ODF_TEXT("EnviroLabel", "Environmental Effects", "LEFT, \"EnviroCheckBox\", RIGHT, 0.005, 0.0")
    ODF_BOX("PositionalCheckBox", "TOPLEFT, \"EnviroCheckBox\", BOTTOMLEFT, 0.0, 0.0")
    ODF_TEXT("PositionalLabel", "3D Positional Audio", "LEFT, \"PositionalCheckBox\", RIGHT, 0.005, 0.0")
    "  }\n"
    "  Frame \"FRAME\" \"NetworkPanel\" { }\n"
    "  Frame \"FRAME\" \"BottomButtonPanel\" {\n"
    ODF_BUTTON("OptionsOKButton", "OKButtonText", "0.112", "|CffffffffO|RK", "O", "OptionsCancelButton",
               "BOTTOMLEFT, \"EscMenuOptionsPanel\", BOTTOMLEFT, 0.028125, 0.03")
    ODF_BUTTON("OptionsCancelButton", "CancelButtonText", "0.112", "|CffffffffC|Rancel", "C", "",
               "LEFT, \"OptionsOKButton\", RIGHT, 0.00625, 0.0")
    "  }\n"
    "}\n";

#define ODF_BIND(NAME) .NAME = UI_FindFrame(#NAME)

bool opt_dialog_load(EscMenuOptionsPanel_t *o) {
    static char fdf[sizeof(odf_dialog)];
    UI_ClearTemplates();
    memcpy(fdf, odf_dialog, sizeof(fdf)); /* the parser writes into its buffer */
    if (!UI_ParseFDF_Buffer("t_options_dialog.fdf", fdf)) return false;
    *o = (EscMenuOptionsPanel_t){
        ODF_BIND(EscMenuOptionsPanel), ODF_BIND(OptionsPanel), ODF_BIND(OptionsTitleText),
        ODF_BIND(GameplayButton), ODF_BIND(VideoButton), ODF_BIND(SoundButton), ODF_BIND(NetworkButton),
        ODF_BIND(OptionsPreviousButton), ODF_BIND(OptionsPreviousButtonText),
        ODF_BIND(GameplayPanel), ODF_BIND(GameplayTitleText), ODF_BIND(GameSpeedLabel), ODF_BIND(GameSpeedSlider),
        ODF_BIND(MouseScrollLabel), ODF_BIND(MouseScrollSlider), ODF_BIND(MouseScrollSlowLabel),
        ODF_BIND(MouseScrollDisable), ODF_BIND(MouseScrollDisableLabel), ODF_BIND(KeyScrollLabel), ODF_BIND(KeyScrollSlider),
        ODF_BIND(TooltipsCheckBox), ODF_BIND(TooltipsLabel), ODF_BIND(SubgroupCheckBox), ODF_BIND(SubgroupLabel),
        ODF_BIND(FormationToggleCheckBox), ODF_BIND(FormationToggleLabel), ODF_BIND(HealthBarsCheckBox),
        ODF_BIND(HealthBarsLabel), ODF_BIND(CustomKeysLabel), ODF_BIND(CustomKeysValue), ODF_BIND(DifficultyLabel),
        ODF_BIND(DifficultyValue),
        ODF_BIND(VideoPanel), ODF_BIND(VideoTitleText), ODF_BIND(GammaLabel), ODF_BIND(GammaSlider), ODF_BIND(GammaNotch),
        ODF_BIND(GammaDarkLabel), ODF_BIND(GammaBrightLabel), ODF_BIND(ParticlesLabel), ODF_BIND(LightsLabel),
        ODF_BIND(ShadowsLabel), ODF_BIND(OcclusionLabel), ODF_BIND(ResolutionLabel), ODF_BIND(ResolutionValue),
        ODF_BIND(EscOptionsParticlesMenu), ODF_BIND(EscOptionsLightsMenu), ODF_BIND(EscOptionsShadowsMenu),
        ODF_BIND(EscOptionsOcclusionMenu),
        ODF_BIND(SoundPanel), ODF_BIND(SoundTitleText), ODF_BIND(SoundCheckBox), ODF_BIND(SoundVolumeLabel),
        ODF_BIND(SoundVolumeSlider), ODF_BIND(UnitCheckBox), ODF_BIND(UnitLabel), ODF_BIND(SubtitlesCheckBox),
        ODF_BIND(SubtitlesLabel), ODF_BIND(ProviderLabel), ODF_BIND(EnviroCheckBox), ODF_BIND(EnviroLabel),
        ODF_BIND(PositionalCheckBox), ODF_BIND(PositionalLabel),
        ODF_BIND(NetworkPanel), ODF_BIND(BottomButtonPanel), ODF_BIND(OptionsOKButton), ODF_BIND(OptionsCancelButton),
    };
    return o->VideoPanel && o->BottomButtonPanel && o->OptionsCancelButton;
}

static void odf_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void odf_unicast(edict_t *ent) { (void)ent; }

bool opt_dialog_begin(optDialog_t *d) {
    edict_t *player = &g_edicts[0];
    setup_test_world();
    *d = (optDialog_t){
        .menu = hud.menu, .options = hud.options, .client = player->client, .connected = game.clients[0].connected,
        .write = gi.Write, .unicast = gi.unicast, .player = player,
    };
    memset(&hud.menu, 0, sizeof(hud.menu));
    if (!opt_dialog_load(&hud.options)) return false;
    UI_ConfigureGameMenuOptions(&hud.options);
    hud.menu.EscMenuMainPanel = UI_Spawn(FT_FRAME, NULL);
    hud.menu.EscMenuBackdrop = UI_Spawn(FT_FRAME, hud.menu.EscMenuMainPanel);
    player->client = &game.clients[0];
    player->client->connected = true;
    gi.Write = odf_write, gi.unicast = odf_unicast;
    return true;
}

void opt_dialog_end(optDialog_t *d) {
    gi.Write = d->write, gi.unicast = d->unicast;
    UI_ClearTemplates();
    hud.menu = d->menu, hud.options = d->options;
    d->player->client = d->client;
    game.clients[0].connected = d->connected;
}

void opt_dialog_command(optDialog_t const *d, cstring_t command) {
    char words[2][64] = { "", "" };
    int const argc = sscanf(command, "%63s %63s", words[0], words[1]);
    G_ClientCommand(d->player, (uint32_t)MAX(argc, 0), (cstring_t[]){ words[0], words[1] });
    /* Retail's EscMenuOptionsPanel fills the dialog (SetAllPoints), whatever height a page gives it. */
    hud.options.EscMenuOptionsPanel->Height = hud.menu.EscMenuMainPanel->Height;
}

bool opt_anchors_resolve(frameDef_t const *root) {
    frameDef_t const *tree[OPT_DIALOG_TREE];
    uint32_t const count = UI_CollectFrameTree(root, tree, OPT_DIALOG_TREE);
    T_ASSERT(count <= OPT_DIALOG_TREE);
    FOR_LOOP(i, MIN(count, OPT_DIALOG_TREE)) FOR_LOOP(p, FPP_COUNT) {
        frameDef_t const *to[2] = { tree[i]->Points.x[p].relativeTo, tree[i]->Points.y[p].relativeTo };
        FOR_LOOP(k, 2) {
            bool found = !to[k] || to[k] == tree[i]->Parent;
            FOR_LOOP(j, i) found = found || tree[j] == to[k];
            if (found) continue;
            fprintf(stderr, "t_options_dialog: %s anchors on %s, not written before it\n", tree[i]->Name, to[k]->Name);
            return false;
        }
    }
    return true;
}

bool opt_below(frameDef_t const *frame, frameDef_t const *above) {
    FOR_LOOP(i, FPP_COUNT) if (frame && above && frame->Points.y[i].used && frame->Points.y[i].relativeTo == above) return true;
    return false;
}

frameDef_t *opt_action(frameDef_t const *root, cstring_t action) {
    frameDef_t const *tree[OPT_DIALOG_TREE];
    uint32_t const count = UI_CollectFrameTree(root, tree, OPT_DIALOG_TREE);
    FOR_LOOP(i, MIN(count, OPT_DIALOG_TREE)) if (!strcmp(tree[i]->OnClick, action)) return (frameDef_t *)tree[i];
    return NULL;
}

frameDef_t *opt_control(frameDef_t const *root, cstring_t cvar) {
    static cstring_t const actions[] = { UI_WINDOW_CVAR_CHECKBOX_PREFIX, UI_WINDOW_CVAR_SLIDER_PREFIX, UI_WINDOW_CVAR_POPUP_PREFIX };
    frameDef_t const *tree[OPT_DIALOG_TREE];
    uint32_t const count = UI_CollectFrameTree(root, tree, OPT_DIALOG_TREE);
    FOR_LOOP(i, MIN(count, OPT_DIALOG_TREE)) FOR_LOOP(j, sizeof(actions) / sizeof(*actions)) {
        size_t const prefix = strlen(actions[j]), name = strlen(cvar);
        cstring_t const action = tree[i]->OnClick;
        if (!strncmp(action, actions[j], prefix) && !strncmp(action + prefix, cvar, name) &&
            (!action[prefix + name] || action[prefix + name] == ' ')) return (frameDef_t *)tree[i];
    }
    return NULL;
}

frameDef_t *opt_beside(frameDef_t const *root, frameDef_t const *box) {
    frameDef_t const *tree[OPT_DIALOG_TREE];
    uint32_t const count = UI_CollectFrameTree(root, tree, OPT_DIALOG_TREE);
    FOR_LOOP(i, MIN(count, OPT_DIALOG_TREE)) {
        framePoint_t const *mid = &tree[i]->Points.y[FPP_MID];
        if (box && tree[i]->Type == FT_TEXT && mid->used && mid->relativeTo == box) return (frameDef_t *)tree[i];
    }
    return NULL;
}

frameDef_t *opt_label(frameDef_t const *root, cstring_t cvar) {
    frameDef_t const *control = opt_control(root, cvar);
    if (!control || control->Type == FT_GLUECHECKBOX) return opt_beside(root, control);
    frameDef_t const *label = control->Points.y[FPP_MID].relativeTo;
    return label && label->Type == FT_TEXT ? (frameDef_t *)label : NULL;
}
#endif
