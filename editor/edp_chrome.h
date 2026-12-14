/*
 * edp_chrome.h - the workspace chrome's compound widgets for the editor platform (editor/): a segmented mode switcher
 * as Unreal's mode bar and Unity's layout selector have, a search-field trigger for the Command Palette, toolbar
 * group separators and a centred primary action. Game modules lay them out inside their own bars.
 */
#ifndef edp_chrome_h
#define edp_chrome_h

#include "editor/edp_nk.h"
#include "common/shared.h"

#define EDP_SEG_PAD 18.0f // pixels; a segment's width beyond its label's, 9 on each side

/* The width Edp_Segmented takes for these labels, the row's spacing between them included, for the caller's row. */
float Edp_SegmentedWidth(struct nk_context *nk, cstring_t const *labels, uint32_t count);
/* One recessed well holding count segments in the current static row, the active one raised onto it; the caller has
 * room for count widgets in the row. Returns the segment clicked this frame, or -1. */
int Edp_Segmented(struct nk_context *nk, cstring_t const *labels, uint32_t count, int active);
/* A field-shaped button with a magnifier, a muted hint and a key chip at its right end; true when clicked. Narrower
 * than the hint, the hint is cut with "..." (Edp_Elide), down to none at Edp_SearchTriggerMinWidth. */
bool Edp_SearchTrigger(struct nk_context *nk, cstring_t hint, cstring_t keys);
/* The narrowest search trigger: its magnifier and its key chip, no hint. */
float Edp_SearchTriggerMinWidth(struct nk_context *nk, cstring_t keys);
/* A one-pixel vertical rule centred in the next widget of the row, between two toolbar groups. */
void Edp_ToolbarSeparator(struct nk_context *nk);

#endif
