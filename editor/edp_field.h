/*
 * edp_field.h - Inspector rows beyond edp_inspect.h's (editor/edp_field.c): the selection's header as Unity's
 * Inspector and Unreal's Details open with (icon, name, a muted id), a drop-down whose entries carry a colour swatch
 * (a player's colour beside the player's name), and a number with a Default toggle for a value the data may leave to
 * a default instead of storing a sentinel the user would read as a number. Game-neutral: callers bring the texts.
 */
#ifndef edp_field_h
#define edp_field_h

#include "editor/edp_nk.h"
#include "common/shared.h"

#define EDP_HEADER_ICON 32.0f    // pixels; the header's icon, the size of a command button's art
#define EDP_SWATCH 10.0f         // pixels; a colour swatch's side in a drop-down entry
#define EDP_SWATCH_POPUP_H 280.0f // pixels; a swatch drop-down's list at most, ten entries before it scrolls

/* The header of the inspected object: its icon (a texture's GL name, 0 for none), its name and a muted line. */
typedef struct {
    int image;
    cstring_t title, sub;
} edpHeader_t;

/* A drop-down of count entries, each its text with its colour's swatch before it; locked shows it greyed. */
typedef struct {
    cstring_t label;
    cstring_t const *items;
    struct nk_color const *colors;
    int count;
    bool locked;
} edpSwatches_t;

/* A number the data may leave to a default: the row's label, the toggle's text, the step and the limits. */
typedef struct {
    cstring_t label, toggle;
    int32_t step, min, max;
} edpIntDefault_t;

void Edp_InspectHeader(struct nk_context *nk, edpHeader_t const *h);
bool Edp_PropSwatches(struct nk_context *nk, edpSwatches_t const *c, int *selected);
bool Edp_PropIntDefault(struct nk_context *nk, edpIntDefault_t const *f, int32_t *val, bool *def);

#endif
