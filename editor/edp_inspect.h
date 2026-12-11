/*
 * edp_inspect.h - reusable modern Inspector, Outliner and virtualized list widgets for the editor platform (editor/).
 * Provides collapsible section cards, two-column property rows (float, int, text, bool, color, combo), search inputs
 * and a virtualized list clipper so large object/trigger tables stay responsive at 60 FPS.
 */
#ifndef edp_inspect_h
#define edp_inspect_h

#include "editor/edp_nk.h"
#include "common/shared.h"

#define EDP_INSPECT_LABEL_W 0.40f // fraction of inspector width reserved for property labels
#define EDP_INSPECT_VAL_W 0.60f   // fraction of inspector width reserved for property editors

/* Virtualized row range computed from scroll offset and visible height (only rows [first, last) are submitted). */
typedef struct {
    uint32_t first, last, total;
    float row_h;
} edpListClip_t;

bool Edp_Section(struct nk_context *nk, cstring_t title, bool *open);
void Edp_Separator(struct nk_context *nk);
void Edp_PropStatic(struct nk_context *nk, cstring_t label, cstring_t value);
bool Edp_PropFloat(struct nk_context *nk, cstring_t label, float *val, float step, float min_v, float max_v);
bool Edp_PropInt(struct nk_context *nk, cstring_t label, int32_t *val, int32_t step, int32_t min_v, int32_t max_v);
bool Edp_PropBool(struct nk_context *nk, cstring_t label, bool *val);
bool Edp_PropText(struct nk_context *nk, cstring_t label, char *buf, int size);
bool Edp_PropCombo(struct nk_context *nk, cstring_t label, cstring_t const *items, int count, int *selected);
bool Edp_PropColor(struct nk_context *nk, cstring_t label, uint8_t rgba[4]);
bool Edp_SearchBox(struct nk_context *nk, char *buf, int size, cstring_t hint);
void Edp_Badge(struct nk_context *nk, cstring_t text, struct nk_color bg, struct nk_color fg);
edpListClip_t Edp_ListClipCompute(uint32_t total, float row_h, float scroll_y, float view_h);

#endif
