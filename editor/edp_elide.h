/*
 * edp_elide.h - a text cut to the width it is drawn in, with "..." where it was cut (editor/edp_elide.c). Nuklear's
 * labels drop the letters past their cell without a sign ("Selection: S") and nk_draw_text cuts a glyph in half at
 * the scissor; a cut text that ends in "..." tells the reader there is more, in its tooltip or a wider window.
 */
#ifndef edp_elide_h
#define edp_elide_h

#include "editor/edp_nk.h"
#include "common/shared.h"

/* text's first line as it fits in w pixels of font f: text itself when it is one line and fits, else the longest start
 * (whole UTF-8 characters, trailing spaces dropped) that fits with "..." after it, in out; "" when not even "..."
 * fits. */
cstring_t Edp_Elide(struct nk_user_font const *f, cstring_t text, float w, char *out, size_t size);
/* A label in the next widget of the row, cut to its cell with Edp_Elide: nk_label_colored's padding and alignment. */
void Edp_LabelElided(struct nk_context *nk, cstring_t text, nk_flags align, struct nk_color color);

#endif
