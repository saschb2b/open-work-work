/* test_menu_hotkeys_plate.c — the Hotkeys page's key letters stay readable on any icon (#1348,
 * docs/games/warcraft-3/hotkey-editor.md): each letter sits on a dark plate that covers it, dark enough that the yellow
 * letter, and the red one of a conflict, keep a 4.5:1 contrast (WCAG's normal-text floor) even over white art. Before,
 * the yellow letter was drawn straight on the icon and vanished on Flame Strike's orange or Repair's yellow corners. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "games/warcraft-3/common/command_card.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

#define MHP_CONTRAST 4.5f // ratio; WCAG 2's minimum for normal text, the game-design skill's readability floor

/* The player's folder is a path under build/tests that holds no file, so the page shows the data's keys. */
static void mhp_user_path(cstring_t rel, string_t out, uint32_t size) { snprintf(out, size, "build/tests/mhp_none_%s", rel); }

/* WCAG relative luminance of an sRGB colour. */
static float mhp_lum(float const rgb[3]) {
    float lin[3];
    FOR_LOOP(i, 3) lin[i] = rgb[i] <= 0.04045f ? rgb[i] / 12.92f : powf((rgb[i] + 0.055f) / 1.055f, 2.4f);
    return 0.2126f * lin[0] + 0.7152f * lin[1] + 0.0722f * lin[2];
}

/* The contrast of a letter of colour `text` on the plate laid over white art, the worst case under a dark plate: the
 * plate is Black32 tinted by its colour, so white shows through by 1 - alpha. */
static float mhp_contrast(color32_t text, color32_t plate) {
    float const bg = 1.0f - plate.a / 255.0f, back[3] = { bg, bg, bg };
    float const fore[3] = { text.r / 255.0f, text.g / 255.0f, text.b / 255.0f };
    float const a = mhp_lum(fore), b = mhp_lum(back);
    return (MAX(a, b) + 0.05f) / (MIN(a, b) + 0.05f);
}

TEST(menu_hotkeys_plate, every_key_letter_sits_on_a_plate_dark_enough_for_any_icon) {
    menuImport_t const saved = mi;
    frameDef_t const *units, *options;
    uint32_t shown = 0;
    char cmd[64];
    test_glue_setup();
    mi.UserPath = mhp_user_path;
    Cmd_ExecuteString("menu_options");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_options_hotkeys");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_hotkeys race 0");
    Cmd_ExecuteString("menu_hotkeys kind 1");
    units = UI_FindFrame("HotkeysParticlesPopupMenuMenu"); /* the Unit popup; the fixture names no unit: rawcodes */
    T_NOT_NULL(units);
    FOR_LOOP(i, units ? units->Menu.ItemCount : 0)
        if (!strcmp(units->Menu.Items[i].text, "hpea"))
            snprintf(cmd, sizeof(cmd), "menu_hotkeys unit %u", (unsigned)i), Cmd_ExecuteString(cmd);
    T_NOT_NULL(options = UI_FindFrame("OptionsMenu"));
    if (options) UI_DrawFrame(options);
    FOR_LOOP(i, COMMAND_CARD_CELLS) {
        char name[32];
        frameDef_t const *key, *plate;
        rect_t kr, pr;
        snprintf(name, sizeof(name), "HotkeysKey%u", (unsigned)i), key = UI_FindFrame(name);
        if (!key || !key->Text || !*key->Text || key->Parent->hidden) continue;
        shown++;
        snprintf(name, sizeof(name), "HotkeysPlate%u", (unsigned)i), plate = UI_FindFrame(name);
        T_NOT_NULL(plate);
        if (!plate) continue;
        T_ASSERT(!plate->hidden && plate->Parent == key->Parent);
        T_ASSERT(UI_FrameLaidOutRect(key, &kr) && UI_FrameLaidOutRect(plate, &pr));
        T_ASSERT(kr.x >= pr.x - 0.0001f && kr.y >= pr.y - 0.0001f && kr.x + kr.w <= pr.x + pr.w + 0.0001f &&
                 kr.y + kr.h <= pr.y + pr.h + 0.0001f); /* the letter's box lies on the plate */
        T_ASSERT(mhp_contrast(key->Font.Color, plate->Color) >= MHP_CONTRAST);
        T_ASSERT(mhp_contrast(MAKE(color32_t, 0xff, 0x40, 0x40, 0xff), plate->Color) >= MHP_CONTRAST); /* a conflict */
    }
    T_ASSERT(shown >= 2); /* the Peasant's card: the fixture keys Gather and Repair */
    Cmd_ExecuteString("menu_main");
    test_glue_tick(1000);
    mi = saved;
}
