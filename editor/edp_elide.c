/*
 * edp_elide.c - texts cut to their cells with "..." (editor/edp_elide.h, docs/editor/fit.md#small-windows).
 */
#include "editor/edp_elide.h"
#include <string.h>

#define EDP_ELLIPSIS "..." // what a cut text ends in: three dots, which every font the editor bakes has

static float Edp_ElideW(struct nk_user_font const *f, cstring_t s, int len) { return f->width(f->userdata, f->height, s, len); }

cstring_t Edp_Elide(struct nk_user_font const *f, cstring_t text, float w, char *out, size_t size) {
    int const all = (int)strlen(text), line = (int)strcspn(text, "\r\n");
    if (line == all && Edp_ElideW(f, text, all) <= w) return text;
    float const dots = Edp_ElideW(f, EDP_ELLIPSIS, (int)strlen(EDP_ELLIPSIS));
    int n = MIN(line, (int)size - (int)sizeof(EDP_ELLIPSIS));
    /* back over whole characters (a UTF-8 continuation byte is 10xxxxxx) until the start and the dots fit */
    while (n > 0 && (((unsigned char)text[n] & 0xC0) == 0x80 || Edp_ElideW(f, text, n) + dots > w)) n--;
    while (n > 0 && text[n - 1] == ' ') n--;
    if (n <= 0 && dots > w) return out[0] = '\0', out;
    snprintf(out, size, "%.*s%s", MAX(n, 0), text, EDP_ELLIPSIS);
    return out;
}

void Edp_LabelElided(struct nk_context *nk, cstring_t text, nk_flags align, struct nk_color color) {
    char cut[1024];
    float const w = nk_widget_bounds(nk).w - 2 * nk->style.text.padding.x;
    nk_label_colored(nk, Edp_Elide(nk->style.font, text, w, cut, sizeof(cut)), align, color);
}
