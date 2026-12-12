#ifndef tr_text_h
#define tr_text_h

/*
 * Text drawing parameters of the public renderer API (tr_public.h): what re.DrawText and re.GetTextSize take.
 * A glyph the font lacks draws from the fallback fonts re.SetFontFallbacks named (docs/font-fallback.md).
 */

#include "../common/common.h"

/* Text drawing parameters */
typedef struct drawText_s {
    font_t const *font;
    cstring_t text;
    rect_t rect;
    color32_t color;
    float textWidth;
    float lineHeight;
    uint8_t flags;
    uint8_t maxLines; /* 0 = all; else lines past it, wrapped lines counted, are neither drawn nor measured */
    uiFontJustificationH_t halign;
    uiFontJustificationV_t valign;
    texture_t const * *icons;
    rect_t clip;
    float lineAdvance; /* UI units from one line to the next; 0 = the font's height times lineHeight */
    vec2_t shadowOffset; /* screen-space offset of the shadow copy (y down) */
    color32_t shadowColor; /* alpha 0 = no shadow; drawn under each glyph, its alpha scaled by the glyph's */
} drawText_t;

#endif
