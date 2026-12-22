#ifdef BZ_TESTS
/* Esc, Options, Multiplayer: the in-game half of the page both Options screens make of multiplayer_lines
 * (common/multiplayer_options.h), and the list of pages, one button longer than retail's dialog has room for. The main
 * menu's half is tests/test_menu_options_layout.c's. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_menu_options.h"
void setup_test_world(void);
/* t_options_video.c: the fixture, which has the Gameplay frames the page is made of, and its anchor checks. */
bool opt_video_load(EscMenuOptionsPanel_t *o);
bool opt_anchors_resolve(frameDef_t const *root);
bool opt_below(frameDef_t const *frame, frameDef_t const *above);

#define OMP_LIST_TOP 0.067f // FDF units; the first button below the dialog's upper edge, as in the fixture and retail
#define OMP_STEP 0.037f     // FDF units; a button (0.035) and the gap above it (0.002)
#define OMP_PREVIOUS 0.065f // FDF units; retail's Previous Menu, a button 0.03 over the dialog's lower edge, up to its top

/* The page from the top: the line's name, the cvar its checkbox sets on the client (NULL: words alone), what it says. */
static struct { cstring_t name, cvar, words; } const omp_page[] = {
    { "AllyPlansHeading", NULL, "Show me what my allies are planning:" },
    { "AllyCursors", "cl_ally_cursors", "Their cursors" },
    { "AllyOrders", "cl_ally_orders", "Their next orders and buildings" },
    { "AllySelections", "cl_ally_selections", "What they have selected" },
    { "SharePlansHeading", NULL, "Show my allies what I am planning:" },
    { "SharePlans", "cl_share_plans", "My cursor, orders and selections" },
    { "SharePlansNote", NULL, "Enemies and observers see none of it." },
};

static void omp_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void omp_unicast(edict_t *ent) { (void)ent; }

static frameDef_t *omp_part(frameDef_t *panel, cstring_t name, cstring_t part) {
    char text[sizeof(panel->Name)];
    snprintf(text, sizeof(text), "%s%s", name, part);
    return UI_FindChildFrame(panel, text);
}

/* Each line hangs from the one above it, and each checkbox sets its own cvar and says beside it what for. */
TEST(wc3_options_multiplayer, the_page_says_who_sees_whose_plans) {
    EscMenuOptionsPanel_t const saved = hud.options;
    EscMenuOptionsPanel_t *o = &hud.options;
    char action[80];

    setup_test_world();
    T_ASSERT(opt_video_load(o));
    UI_ConfigureGameMenuVideo(o);
    frameDef_t *panel = UI_GameMenuCopiedPanel(o, "Multiplayer"), *title = panel ? omp_part(panel, "MultiplayerTitle", "") : NULL;
    T_NOT_NULL(title);
    if (title) {
        frameDef_t *above = NULL;
        T_STREQ(title->Text, "Multiplayer Options");
        T_ASSERT(panel->Parent == o->VideoPanel->Parent && opt_below(title, o->EscMenuOptionsPanel));
        FOR_LOOP(i, sizeof(omp_page) / sizeof(*omp_page)) {
            cstring_t const cvar = omp_page[i].cvar;
            frameDef_t *line = omp_part(panel, omp_page[i].name, cvar ? "CheckBox" : "");
            frameDef_t *words = cvar ? omp_part(panel, omp_page[i].name, "Label") : line;
            T_ASSERT(line && words && opt_below(line, above ? above : o->EscMenuOptionsPanel));
            if (!line || !words) break;
            T_STREQ(words->Text, omp_page[i].words);
            snprintf(action, sizeof(action), UI_WINDOW_CVAR_CHECKBOX_PREFIX "%s", cvar ? cvar : "");
            if (cvar) T_STREQ(line->OnClick, action);
            if (cvar) T_ASSERT(!line->disabled && opt_below(words, line));
            above = line;
        }
        T_STREQ(o->GameplayTitleText->Text, "Gameplay Options"); /* the page is of copies */
        T_STREQ(o->TooltipsLabel->Text, "Enhanced Tooltips");
        T_STREQ(o->TooltipsCheckBox->OnClick, "");
    }
    UI_ClearTemplates();
    hud.options = saved;
}

/* Its tab stands between Interface and Sound, and its command shows it alone. The list then has seven buttons, one more
 * than retail's dialog holds above Previous Menu: the dialog is a button taller while the list is up. */
TEST(wc3_options_multiplayer, its_tab_and_its_command_show_it_alone) {
    EscMenuMainPanelGame_t const saved_menu = hud.menu;
    EscMenuOptionsPanel_t const saved = hud.options;
    EscMenuOptionsPanel_t *o = &hud.options;
    bool const connected = game.clients[0].connected;
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.unicast) const unicast = gi.unicast;
    edict_t *player = &g_edicts[0];
    frameDef_t const *tree[128];
    uint32_t buttons = 0;

    setup_test_world();
    memset(&hud.menu, 0, sizeof(hud.menu));
    T_ASSERT(opt_video_load(o));
    UI_ConfigureGameMenuVideo(o);
    frameDef_t *panel = UI_GameMenuCopiedPanel(o, "Multiplayer"), *tab = UI_FindChildFrame(o->OptionsPanel, "MultiplayerButton");
    T_ASSERT(panel && tab);
    if (panel && tab) {
        T_STREQ(tab->OnClick, MENU_OPTIONS_PAGE_COMMAND "multiplayer");
        T_STREQ(UI_FindChildFrame(tab, "VideoButtonText")->Text, "|CffffffffM|Rultiplayer");
        T_STREQ(tab->Control.ShortcutKey, "M");
        T_STREQ(tab->Control.TabFocusNext, "SoundButton");
        T_ASSERT(!tab->disabled && opt_below(tab, UI_FindChildFrame(o->OptionsPanel, "InterfaceButton")));

        hud.menu.EscMenuMainPanel = UI_Spawn(FT_FRAME, NULL);
        hud.menu.EscMenuBackdrop = UI_Spawn(FT_FRAME, hud.menu.EscMenuMainPanel);
        player->client = &game.clients[0];
        player->client->connected = true;
        gi.Write = omp_write, gi.unicast = omp_unicast;
        G_ClientCommand(player, 1, (cstring_t[]){ "wc3_menu_options_multiplayer" });
        T_ASSERT(!panel->hidden && o->VideoPanel->hidden && o->GameplayPanel->hidden && o->OptionsPanel->hidden);
        T_ASSERT(UI_GameMenuCopiedPanel(o, "Interface")->hidden && UI_GameMenuCopiedPanel(o, "Graphics")->hidden);
        T_ASSERT(opt_anchors_resolve(o->EscMenuOptionsPanel));
        float const page = hud.menu.EscMenuMainPanel->Height;

        G_ClientCommand(player, 1, (cstring_t[]){ "wc3_menu_options" });
        T_ASSERT(panel->hidden && !o->OptionsPanel->hidden && opt_anchors_resolve(o->EscMenuOptionsPanel));
        uint32_t const count = UI_CollectFrameTree(o->OptionsPanel, tree, 128);
        FOR_LOOP(i, count) buttons += tree[i]->Type == FT_GLUETEXTBUTTON;
        T_EQ(buttons, 7);
        T_FEQ(hud.menu.EscMenuMainPanel->Height, page + OMP_STEP, 0.0001f);
        T_FEQ(hud.menu.EscMenuBackdrop->Height, hud.menu.EscMenuMainPanel->Height, 0.0001f);
        T_ASSERT(OMP_LIST_TOP + (float)buttons * OMP_STEP < hud.menu.EscMenuMainPanel->Height - OMP_PREVIOUS);
        gi.Write = write, gi.unicast = unicast;
    }
    UI_ClearTemplates();
    hud.menu = saved_menu, hud.options = saved;
    game.clients[0].connected = connected;
}
#endif
