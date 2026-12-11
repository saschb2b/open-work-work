#include "r_local.h"
#include "common/ui_constants.h"
#ifndef _WIN32
#include <strings.h>
#endif
/* Vendored stb_truetype: GCC 13 at -O2 reports a maybe-uninitialized false positive inside it. */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb/stb_truetype.h"
#undef STB_TRUETYPE_IMPLEMENTATION
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

#define MAX_GLYPHSET 256
#define MAX_CACHED_FONTS 64
#define FONT_SCALE 2
#define INV_SCALE_X(x) ((x) / (FONT_SCALE * UI_FONT_COORD_SCALE))
#define INV_SCALE_Y(y) (INV_SCALE_X(y) * UI_PIXEL_ASPECT)
#define TEXT_BATCH_VERTICES 1020

typedef struct {
    texture_t *image;
    stbtt_bakedchar glyphs[MAX_GLYPHSET];
} glyphSet_t;

typedef struct  font {
    struct font *next;
    char filename[MAX_PATHLEN];
    uint32_t requested_size;
    void *data;
    stbtt_fontinfo stbfont;
    glyphSet_t *sets[MAX_GLYPHSET];
    float size;
    int height;
} font_t;

static font_t *r_fonts;
static uint32_t r_num_fonts;

static char const *utf8_to_codepoint(char const *p, unsigned *dst) {
    unsigned res, n;
    switch (*p & 0xf0) {
        case 0xf0 :  res = *p & 0x07;  n = 3;  break;
        case 0xe0 :  res = *p & 0x0f;  n = 2;  break;
        case 0xd0 :
        case 0xc0 :  res = *p & 0x1f;  n = 1;  break;
        default   :  res = *p;         n = 0;  break;
    }
    while (n--) {
        res = (res << 6) | (*(++p) & 0x3f);
    }
    *dst = res;
    return p + 1;
}

/* Estimate the smallest power-of-two square atlas that holds 256 baked glyphs at px_height, avoiding wasted
 * 128 -> 256 -> 512 -> 1024 -> 2048 retry passes in stbtt_BakeFontBitmap; the retry loop still catches wide faces. */
static int R_GlyphAtlasSide(float px_height) {
    float const area = px_height * px_height * 165.0f;
    int side = 128;
    while (side < 4096 && (float)side * side < area) side *= 2;
    return side;
}

static glyphSet_t* R_LoadGlyphSet(font_t *font, int idx) {
    glyphSet_t *set = ri.MemAlloc(sizeof(glyphSet_t));
    float const s = stbtt_ScaleForMappingEmToPixels(&font->stbfont, 1) /
                    stbtt_ScaleForPixelHeight(&font->stbfont, 1);
    float const px_height = font->size * s;
    int width = R_GlyphAtlasSide(px_height);
    int height = width;
    uint8_t *fontimage;
    int res;

retry:
    fontimage = ri.MemAlloc(width * height);
    res = stbtt_BakeFontBitmap(font->data, 0, px_height, fontimage, width, height, idx * 256, 256, set->glyphs);
    if (res < 0) {
        width *= 2;
        height *= 2;
        ri.MemFree(fontimage);
        goto retry;
    }

    /* adjust glyph yoffsets and xadvance */
    int ascent, descent, linegap;
    stbtt_GetFontVMetrics(&font->stbfont, &ascent, &descent, &linegap);
    float scale = stbtt_ScaleForMappingEmToPixels(&font->stbfont, font->size);
    int scaled_ascent = ascent * scale + 0.5;
    for (int i = 0; i < 256; i++) {
        set->glyphs[i].yoff += scaled_ascent;
        set->glyphs[i].xadvance = floor(set->glyphs[i].xadvance);
    }
    if (idx == 0) {
        /* make tab and newline glyphs invisible */
        set->glyphs['\t'].x1 = set->glyphs['\t'].x0;
        set->glyphs['\n'].x1 = set->glyphs['\n'].x0;
    }

    color32_t *pixels = ri.MemAlloc(sizeof(color32_t) * width * height);
    /* convert 8bit data to 32bit */
    for (int i = 0; i < width * height; i++) {
        uint8_t n = fontimage[i];
        pixels[i] = (color32_t) { .r = 255, .g = 255, .b = 255, .a = n };
    }
    set->image = R_AllocateTexture(width, height);
    
    R_LoadTextureMipLevel(set->image, &(texMip_t){ pixels, width, height, 0, PIXEL_RGBA });
    ri.MemFree(pixels);
    ri.MemFree(fontimage);
    
    return set;
}


static glyphSet_t* R_GetGlyphSet(font_t *font, int codepoint) {
    int idx = (codepoint >> 8) % MAX_GLYPHSET;
    if (!font->sets[idx]) {
        font->sets[idx] = R_LoadGlyphSet(font, idx);
    }
    return font->sets[idx];
}


font_t *R_LoadFont(cstring_t filename, uint32_t size) {
    if (!filename || !*filename) {
        return NULL;
    }

    size = MAX(9, size);
    for (font_t *cached = r_fonts; cached; cached = cached->next) {
        if (cached->requested_size == size && !strcasecmp(cached->filename, filename)) {
            return cached;
        }
    }

    if (r_num_fonts >= MAX_CACHED_FONTS) {
        return NULL;
    }

    font_t *font = ri.MemAlloc(sizeof(font_t));
    memset(font, 0, sizeof(*font));
    snprintf(font->filename, sizeof(font->filename), "%s", filename);
    font->requested_size = size;
    font->size = size * FONT_SCALE;
    
    /* load font into buffer */
    void *buffer = NULL;
    int buf_size = ri.FS_ReadFile(filename, &buffer);
    if (buf_size < 0 || !buffer) { goto fail; }
    font->data = buffer;
    
    /* init stbfont */
    int ok = stbtt_InitFont(&font->stbfont, font->data, 0);
    if (!ok) { goto fail; }
    
    /* get height and scale */
    int ascent, descent, linegap;
    stbtt_GetFontVMetrics(&font->stbfont, &ascent, &descent, &linegap);
    float scale = stbtt_ScaleForMappingEmToPixels(&font->stbfont, size);
    font->height = (ascent - descent + linegap) * scale + 0.5;
    
    /* Glyph pages bake lazily in R_GetGlyphSet on first measure/draw, so unused fonts cost zero rasterization. */
    font->next = r_fonts;
    r_fonts = font;
    r_num_fonts++;
    return font;
    
fail:
    if (font) { ri.MemFree(font->data); }
    ri.MemFree(font);
    return NULL;
}

void R_ReleaseFont(font_t *font) {
    font_t **link = &r_fonts;
    while (*link) {
        if (*link == font) {
            *link = font->next;
            r_num_fonts--;
            break;
        }
        link = &(*link)->next;
    }
    for (int i = 0; i < MAX_GLYPHSET; i++) {
        glyphSet_t *set = font->sets[i];
        if (set) {
            R_ReleaseTexture(set->image);
            ri.MemFree(set);
        }
    }
    ri.MemFree(font->data);
    ri.MemFree(font);
}

void R_ShutdownFonts(void) {
    while (r_fonts) {
        R_ReleaseFont(r_fonts);
    }
}

float R_GetFontWidth(font_t *font, cstring_t text) {
    float x = 0;
    cstring_t p = text;
    unsigned codepoint;
    while (*p) {
        p = utf8_to_codepoint(p, &codepoint);
        glyphSet_t *set = R_GetGlyphSet(font, codepoint);
        stbtt_bakedchar *g = &set->glyphs[codepoint & 0xff];
        x += INV_SCALE_X(g->xadvance);
    }
    return x;
}


float R_GetFontHeight(font_t *font) {
    return FONT_SCALE * INV_SCALE_Y(font->height);
}

bool will_word_fit(cstring_t text, float width, font_t const *font) {
    cstring_t p = text;
    for (; *p && !isspace(*p) && *p != '|';) {
        unsigned codepoint;
        p = utf8_to_codepoint(p, &codepoint);
        glyphSet_t *set = R_GetGlyphSet((font_t *)font, codepoint);
        stbtt_bakedchar *g = &set->glyphs[codepoint & 0xff];
        width -= INV_SCALE_X(g->xadvance);
    }
    for (; *p && isspace(*p) && *p != '\n';) {
        unsigned codepoint;
        p = utf8_to_codepoint(p, &codepoint);
        glyphSet_t *set = R_GetGlyphSet((font_t *)font, codepoint);
        stbtt_bakedchar *g = &set->glyphs[codepoint & 0xff];
        width -= INV_SCALE_X(g->xadvance);
    }
    /* Measurement and drawing subtract the same advances in different orders; tolerate sub-pixel residue. */
    return R_TextFitsWidth(width);
}

static vec2_t get_position(drawText_t const *arg) {
    vec2_t pos = { 0 };
    vec2_t size = R_GetTextSize(arg);
    /* Middle alignment centers the painted glyph span (last line is a full font height even when lineAdvance is
     * tighter) and lets overflowing multi-line button labels spill symmetrically instead of pinning to rect.y. */
    float const painted_h = arg->lineAdvance > 0
        ? size.y - arg->lineAdvance + R_GetFontHeight((font_t *)arg->font)
        : size.y;
    switch (arg->halign) {
        case FONT_JUSTIFYRIGHT: pos.x = arg->rect.x + arg->rect.w - size.x; break;
        case FONT_JUSTIFYCENTER: pos.x = arg->rect.x + (arg->rect.w - size.x) / 2; break;
        case FONT_JUSTIFYLEFT: pos.x = arg->rect.x; break;
    }
    switch (arg->valign) {
        case FONT_JUSTIFYBOTTOM: pos.y = arg->rect.y + arg->rect.h - size.y; break;
        case FONT_JUSTIFYMIDDLE: pos.y = arg->rect.y + (arg->rect.h - painted_h) / 2; break;
        case FONT_JUSTIFYTOP: pos.y = arg->rect.y; break;
    }
    if (arg->valign == FONT_JUSTIFYBOTTOM && pos.y < arg->rect.y) pos.y = arg->rect.y;
    return pos;
}

static rect_t get_uvrect(stbtt_bakedchar *g, float h, float w) {
    rect_t const uv_rect = {
        .x = g->x0 / w,
        .y = g->y0 / h,
        .w = (g->x1 - g->x0) / w,
        .h = (g->y1 - g->y0) / h,
    };
    return uv_rect;
}

/* At low physical resolutions, align the origin of the whole text run to
 * a drawable pixel. Keep every glyph's relative offset and advance intact:
 * snapping individual glyphs produces visibly uneven spacing at 640x480.
 * The UI layout and font metrics remain unchanged. */
static bool R_LowResSharpFonts(void) {
    return tr.drawableSize.width > 0 && tr.drawableSize.height > 0 &&
           tr.drawableSize.width <= 960 && tr.drawableSize.height <= 600 &&
           R_CvarEnabled("r_font_lowres_sharp", "1");
}

static vec2_t R_SnapTextAnchor(vec2_t pos) {
    rect_t const scene = R_UISceneRect();
    if (scene.w > 0.0f && scene.h > 0.0f) {
        float const pixels_x = (float)tr.drawableSize.width / scene.w;
        float const pixels_y = (float)tr.drawableSize.height / scene.h;
        pos.x = scene.x + roundf((pos.x - scene.x) * pixels_x) / pixels_x;
        pos.y = scene.y + roundf((pos.y - scene.y) * pixels_y) / pixels_y;
    }
    return pos;
}

static rect_t get_screenrect(vec2_t const *cursor, stbtt_bakedchar *g) {
    rect_t const screen = {
        .x = cursor->x + INV_SCALE_X(g->xoff),
        .y = cursor->y + INV_SCALE_Y(g->yoff),
        .w = INV_SCALE_X(g->x1 - g->x0),
        .h = INV_SCALE_Y(g->y1 - g->y0),
    };
    return screen;
}

typedef struct {
    vertex_t vertices[TEXT_BATCH_VERTICES];
    uint32_t count;
    texture_t const *texture;
} textBatch_t;

static void flush_text_batch(textBatch_t *batch, drawText_t const *arg) {
    if (!batch->count) {
        return;
    }
    R_DrawImageBatch(batch->texture,
                     SHADER_UI,
                     BLEND_MODE_BLEND,
                     0.0f,
                     0.0f,
                     arg->flags & DRAW_CLIP,
                     &arg->clip,
                     batch->vertices,
                     batch->count,
                     false);
    batch->count = 0;
    batch->texture = NULL;
}

static void add_text_glyph(textBatch_t *batch,
                           drawText_t const *arg,
                           texture_t const *texture,
                           rect_t const *screen,
                           rect_t const *uv,
                           color32_t color)
{
    if (batch->texture != texture || batch->count + 6 > TEXT_BATCH_VERTICES) {
        flush_text_batch(batch, arg);
        batch->texture = texture;
    }
    R_AddQuad(batch->vertices + batch->count, screen, uv, color, 0);
    batch->count += 6;
}

/* Static scratch batch: avoids a ~40 KB malloc/memset/free per text draw while keeping measurement
 * re-entrancy safe (get_position -> R_GetTextSize passes draw=false and never touches this buffer). */
static textBatch_t text_batch;

static cstring_t process_text_tag(cstring_t p,
                                  drawText_t const *arg,
                                  textBatch_t *batch,
                                  vec2_t *cursor,
                                  vec2_t linesize,
                                  bool draw,
                                  bool shadow)
{
    cstring_t end = strchr(p + 1, '>');
    uint32_t icon = 0;
    if (!end) return NULL;
    if (end > p + 6) icon = (uint32_t)atoi(p + 6);
    if (*(uint32_t const *)(p + 1) == MAKEFOURCC('I', 'c', 'o', 'n')) {
        if (draw && !shadow && arg->icons && icon < MAX_IMAGES && arg->icons[icon]) {
            flush_text_batch(batch, arg);
            R_DrawImageEx(&MAKE(drawImage_t,
                                .texture = arg->icons[icon],
                                .shader = SHADER_UI,
                                .alphamode = BLEND_MODE_BLEND,
                                .screen = MAKE(rect_t, cursor->x, cursor->y + linesize.y * 0.1f,
                                               linesize.x, linesize.y),
                                .uv = MAKE(rect_t, 0, 0, 1, 1),
                                .color = COLOR32_WHITE,
                                .flags = (arg->flags & DRAW_CLIP),
                                .clip = arg->clip));
        }
        cursor->x += linesize.x;
    }
    return end + 1;
}

/* Measure one line starting at p using the same tag, escape, and wrap rules as process_text, so centered and
 * right-aligned multi-line text aligns each line individually instead of left-aligning to the widest line. */
static float measure_line_width(drawText_t const *arg, cstring_t p, vec2_t linesize) {
    bool const word_wrap = (arg->flags & DRAW_WORD_WRAP) != 0;
    bool word_fits = false;
    float w = 0.0f;
    while (*p && *p != '\n' && strncmp(p, "|n", 2) && strncmp(p, "|N", 2)) {
        if (*p == '<') {
            cstring_t end = strchr(p + 1, '>');
            if (!end) break;
            if (*(uint32_t const *)(p + 1) == MAKEFOURCC('I', 'c', 'o', 'n')) w += linesize.x;
            word_fits = false;
            p = end + 1;
            continue;
        }
        if (!strncmp(p, "|r", 2) || !strncmp(p, "|R", 2)) { word_fits = false; p += 2; continue; }
        if (!strncmp(p, "|c", 2) || !strncmp(p, "|C", 2)) {
            word_fits = false;
            for (int i = 0; i < 10 && *p; i++) p++;
            continue;
        }
        if (word_wrap) {
            bool const sep = isspace((unsigned char)*p) || *p == '|';
            if (sep) word_fits = false;
            if (!word_fits && w > 0.0f) {
                if (will_word_fit(p, arg->textWidth - w, arg->font)) {
                    if (!sep) word_fits = true;
                } else {
                    break;
                }
            }
        }
        unsigned codepoint;
        p = utf8_to_codepoint(p, &codepoint);
        glyphSet_t *set = R_GetGlyphSet((font_t *)arg->font, codepoint);
        w += INV_SCALE_X(set->glyphs[codepoint & 0xff].xadvance);
    }
    return w;
}

static float line_start_x(drawText_t const *arg, cstring_t p, vec2_t linesize, bool snap) {
    float const w = measure_line_width(arg, p, linesize);
    float const x = arg->halign == FONT_JUSTIFYRIGHT
        ? arg->rect.x + arg->rect.w - w
        : arg->rect.x + (arg->rect.w - w) * 0.5f;
    return snap ? R_SnapTextAnchor(MAKE(vec2_t, x, 0.0f)).x : x;
}

/* Lay out (and with draw, paint) arg's text; shadow paints its shadow copy instead, as a pass under the text. */
static vec2_t process_text(drawText_t const *arg, bool draw, bool shadow, vec2_t const *fixed_pos) {
    if (!arg->font) {
        return MAKE(vec2_t, 0, 0);
    }
    bool const snap = draw && R_LowResSharpFonts();
    bool const align_lines = draw && arg->halign != FONT_JUSTIFYLEFT;
    vec2_t pos = draw ? (fixed_pos ? *fixed_pos : get_position(arg)) : MAKE(vec2_t, 0, 0);
    if (snap && !fixed_pos) pos = R_SnapTextAnchor(pos);
    color32_t color = arg->color;
    vec2_t linesize = MAKE(vec2_t, 0.5f * arg->font->size / UI_FONT_COORD_SCALE, 0.5f * arg->font->size / UI_FONT_COORD_SCALE * UI_PIXEL_ASPECT);
    float line_x = align_lines ? line_start_x(arg, arg->text, linesize, snap) : pos.x;
    vec2_t cursor = MAKE(vec2_t, line_x, pos.y);
    float line_height = R_GetFontHeight((font_t *)arg->font);
    /* An authored advance (retail's message frames step one font height per line) replaces the font's own. */
    float line_advance = arg->lineAdvance > 0 ? arg->lineAdvance
                                              : line_height * (arg->lineHeight > 0 ? arg->lineHeight : 1.0f);
    float max_cursor_x = pos.x;
    float min_cursor_y = pos.y;
    float max_cursor_y = pos.y;
    textBatch_t *batch = NULL;
    if (draw) {
        batch = &text_batch;
        batch->count = 0;
        batch->texture = NULL;
    }
    bool const word_wrap = (arg->flags & DRAW_WORD_WRAP) != 0;
    /* Once a word fits at its first character, every remaining character of that word fits too;
     * avoids O(word_length^2) re-scanning inside will_word_fit. */
    bool word_fits = false;
    for (cstring_t p = arg->text; *p;) {
        if (*p == '\n' || !strncmp(p, "|n", 2) || !strncmp(p, "|N", 2)) {
            p += (*p == '\n') ? 1 : 2;
            cursor.y += line_advance;
            max_cursor_y = MAX(max_cursor_y, cursor.y);
            line_x = align_lines ? line_start_x(arg, p, linesize, snap) : pos.x;
            cursor.x = line_x;
            word_fits = false;
            continue;
        }
        if (*p == '<') {
            cstring_t next = process_text_tag(p, arg, batch, &cursor, linesize, draw, shadow);
            if (!next) break;
            word_fits = false;
            p = next;
            continue;
        }
        if (!strncmp(p, "|r", 2) || !strncmp(p, "|R", 2)) {
            color = arg->color;
            word_fits = false;
            p += 2;
            continue;
        }
        if (!strncmp(p, "|c", 2) || !strncmp(p, "|C", 2)) {
            color32_t c;
            sscanf(p+2, "%08x", (uint32_t *)&c);
            /* Maps write |c00rrggbb everywhere; the game ignores this alpha, so it must not hide the text. The
             * text's own alpha scales a code's alpha: a fading game message fades its coloured words too (a
             * |cffrrggbb word used to stay opaque while the rest of the line faded). */
            color.a = (uint8_t)((c.a ? c.a : 255) * arg->color.a / 255);
            color.b = c.r;
            color.g = c.g;
            color.r = c.b;
            word_fits = false;
            p += 10;
            continue;
        }
        if (word_wrap) {
            bool const sep = isspace((unsigned char)*p) || *p == '|';
            if (sep) word_fits = false;
            if (!word_fits && cursor.x > line_x) {
                if (will_word_fit(p, arg->textWidth - (cursor.x - line_x), arg->font)) {
                    if (!sep) word_fits = true;
                } else {
                    cursor.y += line_advance;
                    max_cursor_y = MAX(max_cursor_y, cursor.y);
                    line_x = align_lines ? line_start_x(arg, p, linesize, snap) : pos.x;
                    cursor.x = line_x;
                }
            }
        }
        unsigned codepoint;
        p = utf8_to_codepoint(p, &codepoint);
        glyphSet_t *set = R_GetGlyphSet((font_t *)arg->font, codepoint);
        stbtt_bakedchar *g = &set->glyphs[codepoint & 0xff];
        if (draw) {
            rect_t const uv_rect = get_uvrect(g, set->image->height, set->image->width);
            rect_t const screen = get_screenrect(&cursor, g);
            /* The shadow pass paints every glyph in the shadow colour, as faded as the glyph it lies under. */
            color32_t const shade = { .r = arg->shadowColor.r, .g = arg->shadowColor.g, .b = arg->shadowColor.b,
                                      .a = (uint8_t)(arg->shadowColor.a * color.a / 255) };
            rect_t const under = Rect_offset(&screen, &arg->shadowOffset);
            add_text_glyph(batch, arg, set->image, shadow ? &under : &screen, &uv_rect, shadow ? shade : color);
        }
        cursor.x += INV_SCALE_X(g->xadvance);
        max_cursor_x = MAX(max_cursor_x, cursor.x);
        max_cursor_y = MAX(max_cursor_y, cursor.y);
    }
    if (batch) {
        flush_text_batch(batch, arg);
    }
    /* With an authored advance every line, the last one too, is one advance high: n lines measure n advances. */
    return MAKE(vec2_t,
                max_cursor_x - pos.x,
                (max_cursor_y - min_cursor_y) + (arg->lineAdvance > 0 ? arg->lineAdvance : line_height));
}


void R_DrawText(drawText_t const *arg) {
    if (!arg || !arg->font) return;
    if (arg->shadowColor.a) {
        /* Measure alignment anchor once for both shadow and foreground passes. */
        vec2_t pos = get_position(arg);
        if (R_LowResSharpFonts()) pos = R_SnapTextAnchor(pos);
        process_text(arg, true, true, &pos);
        process_text(arg, true, false, &pos);
        return;
    }
    process_text(arg, true, false, NULL);
}

vec2_t R_GetTextSize(drawText_t const *arg) {
    return process_text(arg, false, false, NULL);
}
