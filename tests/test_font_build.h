/* TrueType fonts the font suites build in memory, one box glyph mapped to a few code points, so they need no game
 * data. A suite names its fonts in a table and hands it to fb_use_fonts, which serves them to R_LoadFont. */
#ifndef TEST_FONT_BUILD_H
#define TEST_FONT_BUILD_H

#include "test.h"
#include "renderer/r_local.h"

#define FB_FONT_BYTES 512 // bytes; an 8-table font with two glyphs and a few cmap groups fits with room to spare
#define FB_TABLES 7       // tables; cmap, glyf, head, hhea, hmtx, loca, maxp: what stb_truetype reads of a TrueType font
#define FB_KERN_TABLE 7   // table index; kern, an eighth table only a font with a kern value has
#define FB_MAX_CODES 4    // code points one test font maps to its box glyph
#define FB_SIZE 16        // pixels; the requested size of every font in these suites

/* One synthetic font: which code points draw its box glyph, in ascending order (stb_truetype binary-searches the cmap
 * groups), how wide the box advances, how high it ascends, and how many glyphs maxp claims (0: its two real ones),
 * the breadth a tie between fallbacks is decided by; kern, when not 0, kerns two box glyphs side by side by that many
 * units. A font R_LoadFont has read stays cached under its name, so no two suites' tables may share a name. */
typedef struct {
    cstring_t name;
    unsigned codes[FB_MAX_CODES];
    int16_t advance, ascent;
    uint16_t glyphs;
    uint8_t data[FB_FONT_BYTES];
    uint32_t size;
    int16_t kern;
    int16_t left, width; /* optional box in font units, default x = 50..450 */
} fbFont_t;

static fbFont_t *fb_table;
static uint32_t fb_table_count;

static void fb_put(uint8_t *p, uint32_t value, int bytes) {
    while (bytes--) *p++ = (uint8_t)(value >> (bytes * 8));
}

/* Build f->data: cmap (format 13, every code to glyph 1), glyf (an empty .notdef, one box), head, hhea, hmtx, loca,
 * maxp, and kern when the font has a kern value. */
static void fb_build(fbFont_t *f) {
    static char const tags[FB_TABLES + 1][5] = { "cmap", "glyf", "head", "hhea", "hmtx", "loca", "maxp", "kern" };
    uint8_t tables[FB_TABLES + 1][128] = { { 0 } };
    uint32_t const count = FB_TABLES + (f->kern != 0);
    uint32_t lens[FB_TABLES + 1], ncodes = 0, off = 12 + count * 16;
    while (ncodes < FB_MAX_CODES && f->codes[ncodes]) ncodes++;
    uint8_t *t = tables[0]; /* cmap: one Windows full-Unicode subtable */
    fb_put(t + 2, 1, 2), fb_put(t + 4, 3, 2), fb_put(t + 6, 10, 2), fb_put(t + 8, 12, 4);
    fb_put(t + 12, 13, 2), fb_put(t + 16, 16 + 12 * ncodes, 4), fb_put(t + 24, ncodes, 4);
    FOR_LOOP(i, ncodes) fb_put(t + 28 + 12 * i, f->codes[i], 4), fb_put(t + 32 + 12 * i, f->codes[i], 4),
        fb_put(t + 36 + 12 * i, 1, 4);
    lens[0] = 28 + 12 * ncodes;
    t = tables[1]; /* glyf: glyph 1 is a box with four on-curve points */
    int16_t const left = f->width ? f->left : 50, width = f->width ? f->width : 400;
    fb_put(t, 1, 2), fb_put(t + 2, left, 2), fb_put(t + 6, left + width, 2), fb_put(t + 8, 700, 2), fb_put(t + 10, 3, 2);
    FOR_LOOP(i, 4) t[14 + i] = 1;
    int16_t const xs[] = { left, width, 0, -width }, ys[] = { 0, 0, 700, 0 };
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
    fb_put(t, 300, 2), fb_put(t + 4, (uint16_t)f->advance, 2), fb_put(t + 6, left, 2);
    lens[4] = 8;
    t = tables[5]; /* loca: .notdef is empty, the box is glyf's 34 bytes */
    fb_put(t + 4, 17, 2);
    lens[5] = 6;
    t = tables[6]; /* maxp 0.5: the glyph count alone */
    fb_put(t, 0x5000, 4), fb_put(t + 4, f->glyphs ? f->glyphs : 2, 2);
    lens[6] = 6;
    t = tables[FB_KERN_TABLE]; /* kern: one horizontal format 0 subtable, one pair, box glyph then box glyph */
    fb_put(t + 2, 1, 2), fb_put(t + 6, 20, 2), fb_put(t + 8, 1, 2), fb_put(t + 10, 1, 2);
    fb_put(t + 18, 1, 2), fb_put(t + 20, 1, 2), fb_put(t + 22, (uint16_t)f->kern, 2);
    lens[FB_KERN_TABLE] = 24;
    memset(f->data, 0, sizeof(f->data));
    fb_put(f->data, 0x10000, 4), fb_put(f->data + 4, count, 2);
    FOR_LOOP(i, count) {
        uint8_t *rec = f->data + 12 + 16 * i;
        memcpy(rec, tags[i], 4), fb_put(rec + 8, off, 4), fb_put(rec + 12, lens[i], 4);
        memcpy(f->data + off, tables[i], lens[i]);
        off += (lens[i] + 3) & ~3u;
    }
    f->size = off;
}

static int fb_read_file(cstring_t name, void **buf) {
    FOR_LOOP(i, fb_table_count) {
        fbFont_t *f = &fb_table[i];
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

/* Serve fonts[count] to R_LoadFont by name. */
static void fb_use_fonts(fbFont_t *fonts, uint32_t count) {
    fb_table = fonts, fb_table_count = count;
    ri.FS_ReadFile = fb_read_file;
    ri.MemAlloc = fb_alloc;
    ri.MemFree = free;
}

static float fb_width(cstring_t font, cstring_t text) {
    return R_GetTextSize(&MAKE(drawText_t, .font = R_LoadFont(font, FB_SIZE), .text = text)).x;
}

#endif
