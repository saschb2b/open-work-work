#ifndef WC3_R_UBERSPLAT_H
#define WC3_R_UBERSPLAT_H

#include "renderer/r_game.h"
#include <limits.h>
#include <math.h>

/* A row of Splats\UberSplatData.slk: the large picture a building stands on or a model's UBR event leaves. r_game.c owns
 * the rows and the events' pictures, r_ubersplat.c the buildings'. Times in seconds, colours 0 to 255. */
typedef struct {
    cstring_t name;
    cstring_t dir;
    cstring_t file;
    cstring_t blend_mode;
    float scale, birth_time, pause_time, decay_time;
    float start_r, start_g, start_b, start_a;
    float middle_r, middle_g, middle_b, middle_a;
    float end_r, end_g, end_b, end_a;
    texture_t const *texture;
    bool texture_attempted;
} wc3UberSplatData_t;

typedef struct { float r, g, b, a; } wc3SplatColorValue_t;

/* 1.29.2 keeps the low byte of the number: the alpha of 256 of UberSplatData HFS1, the first of Flame Strike's two marks,
 * hides it, 300 is as faint as 44 and 1 is 1 of 255 (#3111). */
static inline uint8_t R_W3SplatChannel(float value) {
    return isfinite(value) && fabsf(value) < INT_MAX ? (uint8_t)((int)value & 0xff) : 0;
}

static inline color32_t R_W3SplatColor(wc3SplatColorValue_t const *value) {
    return MAKE(color32_t, R_W3SplatChannel(value->r), R_W3SplatChannel(value->g),
                R_W3SplatChannel(value->b), R_W3SplatChannel(value->a));
}

static inline color32_t R_W3LerpSplatColor(color32_t a, color32_t b, float t) {
    t = MAX(0.0f, MIN(1.0f, t));
    return MAKE(color32_t,
                (uint8_t)LerpNumber(a.r, b.r, t),
                (uint8_t)LerpNumber(a.g, b.g, t),
                (uint8_t)LerpNumber(a.b, b.b, t),
                (uint8_t)LerpNumber(a.a, b.a, t));
}

/* The row with this picture and size, the two things the game names of a building's ground; NULL without one. */
wc3UberSplatData_t const *R_W3UberSplatOf(texture_t const *texture, float size);

/* The colour of an event's picture `elapsed` ms after the event: Start to Middle in BirthTime, Middle for PauseTime, then
 * to End in Decay. */
color32_t R_W3UberSplatColor(wc3UberSplatData_t const *row, uint32_t elapsed);

/* The ground textures under the scene's buildings, before everything else that lies on the ground. */
void R_W3DrawGroundTextures(void);
void R_W3ClearGroundTextures(void);

#endif
