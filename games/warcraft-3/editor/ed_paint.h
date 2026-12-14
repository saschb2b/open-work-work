/*
 * ed_paint.h - the Doodad palette's Paint mode (ed_paint.c, docs/editor/doodad-paint.md): with it on, holding the left
 * button over the map strews the chosen doodad around the pointer, as many as Density asks at each step, inside
 * Brush Size, where the ground takes it; one stroke is one edit. ed_doodad.c draws its rows under the variation's,
 * ed_view.c hands it the mouse and draws its circle.
 */
#ifndef ed_paint_h
#define ed_paint_h

#include "ed_local.h"

#define ED_PAINT_ROWS 3        // palette rows: the switch, Brush Size, Density
#define ED_PAINT_MAX_SIZE 8    // tiles; the widest brush's radius, a melee map's forest edge in one pass
#define ED_PAINT_MAX_DENSITY 8 // doodads one step of a stroke tries to place at most

/* The mode's options, the palette's for as long as the editor runs: off as the editor starts, a radius of two tiles
 * and three doodads a step. */
typedef struct {
    nk_bool on;
    int size;     /* the brush's radius in tiles, 1 to ED_PAINT_MAX_SIZE */
    int density;  /* doodads a step tries to place, 1 to ED_PAINT_MAX_DENSITY */
    float at[2];  /* where the stroke's last step strewed, in world units */
} edPaint_t;

extern edPaint_t edpaint;

/* ed_doodad.c: the rows' height, their spacing included, and the rows, under the variation's */
float Ed_PaintHeight(void);
void Ed_PaintRows(void);
/* ed_view.c: a left press on the map while the mode is on and a doodad chosen starts a stroke (true: taken); a move
 * while one is under way strews again once the pointer is half the brush's radius from the last step */
bool Ed_PaintEvent(SDL_Event const *e);
/* ed_view.c's Ed_EndDrag: the stroke becomes one edit */
void Ed_PaintEnd(void);
/* ed_view.c: the brush's circle on the ground under the pointer while the mode is on and a doodad chosen */
void Ed_DrawPaint(struct nk_command_buffer *out);

#endif
