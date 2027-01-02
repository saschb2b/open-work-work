#ifdef BZ_TESTS
/* Esc, Options: the list and every page keep the rules both Options screens follow (docs/design/patterns/options-pages.md).
 * Two states are a checkbox, three or more named choices a pop-up and a range a slider. The pop-ups and sliders of all
 * pages stand in one column that ends where retail's read-only values end. The column used to hang from where the first
 * label's words end, so a label longer than retail's "Particles:" pushed every pop-up over the dialog's frame. */
#include <ctype.h>
#include <math.h>
#include "test.h"
#include "t_options_dialog.h"
#include "common/options_keys.h"

#define OPG_CHOICES 8 // values; the most a pop-up's action carries to the client (MAX_WINDOW_CVAR_STOPS, client/cl_window.c)
#define OPG_LETTER 0.0057f // FDF units; the dialog's 0.011 letters on average, on the wide side, so words are never taken for shorter
#define OPG_UNKNOWN 1e6f   // FDF units; an edge that depends on how wide some words are drawn
#define OPG_NEAR 0.0001f   // FDF units; a tenth of a pixel at 720 lines
#define OPG_SCREEN 0.6f    // FDF units; the height of the 4:3 frame the dialog is laid out in

/* A frame's width or height: a text's without one of its own is its words', whose width no layout may count on. Each of
 * its lines, broken by "|n" or for want of room, is one font size tall. */
static float opg_size(frameDef_t const *frame, bool y) {
    float const size = y ? frame->Height : frame->Width;
    cstring_t text = frame->Text ? frame->Text : "", brk;
    float lines = 0;
    if (size > 0 || frame->Type != FT_TEXT) return size;
    if (!y) return OPG_UNKNOWN;
    do {
        brk = strstr(text, "|n");
        float const letters = (float)(brk ? (size_t)(brk - text) : strlen(text));
        lines += MAX(1.0f, frame->Width > 0 ? ceilf(letters * OPG_LETTER / frame->Width) : 1.0f);
        text = brk ? brk + 2 : NULL;
    } while (text);
    return frame->Font.Size * lines;
}

/* One edge of a frame (FPP_MIN is left or top) in FDF units from the dialog's upper left corner, down for y; beyond
 * OPG_UNKNOWN / 4 either way when it depends on how wide some words are drawn. */
static float opg_edge(frameDef_t const *frame, bool y, uint32_t side) {
    framePoint_t const *at = y ? frame->Points.y : frame->Points.x;
    float const size = opg_size(frame, y);
    float edge = OPG_UNKNOWN;
    if (!strcmp(frame->Name, "EscMenuOptionsPanel")) return size * (float)side / 2.0f;
    FOR_LOOP(p, FPP_COUNT) {
        if (!at[p].used) continue;
        edge = opg_edge(at[p].relativeTo ? at[p].relativeTo : frame->Parent, y, at[p].targetPos) + (y ? -at[p].offset : at[p].offset);
        if (p == side) return edge;
        edge += size * ((float)side - (float)p) / 2.0f;
    }
    return edge;
}

/* The one page the dialog shows; NULL when it shows none or more than one. */
static frameDef_t const *opg_page(EscMenuOptionsPanel_t const *o) {
    frameDef_t const *tree[OPT_DIALOG_TREE], *page = NULL;
    uint32_t const count = UI_CollectFrameTree(o->EscMenuOptionsPanel, tree, OPT_DIALOG_TREE);
    FOR_LOOP(i, MIN(count, OPT_DIALOG_TREE)) {
        if (tree[i]->Parent != o->EscMenuOptionsPanel || tree[i] == o->BottomButtonPanel) continue;
        if (page) return NULL;
        page = tree[i];
    }
    return page;
}

/* A page's own shown frames, retail's Gamma row (which retail laid out) and the centred title aside. */
static uint32_t opg_frames(frameDef_t const *page, frameDef_t const *out[OPT_DIALOG_TREE]) {
    frameDef_t const *tree[OPT_DIALOG_TREE];
    uint32_t const count = UI_CollectFrameTree(page, tree, OPT_DIALOG_TREE);
    uint32_t found = 0;
    FOR_LOOP(i, MIN(count, OPT_DIALOG_TREE)) {
        if (tree[i]->Parent != page || !strncmp(tree[i]->Name, "Gamma", 5) || tree[i]->Points.x[FPP_MID].used) continue;
        out[found++] = tree[i];
    }
    return found;
}

/* Whether a frame keeps a rule; says which one it breaks. */
static bool opg_keeps(bool kept, frameDef_t const *frame, cstring_t rule) {
    if (!kept) fprintf(stderr, "wc3_options_pages: %s, %s (\"%s\", \"%s\"): %s\n", frame->Parent->Name, frame->Name,
                       frame->Text ? frame->Text : "", frame->OnClick, rule);
    return kept;
}

static bool opg_apart(frameDef_t const *a, frameDef_t const *b) {
    FOR_LOOP(y, 2)
        if (opg_edge(a, y, FPP_MAX) <= opg_edge(b, y, FPP_MIN) + OPG_NEAR || opg_edge(b, y, FPP_MAX) <= opg_edge(a, y, FPP_MIN) + OPG_NEAR)
            return true;
    return false;
}

/* The rules of the page that is up, between retail's lines' left edge, its read-only values' right edge and OK. */
static bool opg_follows(EscMenuOptionsPanel_t const *o, frameDef_t const *page) {
    frameDef_t const *f[OPT_DIALOG_TREE];
    uint32_t const count = opg_frames(page, f);
    float const left = opg_edge(o->GameSpeedLabel, false, FPP_MIN), right = opg_edge(o->ResolutionValue, false, FPP_MAX);
    float const bottom = opg_edge(o->OptionsOKButton, true, FPP_MIN);
    bool ok = count > 0;
    FOR_LOOP(i, count) {
        float const x0 = opg_edge(f[i], false, FPP_MIN), x1 = opg_edge(f[i], false, FPP_MAX);
        bool const popup = f[i]->Type == FT_POPUPMENU;
        ok &= opg_keeps(x0 >= left - OPG_NEAR && x1 <= right + OPG_NEAR, f[i], "it reaches past the page, or its place depends on how wide some words are");
        ok &= opg_keeps(opg_edge(f[i], true, FPP_MAX) <= bottom + OPG_NEAR, f[i], "it reaches down to OK");
        if (popup) ok &= opg_keeps(UI_PopupMenuFrame(f[i]) && UI_PopupMenuFrame(f[i])->Menu.ItemCount >= 3, f[i], "two states are a checkbox");
        if (popup || f[i]->Type == FT_SLIDER)
            ok &= opg_keeps(fabsf(x1 - right) <= OPG_NEAR && fabsf(x1 - x0 - o->GammaSlider->Width) <= OPG_NEAR, f[i], "it is not in the column of controls");
        if (f[i]->Type == FT_GLUECHECKBOX) ok &= opg_keeps(opt_beside(page, f[i]) != NULL, f[i], "no words say what it does");
        FOR_LOOP(j, i) ok &= opg_keeps(opg_apart(f[i], f[j]), f[i], "it lies on another frame"), ok &= opg_apart(f[i], f[j]) || !fprintf(stderr, "  that is %s\n", f[j]->Name);
    }
    return ok;
}

/* The one table, before any screen builds from it: a pop-up has three choices or more, no more than the client takes, each
 * a value of its own and one of them what the setting starts at; a checkbox may name the two values its tick chooses
 * between, the lower one without a tick; every other setting has no choices to list. */
TEST(wc3_options_pages, a_popup_has_three_choices_or_more) {
    FOR_LOOP(i, OPTC_COUNT) {
        optionsControl_t const *control = &options_controls[i];
        uint32_t starts = 0;
        if (control->kind != OPT_CHOICE && control->kind != OPT_CHECK) T_ASSERT(!control->items);
        T_ASSERT(!control->items == !control->count);
        if (!control->items) continue; /* Output Device: the main menu lists what the computer has */
        if (control->kind == OPT_CHECK) T_ASSERT(control->count == 2 && control->items[0].value < control->items[1].value);
        else T_ASSERT(control->count >= 3 && control->count <= OPG_CHOICES);
        FOR_LOOP(j, control->count) {
            starts += control->items[j].value == (int32_t)control->fallback;
            FOR_LOOP(k, j) T_ASSERT(control->items[k].value != control->items[j].value);
        }
        if (starts != 1) fprintf(stderr, "wc3_options_pages: %s starts at none of its choices\n", control->cvar);
        T_EQ(starts, 1);
    }
}

/* A page holds the settings options_pages[] gives it, live and under their own words, and no setting stands on two
 * pages. Gameplay's and Gamma are retail's own rows (t_options_gameplay.c, t_options_video.c). */
TEST(wc3_options_pages, every_setting_is_on_one_page) {
    uint32_t seen[OPTC_COUNT] = { 0 };
    optDialog_t d;

    T_ASSERT(opt_dialog_begin(&d));
    for (uint32_t p = OPTP_GAMEPLAY + 1; p <= OPTP_COUNT; p++) {
        menuOptionsPanel_t const shown = p < OPTP_COUNT ? MENU_OPTIONS_GAMEPLAY + p : MENU_OPTIONS_REFORGED;
        optionsPage_t const *page = p < OPTP_COUNT ? &options_pages[p] : &options_reforged;
        frameDef_t const *panel = UI_GameMenuOptionsPanel(&hud.options, shown);
        UI_SetGameMenuOptionsPage(&hud.options, shown);
        T_ASSERT(panel && !panel->hidden);
        FOR_LOOP(i, page->count) {
            optionsControl_t const *setting = page->lines[i].control;
            if (!setting) continue;
            frameDef_t const *control = opt_control(panel, setting->cvar), *words = opt_label(panel, setting->cvar);
            seen[setting - options_controls]++;
            T_ASSERT(page->lines[i].flags & OPTF_MENU ? !control : control && !control->disabled && words);
            if (words) T_STREQ(words->Text, UI_GetString(setting->label));
        }
    }
    FOR_LOOP(i, OPTC_COUNT) T_EQ(seen[i], i < OPTC_GAME_TIMER || i == OPTC_GAMMA ? 0 : 1);
    opt_dialog_end(&d);
}

TEST(wc3_options_pages, every_page_follows_the_rules) {
    static cstring_t const pages[] = { "interface", "multiplayer", "video", "quality", "sound", "video hdr", "quality reforged" };
    EscMenuOptionsPanel_t const *o = &hud.options;
    optDialog_t d;
    char command[64];

    T_ASSERT(opt_dialog_begin(&d));
    FOR_LOOP(i, sizeof(pages) / sizeof(*pages)) {
        snprintf(command, sizeof(command), "wc3_menu_options_%s", pages[i]);
        opt_dialog_command(&d, command);
        frameDef_t const *page = opg_page(o);
        T_ASSERT(page && o->OptionsPanel->hidden && !o->BottomButtonPanel->hidden);
        T_ASSERT(page && opg_follows(o, page));
        T_ASSERT(opt_anchors_resolve(o->EscMenuOptionsPanel));
    }
    opt_dialog_end(&d);
}

/* Sliders and pop-ups that follow each other stand one retail step apart, measured from their middles. The step ran from a
 * label's lower edge, so a label of two lines, as the German Unit Shadows, moved its control and all below it down. */
TEST(wc3_options_pages, rows_keep_one_step) {
    static optionsPageId_t const pages[] = { OPTP_VIDEO, OPTP_QUALITY, OPTP_SOUND };
    EscMenuOptionsPanel_t const *o = &hud.options;
    optDialog_t d;
    uint32_t steps = 0;

    T_ASSERT(opt_dialog_begin(&d));
    float const step = o->LightsLabel->Font.Size - o->LightsLabel->SetPoint.y;
    FOR_LOOP(p, sizeof(pages) / sizeof(*pages)) {
        optionsPage_t const *page = &options_pages[pages[p]];
        frameDef_t *panel = UI_GameMenuOptionsPanel(o, MENU_OPTIONS_GAMEPLAY + pages[p]);
        frameDef_t const *above = NULL;
        FOR_LOOP(i, page->count) {
            optionsLine_t const *line = &page->lines[i];
            if (line->flags & OPTF_MENU) continue;
            frameDef_t const *control = OptionsPage_Shape(line) == OPTS_ROW ? OptionsPage_Control(panel, line->control) : NULL;
            if (above && control) {
                T_FEQ(opg_edge(control, true, FPP_MID) - opg_edge(above, true, FPP_MID), step, OPG_NEAR);
                steps++;
            }
            above = control;
        }
    }
    T_EQ(steps, 11); /* one on Video, four on Image Quality, six on Sound */
    opt_dialog_end(&d);
}

/* The dialog keeps one height from the list to every page, so the title and OK stay where they are; and it fits the
 * screen (issue #1214: a page grew with each setting on it, past the top of a 1280x720 screen). */
TEST(wc3_options_pages, the_dialog_keeps_one_height) {
    static cstring_t const pages[] = { "_gameplay", "_interface", "_multiplayer", "_video", "_quality", "_sound", "_video hdr", "_quality reforged" };
    optDialog_t d;
    char command[64];

    T_ASSERT(opt_dialog_begin(&d));
    opt_dialog_command(&d, "wc3_menu_options");
    float const height = hud.menu.EscMenuMainPanel->Height;
    T_ASSERT(height > 0 && height < OPG_SCREEN);
    FOR_LOOP(i, sizeof(pages) / sizeof(*pages)) {
        snprintf(command, sizeof(command), "wc3_menu_options%s", pages[i]);
        opt_dialog_command(&d, command);
        T_FEQ(hud.menu.EscMenuMainPanel->Height, height, OPG_NEAR);
        T_FEQ(hud.menu.EscMenuBackdrop->Height, height, OPG_NEAR);
    }
    opt_dialog_end(&d);
}

/* A button's words without colour codes. */
static cstring_t opg_plain(cstring_t text) {
    static char plain[80];
    size_t n = 0;
    while (text && *text && n + 1 < sizeof(plain)) {
        if (text[0] == '|' && tolower((unsigned char)text[1]) == 'c') text += MIN(strlen(text), 10u);
        else if (text[0] == '|' && tolower((unsigned char)text[1]) == 'r') text += 2;
        else plain[n++] = *text++;
    }
    plain[n] = '\0';
    return plain;
}

/* The letter a button's words show in white, a capital; 0 without one. */
static int opg_marked(cstring_t text) {
    for (; text && *text; text++)
        if (!strncasecmp(text, "|cffffffff", 10)) return toupper((unsigned char)text[10]);
    return 0;
}

static frameDef_t const *opg_button(frameDef_t const *panel, cstring_t name) {
    frameDef_t const *tree[OPT_DIALOG_TREE];
    uint32_t const count = UI_CollectFrameTree(panel, tree, OPT_DIALOG_TREE);
    FOR_LOOP(i, MIN(count, OPT_DIALOG_TREE)) if (tree[i]->Type == FT_GLUETEXTBUTTON && !strcmp(tree[i]->Name, name)) return tree[i];
    return NULL;
}

static cstring_t opg_words(frameDef_t const *button) {
    frameDef_t const *text = button ? UI_FindChildFrameType((frameDef_t *)button, FT_TEXT) : NULL;
    return text ? text->Text : "";
}

/* The list: what a player looks for first comes first, every button opens a page of its own by the letter its words
 * show, no letter stands for two of them, the keyboard goes through them in the order they stand in, and the last one
 * ends above Previous Menu. */
TEST(wc3_options_pages, the_list_opens_every_page) {
    static struct { cstring_t words, command; } const want[] = {
        { "Gameplay", "gameplay" }, { "Interface", "interface" }, { "Multiplayer", "multiplayer" },
        { "Video", "video" }, { "Image Quality", "quality" }, { "Sound", "sound" },
    };
    EscMenuOptionsPanel_t const *o = &hud.options;
    frameDef_t const *button, *above = NULL, *seen[sizeof(want) / sizeof(*want)] = { NULL };
    optDialog_t d;
    char action[80];

    T_ASSERT(opt_dialog_begin(&d));
    opt_dialog_command(&d, "wc3_menu_options");
    T_ASSERT(!o->OptionsPanel->hidden && o->BottomButtonPanel->hidden && opt_anchors_resolve(o->EscMenuOptionsPanel));
    button = opg_button(o->OptionsPanel, "GameplayButton");
    FOR_LOOP(i, sizeof(want) / sizeof(*want)) {
        T_NOT_NULL(button);
        if (!button) break;
        snprintf(action, sizeof(action), MENU_OPTIONS_PAGE_COMMAND "%s", want[i].command);
        T_STREQ(opg_plain(opg_words(button)), want[i].words);
        T_STREQ(button->OnClick, action);
        T_ASSERT(!button->disabled && button->Control.ShortcutKey[0]);
        T_EQ(opg_marked(opg_words(button)), button->Control.ShortcutKey[0]);
        T_ASSERT(button->Control.ShortcutKey[0] != o->OptionsPreviousButton->Control.ShortcutKey[0]);
        FOR_LOOP(j, i) T_ASSERT(seen[j] != button && seen[j]->Control.ShortcutKey[0] != button->Control.ShortcutKey[0]);
        if (above) T_ASSERT(opg_edge(button, true, FPP_MIN) >= opg_edge(above, true, FPP_MAX) - OPG_NEAR);
        seen[i] = above = button;
        button = opg_button(o->OptionsPanel, button->Control.TabFocusNext);
    }
    T_ASSERT(button == o->OptionsPreviousButton);
    if (above) T_ASSERT(opg_edge(above, true, FPP_MAX) <= opg_edge(o->OptionsPreviousButton, true, FPP_MIN) + OPG_NEAR);
    opt_dialog_end(&d);
}

/* A button's hotkey is the letter its words mark, the first free one of them when another button has that, and none
 * when the words have no letter a keyboard sends: Previous Menu's M is Multiplayer's too in English. */
TEST(wc3_options_pages, a_button_takes_a_free_letter) {
    static struct { cstring_t words, shown, key; } const want[] = {
        { "|CffffffffM|Rultiplayer", "M|Cffffffffu|Rltiplayer", "U" },
        { "Re|cffffffffp|rlays", "Re|Cffffffffp|Rlays", "P" },
        { "|cffffffffG|rig", "Gig", "" }, /* Gameplay's and Interface's letters */
        { "\xd0\x97\xd0\xb2\xd1\x83\xd0\xba", "\xd0\x97\xd0\xb2\xd1\x83\xd0\xba", "" }, /* Cyrillic */
    };
    EscMenuOptionsPanel_t const *o = &hud.options;
    optDialog_t d;
    T_ASSERT(opt_dialog_begin(&d));
    UI_SetGameMenuOptionsPage(&hud.options, MENU_OPTIONS_CATEGORIES);
    frameDef_t *button = OptionsPage_Find(o->OptionsPanel, "Multiplayer", "Button");
    T_NOT_NULL(button);
    if (button) FOR_LOOP(i, sizeof(want) / sizeof(*want)) {
        OptionsPage_Hotkey(button, o->OptionsPanel, want[i].words);
        T_STREQ(opg_words(button), want[i].shown);
        T_STREQ(button->Control.ShortcutKey, want[i].key);
    }
    opt_dialog_end(&d);
}
#endif
