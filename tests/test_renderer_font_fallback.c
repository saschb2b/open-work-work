/* Per-glyph font fallback (issue #411): text the font has no glyph for, such as Hangul or Han in a Latin face,
 * draws from the fallback fonts the game named instead of as .notdef boxes. The fonts are tiny TrueType files built
 * here, one box glyph mapped to a few code points, so the suite needs no game data. */
#include "test.h"
#include "renderer/r_local.h"

#define FB_FONT_BYTES 512 // bytes; a 7-table font with two glyphs and a few cmap groups fits with room to spare
#define FB_TABLES 7       // tables; cmap, glyf, head, hhea, hmtx, loca, maxp: what stb_truetype reads of a TrueType font
#define FB_MAX_CODES 4    // code points one test font maps to its box glyph
#define FB_SIZE 16        // pixels; the requested size of every font in this suite

/* One synthetic font: which code points draw its box glyph, how wide the box advances, how high it ascends, and how
 * many glyphs maxp claims (0: its two real ones), the breadth a tie between fallbacks is decided by. */
typedef struct {
    cstring_t name;
    unsigned codes[FB_MAX_CODES];
    int16_t advance, ascent;
    uint16_t glyphs;
    uint8_t data[FB_FONT_BYTES];
    uint32_t size;
} fbFont_t;

static fbFont_t fb_fonts[] = {
    { "latin.ttf", { 'A', 'B' }, 500, 800 },
    { "hangul.ttf", { 0xD55C }, 900, 900 },
    { "shared-han.ttf", { 'A', 0x4E2D }, 700, 880 },
    { "simplified.ttf", { 0x4E2D, 0x6C49 }, 950, 860 },
    { "han-only.ttf", { 0x4E2D }, 600, 870 },
    { "broad-han.ttf", { 0x4E2D }, 800, 860, 30000 },
};

static void fb_put(uint8_t *p, uint32_t value, int bytes) {
    while (bytes--) *p++ = (uint8_t)(value >> (bytes * 8));
}

/* Build f->data: cmap (format 13, every code to glyph 1), glyf (an empty .notdef, one box), head, hhea, hmtx, loca,
 * maxp. */
static void fb_build(fbFont_t *f) {
    static char const tags[FB_TABLES][5] = { "cmap", "glyf", "head", "hhea", "hmtx", "loca", "maxp" };
    uint8_t tables[FB_TABLES][128] = { { 0 } };
    uint32_t lens[FB_TABLES], ncodes = 0, off = 12 + FB_TABLES * 16;
    while (ncodes < FB_MAX_CODES && f->codes[ncodes]) ncodes++;
    uint8_t *t = tables[0]; /* cmap: one Windows full-Unicode subtable */
    fb_put(t + 2, 1, 2), fb_put(t + 4, 3, 2), fb_put(t + 6, 10, 2), fb_put(t + 8, 12, 4);
    fb_put(t + 12, 13, 2), fb_put(t + 16, 16 + 12 * ncodes, 4), fb_put(t + 24, ncodes, 4);
    FOR_LOOP(i, ncodes) fb_put(t + 28 + 12 * i, f->codes[i], 4), fb_put(t + 32 + 12 * i, f->codes[i], 4),
        fb_put(t + 36 + 12 * i, 1, 4);
    lens[0] = 28 + 12 * ncodes;
    t = tables[1]; /* glyf: glyph 1 is a 400 x 700 box, four on-curve points */
    fb_put(t, 1, 2), fb_put(t + 2, 50, 2), fb_put(t + 6, 450, 2), fb_put(t + 8, 700, 2), fb_put(t + 10, 3, 2);
    FOR_LOOP(i, 4) t[14 + i] = 1;
    int16_t const xs[] = { 50, 400, 0, -400 }, ys[] = { 0, 0, 700, 0 };
    FOR_LOOP(i, 4) fb_put(t + 18 + 2 * i, (uint16_t)xs[i], 2), fb_put(t + 26 + 2 * i, (uint16_t)ys[i], 2);
    lens[1] = 34;
    t = tables[2]; /* head: 1000 units per em, short loca */
    fb_put(t, 0x10000, 4), fb_put(t + 12, 0x5F0F3CF5, 4), fb_put(t + 18, 1000, 2);
    lens[2] = 54;
    t = tables[3]; /* hhea: ascent, a 200-unit descent, two horizontal metrics */
    fb_put(t, 0x10000, 4), fb_put(t + 4, (uint16_t)f->ascent, 2), fb_put(t + 6, (uint16_t)-200, 2);
    fb_put(t + 34, 2, 2);
    lens[3] = 36;
    t = tables[4]; /* hmtx: .notdef advances 300, the box f->advance */
    fb_put(t, 300, 2), fb_put(t + 4, (uint16_t)f->advance, 2), fb_put(t + 6, 50, 2);
    lens[4] = 8;
    t = tables[5]; /* loca: .notdef is empty, the box is glyf's 34 bytes */
    fb_put(t + 4, 17, 2);
    lens[5] = 6;
    t = tables[6]; /* maxp 0.5: the glyph count alone */
    fb_put(t, 0x5000, 4), fb_put(t + 4, f->glyphs ? f->glyphs : 2, 2);
    lens[6] = 6;
    memset(f->data, 0, sizeof(f->data));
    fb_put(f->data, 0x10000, 4), fb_put(f->data + 4, FB_TABLES, 2);
    FOR_LOOP(i, FB_TABLES) {
        uint8_t *rec = f->data + 12 + 16 * i;
        memcpy(rec, tags[i], 4), fb_put(rec + 8, off, 4), fb_put(rec + 12, lens[i], 4);
        memcpy(f->data + off, tables[i], lens[i]);
        off += (lens[i] + 3) & ~3u;
    }
    f->size = off;
}

static int fb_read_file(cstring_t name, void **buf) {
    FOR_LOOP(i, sizeof(fb_fonts) / sizeof(*fb_fonts)) {
        fbFont_t *f = &fb_fonts[i];
        if (strcmp(f->name, name)) continue;
        if (!f->size) fb_build(f);
        *buf = malloc(f->size);
        memcpy(*buf, f->data, f->size);
        return (int)f->size;
    }
    *buf = NULL;
    return -1;
}

static handle_t fb_alloc(long size) { return calloc(1, (size_t)size); }

/* Serves this suite's fonts through ri; test_renderer_font_line_breaks.c draws with them too. */
void fb_setup(void) {
    ri.FS_ReadFile = fb_read_file;
    ri.MemAlloc = fb_alloc;
    ri.MemFree = free;
}

static float fb_width(cstring_t font, cstring_t text) {
    return R_GetTextSize(&MAKE(drawText_t, .font = R_LoadFont(font, FB_SIZE), .text = text)).x;
}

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
