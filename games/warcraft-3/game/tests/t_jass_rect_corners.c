#ifdef BZ_TESTS
#include "t_utils.h"

/* Numeric and location corners are interchangeable, even when either axis is reversed. */
TEST(wc3_jass_rect_corners, constructors_and_setters_order_each_axis) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "native RectFromLoc takes location a, location b returns rect\n"
        "native SetRectFromLoc takes rect r, location a, location b returns nothing\n"
        "native GetRectMinY takes rect r returns real\n"
        "native GetRectMaxX takes rect r returns real\n"
        "function CheckRect takes rect r, real x1, real y1, real x2, real y2, string label returns nothing\n"
        "  call BJassAssert(GetRectMinX(r) == x1 and GetRectMinY(r) == y1, label + \" lower corner\")\n"
        "  call BJassAssert(GetRectMaxX(r) == x2 and GetRectMaxY(r) == y2, label + \" upper corner\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local location lo = Location(0.0, 0.0)\n"
        "  local location hi = Location(64.0, 32.0)\n"
        "  local location nw = Location(0.0, 32.0)\n"
        "  local location se = Location(64.0, 0.0)\n"
        "  local rect r = Rect(0.0, 0.0, 100.0, 100.0)\n"
        "  call CheckRect(r, 0.0, 0.0, 100.0, 100.0, \"ordered Rect\")\n"
        "  call CheckRect(Rect(100.0, 100.0, 0.0, 0.0), 0.0, 0.0, 100.0, 100.0, \"swapped Rect\")\n"
        "  call CheckRect(Rect(0.0, 100.0, 100.0, 0.0), 0.0, 0.0, 100.0, 100.0, \"mixed Rect\")\n"
        "  call CheckRect(Rect(5.0, 5.0, 5.0, 5.0), 5.0, 5.0, 5.0, 5.0, \"point Rect\")\n"
        "  call SetRect(r, 10.0, 20.0, 5.0, 15.0)\n"
        "  call CheckRect(r, 5.0, 15.0, 10.0, 20.0, \"swapped SetRect\")\n"
        "  call SetRect(r, 10.0, 15.0, 5.0, 20.0)\n"
        "  call CheckRect(r, 5.0, 15.0, 10.0, 20.0, \"mixed SetRect\")\n"
        "  call SetRect(r, 5.0, 15.0, 10.0, 20.0)\n"
        "  call CheckRect(r, 5.0, 15.0, 10.0, 20.0, \"ordered SetRect\")\n"
        "  call CheckRect(RectFromLoc(lo, hi), 0.0, 0.0, 64.0, 32.0, \"ordered RectFromLoc\")\n"
        "  call CheckRect(RectFromLoc(hi, lo), 0.0, 0.0, 64.0, 32.0, \"swapped RectFromLoc\")\n"
        "  call CheckRect(RectFromLoc(nw, se), 0.0, 0.0, 64.0, 32.0, \"mixed RectFromLoc\")\n"
        "  call SetRectFromLoc(r, hi, lo)\n"
        "  call CheckRect(r, 0.0, 0.0, 64.0, 32.0, \"swapped SetRectFromLoc\")\n"
        "  call SetRectFromLoc(r, se, nw)\n"
        "  call CheckRect(r, 0.0, 0.0, 64.0, 32.0, \"mixed SetRectFromLoc\")\n"
        "  call SetRectFromLoc(r, lo, hi)\n"
        "  call CheckRect(r, 0.0, 0.0, 64.0, 32.0, \"ordered SetRectFromLoc\")\n"
        "endfunction\n"));
}
#endif
