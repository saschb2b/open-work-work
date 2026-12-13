/*
 * cl_scene_fog.c: the server-authored scene fog (CS_SCENE_FOG) copied into the view. A file of its own so the core
 * tests reach it without cl_view.c's renderer and world state.
 */
#include "client.h"

/* Copy CS_SCENE_FOG into the world view; a menu or portrait view and a cleared string draw no fog. */
void V_UpdateSceneFog(viewDef_t *view, bool world) {
    static bool invalid_logged;
    int style = 0;
    float start = 0.0f, end = 0.0f, density = 0.0f;
    float red = 0.0f, green = 0.0f, blue = 0.0f;

    if (!view) return;
    view->fogEnable = false;
    view->fogEquation = FOG_LINEAR;
    view->fogStart = view->fogEnd = view->fogDensity = 0.0f;
    view->fogColor = (vec3_t){0};
    if (!world || !*cl.configstrings[CS_SCENE_FOG]) {
        invalid_logged = false;
        return;
    }
    if (sscanf(cl.configstrings[CS_SCENE_FOG], "%d %f %f %f %f %f %f",
               &style, &start, &end, &density, &red, &green, &blue) != 7) {
        if (!invalid_logged) fprintf(stderr, "CL: invalid scene fog configstring\n");
        invalid_logged = true;
        return;
    }
    if (style > FOG_EXP2 + 1) {
        if (!invalid_logged) fprintf(stderr, "CL: scene fog style %d names no fog equation\n", style);
        invalid_logged = true;
        return;
    }
    invalid_logged = false;
    if (style <= 0) return;
    /* Fix (#991): the density was dropped and every style drew the linear ramp; 1.29.2 draws styles 2 and 3
     * (SetTerrainFogEx 1 and 2) as exponential curves in the density alone. */
    view->fogEnable = true;
    view->fogEquation = (fogEquation_t)(style - 1);
    view->fogStart = start;
    view->fogEnd = end;
    view->fogDensity = density;
    view->fogColor = (vec3_t){ red, green, blue };
}
