/* The main menu's Options pages fit the left panel (issue #1214): no shown control of a page reaches below the lowest
 * row retail itself laid out on that page (Chat Support on Gameplay and on the Multiplayer page made of its rows,
 * Occlusion on the pages copied from Video). */
#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "../menu/screens/options_local.h"
#include "common/multiplayer_options.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

#define MOL_TREE 512 // frames; more than an Options page holds, its copied rows included

/* True when the frame and every frame above it are shown. */
static bool mol_shown(frameDef_t const *frame) {
    for (; frame; frame = frame->Parent)
        if (frame->hidden) return false;
    return true;
}

/* The page's frames laid out in the last draw: the bottom edge of the lowest one, and its name. */
static float mol_bottom(frameDef_t const *page, cstring_t *lowest) {
    frameDef_t const *tree[MOL_TREE];
    uint32_t const count = UI_CollectFrameTree(page, tree, MOL_TREE);
    float bottom = 0;
    rect_t rect;
    FOR_LOOP(i, count) {
        if (tree[i] == page || !mol_shown(tree[i]) || !UI_FrameLaidOutRect(tree[i], &rect) || rect.y + rect.h <= bottom)
            continue;
        bottom = rect.y + rect.h, *lowest = tree[i]->Name;
    }
    return bottom;
}

/* The bottom of the lowest of a page's retail rows, `label` and `back`, shown for the measure if the page hides them:
 * retail laid each page out to end inside the panel. */
static float mol_floor(frameDef_t *label, frameDef_t *back) {
    bool const hid[2] = { label->hidden, back->hidden };
    rect_t a = { 0 }, b = { 0 };
    UI_SetHidden(label, false), UI_SetHidden(back, false);
    UI_DrawFrame(UI_FindFrame("OptionsMenu"));
    T_ASSERT(UI_FrameLaidOutRect(label, &a) && UI_FrameLaidOutRect(back, &b));
    UI_SetHidden(label, hid[0]), UI_SetHidden(back, hid[1]);
    UI_DrawFrame(UI_FindFrame("OptionsMenu"));
    return MAX(a.y + a.h, b.y + b.h);
}

/* Retail's Gameplay page ends with the Chat Support row below Game Port: rows copied below it ran off the panel. */
TEST(menu_options_layout, gameplay_page_ends_above_the_retail_floor) {
    menuImport_t saved = mi;
    cstring_t lowest = "";
    float floor_y, bottom;
    test_glue_setup();
    Cmd_ExecuteString("menu_options");
    test_glue_tick(1000);
    OptionsMenu_ShowGameplay();
    floor_y = mol_floor(UI_FindFrame("ChatSupportLabel"), UI_FindFrame("ChatSupportBackdrop"));
    bottom = mol_bottom(UI_FindFrame("GameplayPanel"), &lowest);
    if (bottom > floor_y + 0.0001f) fprintf(stderr, "menu_options_layout: %s ends at %.4f, below %.4f\n", lowest, bottom, floor_y);
    T_ASSERT(bottom > 0 && bottom <= floor_y + 0.0001f);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* True when one of the frame's vertical anchors is on `on`. */
static bool mol_hangs(frameDef_t const *frame, frameDef_t const *on) {
    FOR_LOOP(i, FPP_COUNT) if (frame && on && frame->Points.y[i].used && frame->Points.y[i].relativeTo == on) return true;
    return false;
}

/* Every page tab (a shown text button in a backdrop of the control layer, OK and Cancel aside) lies on no other tab,
 * and its backdrop ends above OK's and begins on the screen: the retail column holds five, and a sixth landed on OK, so
 * the column starts one tab higher. Hotkeys opens from the Gameplay page instead (options_hotkeys.c). */
TEST(menu_options_layout, every_tab_sits_above_ok) {
    menuImport_t saved = mi;
    frameDef_t const *tree[MOL_TREE], *layer;
    uint32_t count, ntabs = 0;
    rect_t ok, back, rect[MOL_TREE];
    test_glue_setup();
    Cmd_ExecuteString("menu_options");
    test_glue_tick(1000);
    UI_DrawFrame(UI_FindFrame("OptionsMenu"));
    layer = UI_FindFrame("OptionsControlLayer");
    T_ASSERT(layer && UI_FrameLaidOutRect(UI_FindFrame("OKBackdrop"), &ok));
    count = layer ? UI_CollectFrameTree(layer, tree, MOL_TREE) : 0;
    FOR_LOOP(i, count) {
        frameDef_t const *f = tree[i];
        if (f->Type != FT_GLUETEXTBUTTON || !f->Parent || f->Parent->Type != FT_BACKDROP || f->Parent->Parent != layer ||
            !strcmp(f->Name, "OKButton") || !strcmp(f->Name, "CancelButton") || !mol_shown(f) || ntabs >= MOL_TREE)
            continue;
        T_ASSERT(UI_FrameLaidOutRect(f, &rect[ntabs]) && UI_FrameLaidOutRect(f->Parent, &back));
        if (back.y + back.h > ok.y + 0.0001f) fprintf(stderr, "menu_options_layout: %s reaches OK's box\n", f->Parent->Name);
        T_ASSERT(back.y >= 0 && back.y + back.h <= ok.y + 0.0001f);
        FOR_LOOP(j, ntabs) T_ASSERT(rect[ntabs].y >= rect[j].y + rect[j].h - 0.0001f || rect[j].y >= rect[ntabs].y + rect[ntabs].h - 0.0001f);
        ntabs++;
    }
    T_EQ(ntabs, 6u); /* Gameplay, Video, Graphics, Interface, Multiplayer, Sound */
    T_ASSERT(!UI_FindFrame("HotkeysButton"));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* The client's Gameplay popups (gameplay_rows) are the Interface page's: a tab below Graphics, every row in its own slot
 * at the Video page's pitch, none below the floor and none on another. */
TEST(menu_options_layout, interface_page_holds_every_gameplay_row) {
    menuImport_t saved = mi;
    frameDef_t *panel, *button;
    cstring_t lowest = "";
    rect_t prev = { 0 }, rect;
    float floor_y, bottom;
    test_glue_setup();
    Cmd_ExecuteString("menu_options");
    test_glue_tick(1000);
    panel = UI_FindFrame("InterfacePanel");
    button = UI_FindFrame("InterfaceButton");
    T_ASSERT(panel && button && UI_FindFrame("ChatSupportLabel")->hidden);
    if (!panel || !button) {
        mi = saved;
        return;
    }
    T_STREQ(button->OnClick, "menu_options_interface");
    T_ASSERT(mol_hangs(UI_FindFrame("InterfaceBackdrop"), UI_FindFrame("GraphicsBackdrop")));
    T_STREQ(UI_FindFrame("GraphicsButton")->Control.TabFocusNext, "InterfaceButton");
    Cmd_ExecuteString("menu_options_interface");
    test_glue_tick(667), test_glue_tick(1), test_glue_tick(1000), test_glue_tick(1000); /* out, swap, in, landed */
    T_ASSERT(!panel->hidden && UI_FindFrame("GameplayPanel")->hidden);
    /* the Video panel's lowest row, Occlusion, is the floor of every page copied from it */
    floor_y = mol_floor(OptionsGfx_Find(panel, "Interface", "Occlusion", "Label"), OptionsGfx_Find(panel, "Interface", "Occlusion", "Backdrop"));
    FOR_LOOP(i, OPT_SLOTS) {
        frameDef_t *label = OptionsGfx_Find(panel, "Interface", opt_slots[i], "Label");
        frameDef_t *menu = OptionsGfx_Find(panel, "Interface", opt_slots[i], "PopupMenuMenu");
        T_ASSERT(label && menu && label->hidden == (i >= GAMEPLAY_ROW_COUNT));
        if (!label || !menu || i >= GAMEPLAY_ROW_COUNT) continue;
        T_STREQ(label->Text, gameplay_rows[i].label);
        T_EQ(menu->Menu.ItemCount, gameplay_rows[i].count);
        T_ASSERT(UI_FrameLaidOutRect(label, &rect));
        T_ASSERT(!i || (rect.y > prev.y && rect.y >= prev.y + prev.h - 0.0001f)); /* each label below the last */
        prev = rect;
    }
    bottom = mol_bottom(panel, &lowest);
    if (bottom > floor_y + 0.0001f) fprintf(stderr, "menu_options_layout: %s ends at %.4f, below %.4f\n", lowest, bottom, floor_y);
    T_ASSERT(bottom > prev.y && bottom <= floor_y + 0.0001f);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

static char mol_cvar[2][64]; /* the last cvar set and its value */
static void mol_cvar_set(cstring_t name, cstring_t value) {
    snprintf(mol_cvar[0], sizeof(mol_cvar[0]), "%s", name), snprintf(mol_cvar[1], sizeof(mol_cvar[1]), "%s", value);
}

/* What allies see of each other has a page of its own between Interface and Sound: the shared list from the top, each
 * line below the last, a checkbox's words beside it, and each box its own cvar. Being seen is on until a player opts
 * out, seeing off until one turns it on (docs/games/warcraft-3/ally-plans.md). */
TEST(menu_options_layout, multiplayer_page_says_who_sees_whose_plans) {
    menuImport_t saved = mi;
    frameDef_t *panel, *button;
    frameDef_t const *above;
    cstring_t lowest = "";
    float floor_y, bottom;
    test_glue_setup();
    mi.Cvar_Set = mol_cvar_set;
    Cmd_ExecuteString("menu_options");
    test_glue_tick(1000);
    panel = UI_FindFrame("MultiplayerPanel"), button = UI_FindFrame("MultiplayerButton");
    T_ASSERT(panel && button);
    if (!panel || !button) {
        mi = saved;
        return;
    }
    T_STREQ(button->OnClick, "menu_options_multiplayer");
    T_STREQ(button->Control.ShortcutKey, "M");
    T_STREQ(UI_FindFrame("InterfaceButton")->Control.TabFocusNext, "MultiplayerButton");
    T_STREQ(button->Control.TabFocusNext, "SoundButton");
    T_ASSERT(mol_hangs(UI_FindFrame("MultiplayerBackdrop"), UI_FindFrame("InterfaceBackdrop")));
    T_ASSERT(mol_hangs(UI_FindFrame("SoundBackdrop"), UI_FindFrame("MultiplayerBackdrop")));
    T_ASSERT(panel->hidden);
    floor_y = mol_floor(UI_FindFrame("ChatSupportLabel"), UI_FindFrame("ChatSupportBackdrop")); /* Gameplay is up */
    Cmd_ExecuteString("menu_options_multiplayer");
    test_glue_tick(667), test_glue_tick(1), test_glue_tick(1000), test_glue_tick(1000); /* out, swap, in, landed */
    T_ASSERT(!panel->hidden && UI_FindFrame("GameplayPanel")->hidden && UI_FindFrame("InterfacePanel")->hidden);
    above = UI_FindChildFrame(panel, "MultiplayerTitle");
    T_STREQ(above ? above->Text : "", "Multiplayer Options");
    FOR_LOOP(i, MULTIPLAYER_LINE_COUNT) {
        optionsLine_t const *line = &multiplayer_lines[i];
        bool const check = line->kind == OPTL_CHECK;
        optionsControl_t const *row = check ? &options_controls[line->control] : NULL;
        frameDef_t *box = OptionsLine_CheckBox(panel, line), *at = check ? box : UI_FindChildFrame(panel, line->name);
        frameDef_t *words = check ? OptionsGfx_Find(panel, "", line->name, "Label") : at;
        T_ASSERT(at && words && mol_shown(at) && mol_shown(words) && mol_hangs(at, above));
        if (!at || !words) continue;
        T_STREQ(words->Text, check ? row->label : line->text);
        above = at;
        if (!check) continue;
        T_ASSERT(words->Points.x[FPP_MIN].used && words->Points.x[FPP_MIN].relativeTo == box);
        T_EQ(!!(box->ui_flags & UIFLAG_CHECKED), line->control == OPTC_SHARE_PLANS);
        FOR_LOOP(click, 2) {
            bool const on = !(box->ui_flags & UIFLAG_CHECKED);
            box->ui_flags ^= UIFLAG_CHECKED;
            mol_cvar[0][0] = '\0';
            optionsMenuScreen.refresh(0);
            T_STREQ(mol_cvar[0], row->cvar);
            T_STREQ(mol_cvar[1], on ? "1" : "0");
        }
    }
    bottom = mol_bottom(panel, &lowest);
    if (bottom > floor_y + 0.0001f) fprintf(stderr, "menu_options_layout: %s ends at %.4f, below %.4f\n", lowest, bottom, floor_y);
    T_ASSERT(bottom > 0 && bottom <= floor_y + 0.0001f);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
