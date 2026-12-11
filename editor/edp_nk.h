/*
 * edp_nk.h - shared Nuklear configuration for the game-neutral editor platform (editor/) and every domain module
 * built on top of it. Enables 32-bit draw indices (NK_UINT_DRAW_INDEX) so anti-aliased UI chrome and dense map
 * overlays never hit the 16-bit 65,536-vertex ceiling.
 */
#ifndef edp_nk_h
#define edp_nk_h

#define NK_INCLUDE_FIXED_TYPES
#define NK_INCLUDE_STANDARD_BOOL
#define NK_INCLUDE_STANDARD_VARARGS
#define NK_INCLUDE_DEFAULT_ALLOCATOR
#define NK_INCLUDE_VERTEX_BUFFER_OUTPUT
#define NK_INCLUDE_FONT_BAKING
#define NK_INCLUDE_DEFAULT_FONT
#define NK_UINT_DRAW_INDEX
#define NK_INPUT_MAX 1024 // bytes; per-frame typed text capacity (default 16 drops fast typing and scripted input)
#include "vendor/nuklear/src/nuklear.h"

#endif
