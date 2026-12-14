/* The main menu's Options pages fit the left panel (issue #1214): no shown control of a page reaches below the lowest
 * row retail itself laid out on that page (Chat Support on Gameplay, Occlusion on the pages copied from Video). */
#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "../menu/screens/options_local.h"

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

/* Every page tab (a shown text button in a backdrop of the control layer, OK and Cancel aside) lies on no other tab,
 * and its backdrop ends above OK's: the right box holds five, and a sixth (dev's Hotkeys tab beside Interface) landed
 * on OK. Hotkeys opens from the Gameplay page instead (options_hotkeys.c). */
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
        T_ASSERT(back.y + back.h <= ok.y + 0.0001f);
        FOR_LOOP(j, ntabs) T_ASSERT(rect[ntabs].y >= rect[j].y + rect[j].h - 0.0001f || rect[j].y >= rect[ntabs].y + rect[ntabs].h - 0.0001f);
        ntabs++;
    }
    T_EQ(ntabs, 5u); /* Gameplay, Video, Graphics, Interface, Sound */
    T_ASSERT(!UI_FindFrame("HotkeysButton"));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* The client's Gameplay popups (gameplay_rows) are the Interface page's: a fifth tab between Graphics and Sound, every
 * row in its own slot at the Video page's pitch, none below the floor and none on another. */
TEST(menu_options_layout, interface_page_holds_every_gameplay_row) {
    menuImport_t saved = mi;
    frameDef_t *panel, *button, *sound;
    cstring_t lowest = "";
    rect_t prev = { 0 }, rect;
    float floor_y, bottom;
    test_glue_setup();
    Cmd_ExecuteString("menu_options");
    test_glue_tick(1000);
    panel = UI_FindFrame("InterfacePanel");
    button = UI_FindFrame("InterfaceButton");
    sound = UI_FindFrame("SoundBackdrop");
    T_ASSERT(panel && button && sound && UI_FindFrame("ChatSupportLabel")->hidden);
    if (!panel || !button || !sound) {
        mi = saved;
        return;
    }
    T_STREQ(button->OnClick, "menu_options_interface");
    {
        bool below = false; /* Sound one step below the Interface tab */
        FOR_LOOP(i, FPP_COUNT) below |= sound->Points.y[i].used && sound->Points.y[i].relativeTo == UI_FindFrame("InterfaceBackdrop");
        T_ASSERT(below);
    }
    T_STREQ(UI_FindFrame("GraphicsButton")->Control.TabFocusNext, "InterfaceButton");
    T_STREQ(button->Control.TabFocusNext, "SoundButton");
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
