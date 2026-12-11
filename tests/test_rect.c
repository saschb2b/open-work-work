#include "test.h"
#include "common/shared.h"

/* The minimap camera outline is the box around the four ground points of the view (retail 1.29.2 draws a
 * rectangle as wide as the far edge, not the projected trapezoid). */
TEST(rect, bounds_of_trapezoid_is_its_enclosing_box) {
    vec2_t const corners[4] = { { 10.0f, 20.0f }, { 50.0f, 20.0f }, { 40.0f, 35.0f }, { 20.0f, 35.0f } };
    rect_t const box = Rect_bounds(corners, 4);

    T_FEQ(box.x, 10.0f, 1e-6f);
    T_FEQ(box.y, 20.0f, 1e-6f);
    T_FEQ(box.w, 40.0f, 1e-6f);
    T_FEQ(box.h, 15.0f, 1e-6f);
}

TEST(rect, bounds_ignores_corner_order) {
    vec2_t const corners[3] = { { 5.0f, -1.0f }, { -3.0f, 4.0f }, { 2.0f, 9.0f } };
    rect_t const box = Rect_bounds(corners, 3);

    T_FEQ(box.x, -3.0f, 1e-6f);
    T_FEQ(box.y, -1.0f, 1e-6f);
    T_FEQ(box.w, 8.0f, 1e-6f);
    T_FEQ(box.h, 10.0f, 1e-6f);
}

TEST(rect, bounds_of_nothing_is_empty) {
    rect_t const box = Rect_bounds(NULL, 0);

    T_FEQ(box.w, 0.0f, 1e-6f);
    T_FEQ(box.h, 0.0f, 1e-6f);
}
