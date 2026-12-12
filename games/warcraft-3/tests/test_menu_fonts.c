/* The renderer's fallback fonts come from UI\MiscUI.txt [ChatFonts] (issue #411): the faces 1.29.2 lists for its
 * Chat Support menu, ChatFont0 (the normal font) left out. */
#include <stdlib.h>
#include <string.h>
#include "test.h"
#include "../menu/menu_local.h"

#define FONTS_TEST_MAX 8 // fonts the capture keeps, the menu's own limit

static cstring_t fonts_test_misc;
static PATHSTR fonts_test_got[FONTS_TEST_MAX];
static int fonts_test_count;

static int fonts_test_read(cstring_t name, void **buf) {
    if (!fonts_test_misc || strcmp(name, "UI\\MiscUI.txt")) return *buf = NULL, -1;
    size_t const len = strlen(fonts_test_misc);
    *buf = malloc(len);
    memcpy(*buf, fonts_test_misc, len);
    return (int)len;
}
static handle_t fonts_test_alloc(long size) { return calloc(1, (size_t)size); }
static void fonts_test_set(cstring_t const *files, uint32_t count) {
    fonts_test_count = (int)count;
    FOR_LOOP(i, MIN(count, FONTS_TEST_MAX)) snprintf(fonts_test_got[i], sizeof(fonts_test_got[i]), "%s", files[i]);
}
static refExport_t *fonts_test_renderer(void) {
    static refExport_t renderer = { .SetFontFallbacks = fonts_test_set };
    return &renderer;
}

/* Run UI_LoadFontFallbacks over misc as UI\MiscUI.txt (NULL: no such file); restores mi. */
static void fonts_test_load(cstring_t misc) {
    menuImport_t const saved = mi;
    mi.FS_ReadFile = fonts_test_read, mi.FS_FreeFile = free, mi.MemAlloc = fonts_test_alloc, mi.MemFree = free;
    mi.GetRenderer = fonts_test_renderer;
    fonts_test_misc = misc, fonts_test_count = -1;
    UI_LoadFontFallbacks();
    mi = saved;
}

TEST(menu_fonts, chat_fonts_after_the_default_become_the_fallbacks_in_order) {
    /* 1.29.2's section, CRLF and all, with a ChatFont key in another section that must not count. */
    fonts_test_load("[Misc]\r\nChatFont9=\"Fonts\\wrong.ttf\"\r\n\r\n[ChatFonts]\r\nChatFontEnabled=1\r\n"
                    "ChatFontCount=3\r\nChatFontDisplayName0=\"Default\"\r\nChatFont0=\"Fonts\\frizqt__.ttf\"\r\n"
                    "ChatFontDisplayName1=\"Korean\"\r\nChatFont1=\"Fonts\\DFHeiMd.ttf\"\r\n"
                    "ChatFont2=\"Fonts\\dfst-m3u.ttf\"\r\n\r\n[Websites]\r\nChatFont3=\"Fonts\\later.ttf\"\r\n");
    T_EQ(fonts_test_count, 2);
    T_STREQ(fonts_test_got[0], "Fonts\\DFHeiMd.ttf");
    T_STREQ(fonts_test_got[1], "Fonts\\dfst-m3u.ttf");
}

TEST(menu_fonts, no_chat_fonts_clears_the_fallbacks) {
    fonts_test_load("[Misc]\nWorldFrameUnitMessage=0.017\n");
    T_EQ(fonts_test_count, 0);
    fonts_test_load(NULL);
    T_EQ(fonts_test_count, 0);
}
