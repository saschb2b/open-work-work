/*
 * ed_scale.c - the editor's UI scale (docs/editor/ui-scale.md): editor pixels are World Editor's at 100%, drawn at
 * ed.scale window pixels each. The scale comes from ed_scale or the desktop (EdGL_Scale); pointer events come in
 * divided by it, and the map's picking goes out multiplied by it (Ed_Trace, ed_view.c).
 */
#include "ed_scale.h"

/* The UI scale: ed_scale when set (1 to ED_MAX_SCALE), else the desktop's. Editor pixels are World Editor's at 100%
 * (WorldEditLayout.txt's), so at 200% every part is twice its pixels and the map keeps the window's. */
float Ed_Scale(void) {
    float const set = (float)atof(ed.ei.CvarString("ed_scale", "0")), scale = set > 0 ? set : EdGL_Scale();
    float const out = MAX(1.0f, MIN(ED_MAX_SCALE, scale));
    fprintf(stderr, "editor: UI scale %g%s\n", out, set > 0 ? " (ed_scale)" : "");
    return out;
}

/* A pointer event's place in editor pixels: SDL gives window pixels. xrel and yrel stay window pixels, so a slow drag
 * at 200% does not round to nothing; the pan (ed_pan.c) follows the pointer's place, not them. */
SDL_Event Ed_Scaled(SDL_Event const *in) {
    SDL_Event e = *in;
    if (e.type == SDL_MOUSEMOTION)
        e.motion.x = (Sint32)(e.motion.x / ed.scale), e.motion.y = (Sint32)(e.motion.y / ed.scale);
    else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP)
        e.button.x = (Sint32)(e.button.x / ed.scale), e.button.y = (Sint32)(e.button.y / ed.scale);
    return e;
}
