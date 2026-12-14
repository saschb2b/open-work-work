/*
 * ed_sym.h - the Symmetry tool (ed_sym.c, docs/editor/symmetry.md): the part of the map a melee maker built (a half
 * or a quarter) copied over the rest mirrored or turned about the map's centre or a picked one (ed_symcentre.c), terrain, doodads and units as one
 * edit, the copies' owners the players whose start locations they land on. ed_ui.c's Advanced menu draws its rows,
 * ed_view.c hands it a left press on the map and draws the part a click would copy, ed_control.c registers its
 * command and its Command Palette entries.
 */
#ifndef ed_sym_h
#define ed_sym_h

#include "ed_local.h"
#include "ed_symcentre.h"

#define ED_SYM_ROWS (SYM_COUNT - 1 + ED_SYM_CENTRE_ROWS) // Advanced menu rows: one per mode, then the centre's

/* What a symmetry makes of the part it copies: one mirror image (left | right, top | bottom), three (the four
 * quarters mirrored), a half turn about the centre, or three quarter turns (a square map's four quarters). */
typedef enum { SYM_NONE, SYM_MIRROR_X, SYM_MIRROR_Y, SYM_MIRROR_4, SYM_POINT, SYM_ROTATE_4, SYM_COUNT } edSymMode_t;

/* Whether a mode can run on the open map (a quarter turn needs a square one); the pointer picks the part a click
 * copies, until it copies once, Escape, or another tool is chosen. */
bool Ed_SymCan(edSymMode_t mode);
void Ed_SymArm(edSymMode_t mode);
bool Ed_SymArmed(void);
/* The mode applied with the part of the map that holds world point x, y as the one copied; false when nothing ran. */
bool Ed_SymApply(edSymMode_t mode, float x, float y);
/* Whether another tool has the pointer (a brush, a palette object, Add Region, Paste); the pointer taken from them all
 * for the Symmetry tool or its eyedropper. */
bool Ed_SymOthers(void);
void Ed_SymTakePointer(void);

/* ed_view.c: a press on the map, true when the armed tool took it; the part a click would copy, tinted */
bool Ed_SymPress(SDL_Event const *e);
void Ed_DrawSymmetry(struct nk_command_buffer *out);
/* ed_ui.c: Escape disarms (false: the key goes on to the others); the Advanced menu's rows */
bool Ed_SymKey(SDL_Event const *e);
void Ed_SymMenu(void);

/* A facing in radians mirrored or turned by the transform (m0 x + m1 y, m2 x + m3 y), within [0, 2 pi): a
 * symmetry's copies and a mirrored or turned paste's. */
float Ed_TurnFacing(int8_t const m[4], float a);

void Ed_SymInit(void);
void Ed_SymShutdown(void);

#endif
