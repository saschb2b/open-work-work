/* test_menu_options_layout.c — the main menu's Options pages (docs/design/patterns/options-pages.md): each page holds its
 * settings in the order of common/options_pages.h, every control in one column and clear of its words, and ends inside
 * the left panel (issue #1214); a change on a control sets its cvar. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "../menu/screens/options_local.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

#define MOL_TREE 512 // frames; more than an Options page holds
#define MOL_LETTER 0.0075f // FDF units; a letter's width here, a little over what 1.29.2's font averages at 0.013
#define MOL_BESIDE 22 // letters of a label in the second column: "Reforged Player Colors" ends 8 of 1280 pixels short of the
                      // panel's frame, and one more letter ran into it

/* One line of a page as it was drawn: its words, and its control where it is a setting. */
typedef struct {
    frameDef_t *words, *control;
    rect_t text, box; /* a pop-up's box is the plate it stands on */
} molLine_t;

static refExport_t mol_renderer, *mol_base;
static char mol_cvar[2][64]; /* the last cvar set and its value */

/* The renderer here measures a text by its letters, colour codes left out, so a longer label is a wider one. */
static vec2_t mol_text_size(drawText_t const *dt) {
    uint32_t letters = 0;
    for (cstring_t c = dt->text ? dt->text : ""; *c;) {
        if (*c == '|' && (c[1] | 32) == 'c' && strlen(c) >= 10) c += 10;
        else if (*c == '|' && (c[1] | 32) == 'r') c += 2;
        else letters++, c++;
    }
    return MAKE(vec2_t, letters * MOL_LETTER, mol_base->GetTextSize(dt).y);
}

static refExport_t *mol_get_renderer(void) { return &mol_renderer; }

static void mol_cvar_set(cstring_t name, cstring_t value) {
    snprintf(mol_cvar[0], sizeof(mol_cvar[0]), "%s", name), snprintf(mol_cvar[1], sizeof(mol_cvar[1]), "%s", value);
}

/* The Options screen as the main menu opens it, on Gameplay. */
static void mol_open(void) {
    test_glue_setup();
    mol_base = mi.GetRenderer(), mol_renderer = *mol_base;
    mol_renderer.GetTextSize = mol_text_size;
    mi.GetRenderer = mol_get_renderer, mi.Cvar_Set = mol_cvar_set;
    Cmd_ExecuteString("menu_options");
    test_glue_tick(1000);
    UI_DrawFrame(UI_FindFrame("OptionsMenu"));
}

static frameDef_t *mol_panel(optionsPage_t const *page) {
    return OptionsPage_Find(UI_FindFrame("OptionsControlLayer"), page->name, "Panel");
}

/* Another page, opened by its button's command and drawn when the panels have changed over; NULL when there is none. */
static frameDef_t *mol_page(optionsPage_t const *page) {
    char command[64];
    snprintf(command, sizeof(command), "menu_options_%s", page->command);
    Cmd_ExecuteString(command);
    test_glue_tick(667), test_glue_tick(1), test_glue_tick(1000), test_glue_tick(1000); /* out, swap, in, landed */
    UI_DrawFrame(UI_FindFrame("OptionsMenu"));
    return mol_panel(page);
}

/* True when the frame and every frame above it are shown. */
static bool mol_shown(frameDef_t const *frame) {
    for (; frame; frame = frame->Parent)
        if (frame->hidden) return false;
    return true;
}

/* True when the page's line `i` was drawn, its words and its control. */
static bool mol_line(frameDef_t *panel, optionsPage_t const *page, uint32_t i, molLine_t *out) {
    optionsControl_t const *control = page->lines[i].control;
    char part[16];
    snprintf(part, sizeof(part), "Line%u", (unsigned)i);
    *out = (molLine_t){ .words = control ? OptionsPage_Find(panel, control->cvar, "Label") : OptionsPage_Find(panel, page->name, part) };
    if (!out->words || !mol_shown(out->words) || !UI_FrameLaidOutRect(out->words, &out->text)) return false;
    if (!control) return true;
    out->control = OptionsPage_Control(panel, control);
    return out->control && mol_shown(out->control) &&
           UI_FrameLaidOutRect(control->kind == OPT_CHOICE ? out->control->Parent : out->control, &out->box);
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

/* The bottom of the lowest row retail has in the left panel, Chat Support on its Gameplay page: the page hides it, so it
 * is shown for the measure. */
static float mol_floor(void) {
    frameDef_t *label = UI_FindFrame("ChatSupportLabel"), *back = UI_FindFrame("ChatSupportBackdrop");
    bool const hid[2] = { label->hidden, back->hidden };
    rect_t a = { 0 }, b = { 0 };
    UI_SetHidden(label, false), UI_SetHidden(back, false);
    UI_DrawFrame(UI_FindFrame("OptionsMenu"));
    T_ASSERT(UI_FrameLaidOutRect(label, &a) && UI_FrameLaidOutRect(back, &b));
    UI_SetHidden(label, hid[0]), UI_SetHidden(back, hid[1]);
    UI_DrawFrame(UI_FindFrame("OptionsMenu"));
    return MAX(a.y + a.h, b.y + b.h);
}

/* True when the page ends above the floor; says what does not. */
static bool mol_ends_above(frameDef_t const *panel, float floor_y) {
    cstring_t lowest = "";
    float const bottom = mol_bottom(panel, &lowest);
    if (bottom > floor_y + 0.0001f) fprintf(stderr, "menu_options_layout: %s ends at %.4f, below %.4f\n", lowest, bottom, floor_y);
    return bottom > 0 && bottom <= floor_y + 0.0001f;
}

/* Retail's Gameplay page ends with the Chat Support row below Game Port: rows copied below it ran off the panel. */
TEST(menu_options_layout, gameplay_page_ends_above_the_retail_floor) {
    menuImport_t saved = mi;
    mol_open();
    T_ASSERT(mol_ends_above(UI_FindFrame("GameplayPanel"), mol_floor()));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* The buttons stand in the order of the pages, none on another, the first on the screen and the last above OK's box: the
 * retail column holds five, and a sixth landed on OK, so the column starts one button higher. Each opens its page, the
 * keyboard goes down them to OK, and no two of the screen's buttons answer to the same key. Hotkeys opens from the
 * Gameplay page instead (options_hotkeys.c). */
TEST(menu_options_layout, every_tab_sits_above_ok) {
    menuImport_t saved = mi;
    frameDef_t const *tree[MOL_TREE], *keyed[MOL_TREE], *layer;
    uint32_t count, ntabs = 0, nkeys = 0;
    rect_t ok = { 0 }, back, rect, above = { 0 };
    mol_open();
    layer = UI_FindFrame("OptionsControlLayer");
    T_ASSERT(layer && UI_FrameLaidOutRect(UI_FindFrame("OKBackdrop"), &ok));
    count = layer ? UI_CollectFrameTree(layer, tree, MOL_TREE) : 0;
    FOR_LOOP(i, count) {
        frameDef_t const *f = tree[i];
        if (f->Type != FT_GLUETEXTBUTTON || !mol_shown(f)) continue;
        FOR_LOOP(k, nkeys) T_ASSERT(strcmp(keyed[k]->Control.ShortcutKey, f->Control.ShortcutKey));
        if (f->Control.ShortcutKey[0]) keyed[nkeys++] = f;
        ntabs += f->Parent->Type == FT_BACKDROP && f->Parent->Parent == layer;
    }
    T_EQ(ntabs, OPTP_COUNT + 2u); /* OK and Cancel */
    FOR_LOOP(i, OPTP_COUNT) {
        char command[64];
        frameDef_t *tab = OptionsPage_Find((frameDef_t *)layer, options_pages[i].name, "Button");
        T_ASSERT(tab && mol_shown(tab) && UI_FrameLaidOutRect(tab, &rect) && UI_FrameLaidOutRect(tab->Parent, &back));
        if (!tab) continue;
        if (back.y + back.h > ok.y + 0.0001f) fprintf(stderr, "menu_options_layout: %s reaches OK's box\n", tab->Name);
        T_ASSERT(back.y >= 0 && back.y + back.h <= ok.y + 0.0001f && rect.y >= above.y + above.h - 0.0001f);
        above = rect;
        snprintf(command, sizeof(command), "menu_options_%s", options_pages[i].command);
        T_STREQ(tab->OnClick, command);
        if (i + 1 < OPTP_COUNT) snprintf(command, sizeof(command), "%sButton", options_pages[i + 1].name);
        T_STREQ(tab->Control.TabFocusNext, i + 1 < OPTP_COUNT ? command : "OKButton");
    }
    T_STREQ(UI_FindFrame("MultiplayerButton")->Control.ShortcutKey, "M");
    T_ASSERT(!UI_FindFrame("HotkeysButton"));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Each page shows its settings and no other's, in the order of the list: each line below the one above it, or right of it
 * where the list says so, its words clear of its control, and the lot left of the buttons and above the floor. The
 * controls of every page start at one place, Display's included, so nothing jumps from page to page. A pop-up used to
 * hang from the end of its page's first label. */
TEST(menu_options_layout, pages_hold_their_settings_in_one_column) {
    menuImport_t saved = mi;
    rect_t tabs = { 0 }, display = { 0 }, rect;
    float floor_y;
    mol_open();
    floor_y = mol_floor();
    T_ASSERT(mol_page(&options_pages[OPTP_VIDEO]) && UI_FrameLaidOutRect(UI_FindFrame("ResolutionMenu"), &display));
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("GameplayBackdrop"), &tabs));
    for (uint32_t p = OPTP_GAMEPLAY + 1; p < OPTP_COUNT; p++) {
        optionsPage_t const *page = &options_pages[p];
        frameDef_t *panel = mol_page(page), *title = OptionsPage_Find(panel, page->name, "Title");
        molLine_t line, above = { 0 };
        T_ASSERT(panel && mol_shown(panel));
        if (!panel) continue;
        FOR_LOOP(other, OPTP_COUNT) T_ASSERT(mol_panel(&options_pages[other])->hidden == (other != p));
        T_ASSERT(!page->title || (title && mol_shown(title) && !strcmp(title->Text, page->title)));
        FOR_LOOP(i, page->count) {
            optionsLine_t const *want = &page->lines[i];
            bool const drawn = mol_line(panel, page, i, &line), beside = want->flags & OPTF_BESIDE;
            if (!drawn) fprintf(stderr, "menu_options_layout: line %u of %s is not drawn\n", (unsigned)i, page->name);
            T_ASSERT(drawn);
            if (!drawn) continue;
            T_STREQ(line.words->Text, UI_GetString(want->control ? want->control->label : want->text));
            T_ASSERT(line.text.x + line.text.w <= tabs.x && line.box.x + line.box.w <= tabs.x);
            if (beside) {
                T_FEQ(line.box.y, above.box.y, 0.0001f);
                T_ASSERT(line.box.x >= above.text.x + above.text.w);
                T_ASSERT(strlen(line.words->Text) <= MOL_BESIDE);
            } else {
                T_ASSERT(line.text.y >= above.text.y + above.text.h - 0.0001f);
            }
            switch (OptionsPage_Shape(want)) {
                case OPTS_CHECK: T_ASSERT(line.text.x >= line.box.x + line.box.w); break;
                case OPTS_ROW:
                    T_ASSERT(line.text.x + line.text.w <= line.box.x);
                    T_ASSERT(UI_FrameLaidOutRect(line.control, &rect));
                    T_FEQ(rect.x, display.x, 0.0001f);
                    T_FEQ(rect.w, display.w, 0.0001f);
                    T_FEQ(rect.y + rect.h * 0.5f, line.text.y + line.text.h * 0.5f, 0.0015f); /* the plate's own offset */
                    break;
                default: break;
            }
            if (!beside) above = line;
        }
        T_ASSERT(mol_ends_above(panel, floor_y));
    }
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* What the player does on a control goes into its cvar; until then it shows what a new player has. So seeing and being
 * seen on the Multiplayer page are both ticked until the player opts out (docs/games/warcraft-3/ally-plans.md). */
TEST(menu_options_layout, a_change_on_a_control_sets_its_cvar) {
    menuImport_t saved = mi;
    mol_open();
    for (uint32_t p = OPTP_GAMEPLAY + 1; p < OPTP_COUNT; p++) FOR_LOOP(i, options_pages[p].count) {
        optionsControl_t const *want = options_pages[p].lines[i].control;
        frameDef_t *control = want ? OptionsPage_Control(mol_panel(&options_pages[p]), want) : NULL, *menu, *title;
        char action[64];
        T_ASSERT(!want || control);
        /* Lists of this machine's own names: Output Device in test_menu_fdf.c, Muted Players in test_menu_options_cancel.c. */
        if (!control || (want->kind == OPT_CHOICE && !want->items)) continue;
        mol_cvar[0][0] = mol_cvar[1][0] = '\0';
        if (want->kind == OPT_CHOICE) {
            menu = UI_PopupMenuFrame(control), title = UI_PopupTitleTextFrame(control);
            snprintf(action, sizeof(action), "seta %s %%u", want->cvar);
            T_ASSERT(menu && title && menu->Menu.ItemCount == want->count);
            T_STREQ(menu ? menu->OnClick : "", action);
            FOR_LOOP(k, menu ? MIN(menu->Menu.ItemCount, want->count) : 0) {
                T_STREQ(menu->Menu.Items[k].text, UI_GetString(want->items[k].text));
                T_EQ(menu->Menu.Items[k].value, want->items[k].value);
                if (want->items[k].value == (int32_t)want->fallback) T_STREQ(title ? title->Text : "", menu->Menu.Items[k].text);
            }
        } else if (want->kind <= OPT_UNCHECK) {
            /* "Select up to 24 units" writes 12 or 24, every other checkbox 0 or 1. */
            int32_t const plain[] = { want->kind != OPT_CHECK, want->kind == OPT_CHECK };
            T_ASSERT(!!(control->ui_flags & UIFLAG_CHECKED) == OptionsCheck_Ticked(want, want->fallback));
            FOR_LOOP(click, 2) {
                bool const ticked = !(control->ui_flags & UIFLAG_CHECKED);
                control->ui_flags ^= UIFLAG_CHECKED;
                optionsMenuScreen.refresh(0);
                T_STREQ(mol_cvar[0], want->cvar);
                T_EQ(atoi(mol_cvar[1]), want->items ? want->items[ticked].value : plain[ticked]);
            }
        } else {
            T_FEQ(control->Slider.InitialValue, want->fallback * control->Slider.MaxValue, 0.001f);
            control->Slider.InitialValue = control->Slider.MaxValue * 0.4f;
            optionsMenuScreen.refresh(0);
            T_STREQ(mol_cvar[0], want->cvar);
            T_STREQ(mol_cvar[1], "0.40");
        }
    }
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Reforged Graphics: six checkboxes, each with its two pictures in line with it and right of its words, no picture on
 * another or on the page buttons, numbered from the first line's classic one. */
TEST(menu_options_layout, each_kind_of_reforged_art_has_its_pair) {
    menuImport_t saved = mi;
    rect_t tabs = { 0 }, choose = { 0 }, line = { 0 }, above = { 0 };
    uint32_t pairs = 0;
    float floor_y;
    mol_open();
    floor_y = mol_floor();
    frameDef_t *quality = mol_page(&options_pages[OPTP_QUALITY]), *button = OptionsPage_Find(quality, "Reforged", "Button");
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("GameplayBackdrop"), &tabs));
    T_ASSERT(button && UI_FrameLaidOutRect(button, &choose) && choose.x + choose.w <= tabs.x);
    T_ASSERT(UI_FrameLaidOutRect(OptionsPage_Find(quality, "fs_reforged", "Label"), &line) && line.x + line.w <= choose.x);
    frameDef_t *panel = mol_page(&options_reforged);
    T_ASSERT(panel && mol_shown(panel) && quality->hidden);
    T_ASSERT(mol_ends_above(panel, floor_y));
    FOR_LOOP(i, options_reforged.count) {
        optionsControl_t const *control = options_reforged.lines[i].control;
        rect_t box, words, picture[2];
        char text[32];
        if (!control) continue;
        T_ASSERT(UI_FrameLaidOutRect(OptionsPage_Control(panel, control), &box));
        T_ASSERT(UI_FrameLaidOutRect(OptionsPage_Find(panel, control->cvar, "Label"), &words));
        FOR_LOOP(k, 2) {
            frameDef_t *frame = OptionsPage_Find(panel, control->cvar, k ? "Reforged" : "Classic");
            T_ASSERT(frame && mol_shown(frame) && UI_FrameLaidOutRect(frame, &picture[k]));
            snprintf(text, sizeof(text), UI_SAMPLE_PREFIX "%u", (unsigned)(pairs * 2 + k));
            T_STREQ(frame ? frame->Text : "", text);
            T_FEQ(picture[k].y + picture[k].h / 2, box.y + box.h / 2, 0.0001f);
            T_ASSERT(picture[k].y >= above.y + above.h);
        }
        T_ASSERT(words.x + words.w <= picture[0].x && picture[0].x + picture[0].w <= picture[1].x);
        T_ASSERT(picture[1].x + picture[1].w <= tabs.x);
        above = picture[0], pairs++;
    }
    T_EQ(pairs, OPTC_REFORGED_EFFECTS - OPTC_REFORGED_ENVIRONMENT + 1u);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
