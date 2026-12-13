/* The rectangle a cine filter covers (#949). 1.29.2 fits it between the top bar and the console: a red filter on
 * White_mask.blp (cinefilter-rect.j) showed full width, from under the top bar to the console's top, at 800x600
 * and 1280x720; Battleships Crossfire's BSCFX.blp rows at v 0.092 and 0.893 drew at y 61 and 422 of 600, so the
 * picture spans y 19.5 to 470: 0.02 to 0.47 of the 0.6 canvas. Ours drew it over the whole window. */
#include "test.h"
#include "../client/client.h"

#define BLEND_AREA_PX_TOLERANCE 0.002f // FDF units; about 2 px at 600, the measurement's rounding

/* The filter takes the scene's whole width and the world frame's height, at 4:3 and on a wider scene. */
TEST(client_screen, view_blend_covers_the_world_frame_above_the_console) {
    rect_t const scenes[] = {
        { 0.0f, 0.0f, 0.8f, 0.6f },                  /* 800x600 */
        { -0.1333333f, 0.0f, 1.0666667f, 0.6f },     /* 1280x720: expand-center widens the scene */
    };
    FOR_LOOP(i, sizeof(scenes) / sizeof(*scenes)) {
        rect_t const r = SCR_ViewBlendRect(&scenes[i]);
        T_FEQ(r.x, scenes[i].x, 0.0001f);
        T_FEQ(r.w, scenes[i].w, 0.0001f);
        T_FEQ(r.y, 19.5f / 600.0f * 0.6f, BLEND_AREA_PX_TOLERANCE);
        T_FEQ(r.y + r.h, 470.2f / 600.0f * 0.6f, BLEND_AREA_PX_TOLERANCE);
    }
}

/* The fitted rectangle reaches the renderer with the filter and with the plain fade alike. */
TEST(client_screen, view_blend_publishes_its_rectangle) {
    texture_t const *pics[MAX_IMAGES] = {0};
    player_t ps = {0};
    viewDef_t view = {0};

    ps.cinefilter_color = MAKE(color32_t, 255, 0, 0, 255);
    SCR_SetupViewBlend(&view, &ps, pics);
    T_ASSERT(view.blend.rect.h > 0.0f && view.blend.rect.y > 0.0f);
    T_ASSERT(view.blend.rect.y + view.blend.rect.h < UI_BASE_HEIGHT - 0.1f);
    ps.cinefilter_color.a = 0, ps.cinefade = 1.0f;
    view = (viewDef_t){0};
    SCR_SetupViewBlend(&view, &ps, pics);
    T_ASSERT(view.blend.rect.h > 0.0f && view.blend.rect.y > 0.0f);
}
