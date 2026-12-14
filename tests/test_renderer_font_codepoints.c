/* Code points above U+FFFF (issue #425): emoji and CJK Extension B draw their own glyph, not one from the BMP page
 * their low 16 bits alias, and malformed UTF-8 draws one U+FFFD per bad sequence without reading past the text's end.
 * Fonts are built in memory (test_font_build.h): a glyph a font maps is its box, any other its narrower .notdef. */
#include "tests/test_font_build.h"

#define CP_SMILE "\xF0\x9F\x98\x80" // U+1F600, page 0x1F6: the old 256-page cache baked U+F600..U+F6FF for it
#define CP_EXT_B "\xF0\xA0\x80\x80" // U+20000, CJK Extension B's first ideograph, page 0x200: aliased page 0
#define CP_NOTDEF "\xE4\xB8\xAD"    // U+4E2D, in none of this suite's fonts: measures the .notdef glyph

static fbFont_t cp_fonts[] = {
    /* Ink as wide as the advance, 1000 units, whole baked pixels: Extension B is wide and steps by its advance,
     * floored to a baked pixel, 'A' by its ink (#1429). */
    { "astral.ttf", { 'A', 0x1F600, 0x20000 }, 1000, 800, .left = 0, .width = 1000 },
    { "bmp-alias.ttf", { 'A', 0xF600 }, 900, 800 },
    { "replacement.ttf", { 'A', 0xFFFD }, 900, 800 },
};

static void cp_setup(void) {
    fb_use_fonts(cp_fonts, sizeof(cp_fonts) / sizeof(*cp_fonts));
    R_SetFontFallbacks(NULL, 0);
}

TEST(renderer_font_codepoints, astral_code_point_draws_its_own_glyph) {
    cp_setup();
    float const box = fb_width("astral.ttf", "A");
    T_ASSERT(box > fb_width("astral.ttf", CP_NOTDEF));
    T_FEQ(fb_width("astral.ttf", CP_SMILE), box, 0.000001f);
    T_FEQ(fb_width("astral.ttf", CP_EXT_B), box, 0.000001f);
}

TEST(renderer_font_codepoints, astral_code_point_never_draws_the_bmp_glyph_it_aliases) {
    cp_setup();
    /* U+F600 bakes its page first; U+1F600, which the font lacks, must not find its glyph there. */
    float const notdef = fb_width("bmp-alias.ttf", CP_NOTDEF);
    T_ASSERT(fb_width("bmp-alias.ttf", "\xEF\x98\x80") > notdef);
    T_FEQ(fb_width("bmp-alias.ttf", CP_SMILE), notdef, 0.000001f);
}

TEST(renderer_font_codepoints, malformed_utf8_draws_one_replacement_glyph_per_bad_sequence) {
    cp_setup();
    float const box = fb_width("replacement.ttf", "A");
    T_ASSERT(box > fb_width("replacement.ttf", CP_NOTDEF));
    T_FEQ(fb_width("replacement.ttf", "\x80"), box, 0.000001f);             /* a stray continuation byte */
    T_FEQ(fb_width("replacement.ttf", "\xF7\xBF\xBF\xBF"), box, 0.000001f); /* U+1FFFFF, past Unicode's end */
    /* A sequence cut short by another character keeps that character; one cut short by the end stops there. The
     * text after each terminator would be measured if decoding read past it. */
    char const cut_by_char[] = { '\xE4', 'A', '\0', 'A', 'A', 'A', '\0' };
    char const cut_by_end[] = { '\xE4', '\xB8', '\0', 'A', 'A', '\0' };
    T_FEQ(fb_width("replacement.ttf", cut_by_char), 2 * box, 0.000001f);
    T_FEQ(fb_width("replacement.ttf", cut_by_end), box, 0.000001f);
}
