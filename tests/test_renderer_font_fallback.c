/* Per-glyph font fallback (issue #411): text the font has no glyph for, such as Hangul or Han in a Latin face,
 * draws from the fallback fonts the game named instead of as .notdef boxes. The fonts are tiny TrueType files built
 * in memory (test_font_build.h), so the suite needs no game data. */
#include "tests/test_font_build.h"

static fbFont_t fb_fonts[] = {
    { "latin.ttf", { 'A', 'B' }, 500, 800 },
    { "hangul.ttf", { 0xD55C }, 900, 900 },
    { "shared-han.ttf", { 'A', 0x4E2D }, 700, 880 },
    { "simplified.ttf", { 0x4E2D, 0x6C49 }, 950, 860 },
    { "han-only.ttf", { 0x4E2D }, 600, 870 },
    { "broad-han.ttf", { 0x4E2D }, 800, 860, 30000 },
};

static void fb_setup(void) { fb_use_fonts(fb_fonts, sizeof(fb_fonts) / sizeof(*fb_fonts)); }

TEST(renderer_font_fallback, glyph_the_font_lacks_draws_from_the_fallback) {
    fb_setup();
    R_SetFontFallbacks(NULL, 0);
    float const boxes = fb_width("latin.ttf", "\xED\x95\x9C"); /* U+D55C: no fallback, the .notdef box */
    R_SetFontFallbacks((cstring_t[]){ "hangul.ttf" }, 1);
    float const hangul = fb_width("hangul.ttf", "\xED\x95\x9C");
    T_ASSERT(hangul > boxes);
    T_FEQ(fb_width("latin.ttf", "\xED\x95\x9C"), hangul, 0.000001f);
    /* A glyph the font has stays its own even where a fallback maps it too. */
    R_SetFontFallbacks((cstring_t[]){ "shared-han.ttf", "hangul.ttf" }, 2);
    T_FEQ(fb_width("latin.ttf", "A\xED\x95\x9C"), fb_width("latin.ttf", "A") + hangul, 0.000001f);
    R_SetFontFallbacks(NULL, 0);
}

TEST(renderer_font_fallback, one_fallback_draws_the_whole_run_when_it_can) {
    fb_setup();
    /* "中汉": the first fallback has only 中, the second both; mixing the two would mix their styles in one word. */
    R_SetFontFallbacks((cstring_t[]){ "han-only.ttf", "simplified.ttf" }, 2);
    T_FEQ(fb_width("latin.ttf", "\xE4\xB8\xAD\xE6\xB1\x89"), fb_width("simplified.ttf", "\xE4\xB8\xAD\xE6\xB1\x89"),
          0.000001f);
    R_SetFontFallbacks(NULL, 0);
}

TEST(renderer_font_fallback, each_glyph_finds_a_fallback_when_none_has_the_whole_run) {
    fb_setup();
    R_SetFontFallbacks((cstring_t[]){ "hangul.ttf", "han-only.ttf" }, 2);
    float const want = fb_width("hangul.ttf", "\xED\x95\x9C") + fb_width("han-only.ttf", "\xE4\xB8\xAD");
    T_FEQ(fb_width("latin.ttf", "\xED\x95\x9C\xE4\xB8\xAD"), want, 0.000001f);
    R_SetFontFallbacks(NULL, 0);
}

TEST(renderer_font_fallback, missing_fallback_file_is_skipped) {
    fb_setup();
    R_SetFontFallbacks((cstring_t[]){ "Fonts\\absent.ttf", "hangul.ttf" }, 2);
    T_FEQ(fb_width("latin.ttf", "\xED\x95\x9C"), fb_width("hangul.ttf", "\xED\x95\x9C"), 0.000001f);
    R_SetFontFallbacks(NULL, 0);
}

TEST(renderer_font_fallback, a_tie_goes_to_the_broader_fallback) {
    fb_setup();
    /* "中" is in both; the face with more glyphs draws it, as it would a longer text of that script. */
    R_SetFontFallbacks((cstring_t[]){ "han-only.ttf", "broad-han.ttf" }, 2);
    T_FEQ(fb_width("latin.ttf", "\xE4\xB8\xAD"), fb_width("broad-han.ttf", "\xE4\xB8\xAD"), 0.000001f);
    R_SetFontFallbacks(NULL, 0);
}
