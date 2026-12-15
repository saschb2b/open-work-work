#include "test.h"
#include "renderer/r_game.h"
#include "games/warcraft-3/common/effect_rotation.h"

/* test_renderer_game.c compiles the production entity matrix under this name. */
void R_TestEntityMatrixFromEnts(renderEntity_t const *entity, mat4_t *matrix);

TEST(renderer_game, point_effect_axes_compose_about_the_model_origin) {
    renderEntity_t e = { .flags = RF_NOT_SELECTABLE, .scale = 2, .origin = { 11, 12, 13 },
        .angle = 1.5707963f, .hover_value = W3_EffectTilt(1.5707963f, 1.5707963f) };
    mat4_t matrix;
    R_TestEntityMatrixFromEnts(&e, &matrix);
    /* Rx Ry Rz takes forward to up, left to right and up to forward. */
    float const expected[] = { 0, 0, 2, 0, 0, -2, 0, 0, 2, 0, 0, 0, 11, 12, 13, 1 };
    FOR_LOOP(i, 16) T_FEQ(matrix.v[i], expected[i], 0.0001f);
    e.attachment_name = "Overhead";
    R_TestEntityMatrixFromEnts(&e, &matrix);
    T_FEQ(matrix.v[1], 2, 0.0001f);
    T_FEQ(matrix.v[10], 2, 0.0001f);
    e.attachment_name = NULL;
    e.flags = 0;
    R_TestEntityMatrixFromEnts(&e, &matrix);
    T_FEQ(matrix.v[10], 2, 0.0001f);
}
