/*
 * test_client_canvas_dim_corners.c — on a window wider than 4:3 the world shows beside the centred console and upper
 * bar, so the view blend (a script dialog's dim, a cine filter, a fade) has to cover it there too (#1349): it was
 * drawn between the top bar and the console only, and left the four corners beside them at full brightness. The
 * picture of a textured filter still spans 1.29.2's band (#949, tests/test_net_view_blend_area.c).
 */
#include "test.h"
#include "../../client/ui_layout.h"

void test_client_stubs_init(void);
void test_client_stubs_set_window_size(uint32_t width, uint32_t height);
void test_client_stubs_set_canvas_policy(UICANVASPOLICY policy);

#define DIMC_EPS 0.0001f // FDF units or texture coordinates; float rounding only

/* The texture coordinate the published quad puts at height y of the scene. */
static float dimc_v_at(viewDef_t const *view, float y) {
    return view->blend.uv.y + (y - view->blend.rect.y) / view->blend.rect.h * view->blend.uv.h;
}

static void dimc_setup(viewDef_t *view, player_t *ps, uint32_t width, uint32_t height) {
    static texture_t const *pics[MAX_IMAGES];
    test_client_stubs_init();
    test_client_stubs_set_canvas_policy(UI_CANVAS_POLICY);
    test_client_stubs_set_window_size(width, height);
    *view = (viewDef_t){0};
    SCR_SetupViewBlend(view, ps, pics);
}

/* G_WriteClientCineFilter's dim at 1280x720: the quad covers the whole scene, the corners beside the console and the
 * upper bar included. */
TEST(client_canvas_dim_corners, dialog_dim_covers_the_world_beside_the_bars) {
    player_t ps = { .cinefilter_color = MAKE(color32_t, 0, 0, 0, 157), .cinefilter_blendmode = BLEND_MODE_BLEND };
    viewDef_t view;
    dimc_setup(&view, &ps, 1280, 720);
    rect_t const scene = CL_Canvas()->scene, root = SCR_LayoutSceneRect();
    T_ASSERT(scene.x < root.x - 0.1f);
    T_EQ(view.blend.color.a, 157);
    T_FEQ(view.blend.rect.x, scene.x, DIMC_EPS);
    T_FEQ(view.blend.rect.w, scene.w, DIMC_EPS);
    T_FEQ(view.blend.rect.y, scene.y, DIMC_EPS);
    T_FEQ(view.blend.rect.y + view.blend.rect.h, scene.y + scene.h, DIMC_EPS);
}

/* A plain fade takes the same quad, so a fade to black leaves no lit corner either. */
TEST(client_canvas_dim_corners, fade_covers_the_world_beside_the_bars) {
    player_t ps = { .cinefade = 1.0f };
    viewDef_t view;
    dimc_setup(&view, &ps, 1280, 720);
    T_EQ(view.blend.color.a, 255);
    T_FEQ(view.blend.rect.y, CL_Canvas()->scene.y, DIMC_EPS);
    T_FEQ(view.blend.rect.h, CL_Canvas()->scene.h, DIMC_EPS);
}

/* A textured filter's picture keeps the band 1.29.2 draws it in: the map's texture coordinates land on the band's
 * edges, and the rows above and below it clamp (or repeat) as the filter's wrap says. */
TEST(client_canvas_dim_corners, filter_picture_keeps_its_band) {
    player_t ps = { .cinefilter_color = MAKE(color32_t, 255, 255, 255, 255),
                    .cinefilter_uv = { { 0.1f, 0.2f }, { 0.9f, 0.8f } } };
    viewDef_t view;
    dimc_setup(&view, &ps, 1280, 720);
    rect_t const band = SCR_ViewBlendRect(&CL_Canvas()->scene);
    T_FEQ(dimc_v_at(&view, band.y), 0.2f, DIMC_EPS);
    T_FEQ(dimc_v_at(&view, band.y + band.h), 0.8f, DIMC_EPS);
    T_FEQ(view.blend.uv.x, 0.1f, DIMC_EPS);
    T_FEQ(view.blend.uv.w, 0.8f, DIMC_EPS);
    T_FEQ(view.blend.rect.x, band.x, DIMC_EPS);
    T_FEQ(view.blend.rect.w, band.w, DIMC_EPS);
}
