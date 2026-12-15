#ifdef BZ_TESTS
#include "t_utils.h"

/* Rectangle operations cover the cells of both endpoints on each axis, including across the origin. */
TEST(wc3_jass_region_cells, rectangle_add_covers_both_endpoint_cells) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local region g = CreateRegion()\n"
        "  call RegionAddRect(g, Rect(0.0, 0.0, 100.0, 100.0))\n"
        "  call BJassAssert(IsPointInRegion(g, 124.0, 50.0), \"positive rectangle covers the x fringe\")\n"
        "  call BJassAssert(IsLocationInRegion(g, Location(50.0, 127.9)), \"location sees the y fringe\")\n"
        "  call BJassAssert(not IsPointInRegion(g, 128.0, 50.0), \"beyond the last positive x cell\")\n"
        "  call BJassAssert(not IsPointInRegion(g, 50.0, -0.1), \"below the first positive y cell\")\n"
        "  set g = CreateRegion()\n"
        "  call RegionAddRect(g, Rect(-16.0, -16.0, 16.0, 16.0))\n"
        "  call BJassAssert(IsPointInRegion(g, -32.0, 31.9), \"minimum negative and maximum positive cell\")\n"
        "  call BJassAssert(IsPointInRegion(g, 31.9, -32.0), \"both axes snap across zero\")\n"
        "  call BJassAssert(not IsPointInRegion(g, -32.1, 0.0), \"below the first negative x cell\")\n"
        "  call BJassAssert(not IsPointInRegion(g, 0.0, 32.0), \"beyond the last cross-zero y cell\")\n"
        "  call RegionClearRect(g, Rect(-16.0, -16.0, 16.0, 16.0))\n"
        "  call BJassAssert(not IsPointInRegion(g, -32.0, 31.9), \"clearing removes the fringe too\")\n"
        "endfunction\n"));
}

/* Retail includes the cell starting at an aligned maximum, and a clear uses the same coverage. */
TEST(wc3_jass_region_cells, aligned_maximum_and_clear_include_its_cell) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local region g = CreateRegion()\n"
        "  call RegionAddRect(g, Rect(0.0, 0.0, 32.0, 32.0))\n"
        "  call BJassAssert(IsPointInRegion(g, 32.0, 16.0), \"the positive aligned maximum x is included\")\n"
        "  call BJassAssert(IsPointInRegion(g, 16.0, 32.0), \"the positive aligned maximum y is included\")\n"
        "  call BJassAssert(not IsPointInRegion(g, 64.0, 16.0), \"the cell after the maximum is excluded\")\n"
        "  call RegionAddRect(g, Rect(-64.0, -64.0, -32.0, -32.0))\n"
        "  call BJassAssert(IsPointInRegion(g, -32.0, -48.0), \"the negative aligned maximum x is included\")\n"
        "  call BJassAssert(IsPointInRegion(g, -48.0, -32.0), \"the negative aligned maximum y is included\")\n"
        "  call BJassAssert(not IsPointInRegion(g, 0.0, -48.0), \"the cell after the negative maximum is excluded\")\n"
        "  call RegionAddCell(g, 65.0, 16.0)\n"
        "  call RegionClearRect(g, Rect(8.0, 8.0, 32.0, 32.0))\n"
        "  call BJassAssert(not IsPointInRegion(g, 1.0, 1.0), \"the clear removes the minimum cell\")\n"
        "  call BJassAssert(not IsPointInRegion(g, 32.0, 16.0), \"the clear removes the aligned maximum cell\")\n"
        "  call BJassAssert(IsPointInRegion(g, 65.0, 16.0), \"the clear leaves the next cell\")\n"
        "  call RegionAddRect(g, Rect(0.0, 0.0, 0.0, 24.0))\n"
        "  call BJassAssert(IsPointInRegion(g, 1.0, 1.0), \"a zero-width rectangle includes its column\")\n"
        "  call BJassAssert(not IsPointInRegion(g, 32.0, 16.0), \"the next column stays clear\")\n"
        "endfunction\n"));
}

/* The point forms supply a single point and must edit exactly its cell. */
TEST(wc3_jass_region_cells, cell_operations_affect_only_the_cell_holding_the_point) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local region g = CreateRegion()\n"
        "  call RegionAddCell(g, 40.0, 40.0)\n"
        "  call BJassAssert(IsPointInRegion(g, 32.0, 32.0), \"the cell begins at 32 on both axes\")\n"
        "  call BJassAssert(IsPointInRegion(g, 63.9, 63.9), \"the whole cell is added\")\n"
        "  call BJassAssert(not IsPointInRegion(g, 64.0, 40.0), \"no extra x cell\")\n"
        "  call BJassAssert(not IsPointInRegion(g, 40.0, 64.0), \"no extra y cell\")\n"
        "  call RegionAddCell(g, 64.0, 40.0)\n"
        "  call RegionAddCell(g, 40.0, 64.0)\n"
        "  call RegionClearCell(g, 50.0, 50.0)\n"
        "  call BJassAssert(not IsPointInRegion(g, 32.0, 32.0), \"the whole cell is cleared\")\n"
        "  call BJassAssert(IsPointInRegion(g, 64.0, 40.0), \"clearing preserves the next x cell\")\n"
        "  call BJassAssert(IsPointInRegion(g, 40.0, 64.0), \"clearing preserves the next y cell\")\n"
        "endfunction\n"));
}
#endif
