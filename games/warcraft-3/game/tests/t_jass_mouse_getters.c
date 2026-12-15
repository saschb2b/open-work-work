#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

bool run_test_jass_reforged(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

TEST(wc3_jass_mouse, getters_outside_mouse_events) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local integer ticks = 0\n"
        "  loop\n"
        "    exitwhen ticks == 2\n"
        "    call BJassAssert(BlzGetTriggerPlayerMouseX() == 0.0, \"mouse X is zero\")\n"
        "    call BJassAssert(BlzGetTriggerPlayerMouseY() == 0.0, \"mouse Y is zero\")\n"
        "    call BJassAssert(BlzGetTriggerPlayerMousePosition() == null, \"mouse position is null\")\n"
        "    call BJassAssert(GetHandleId(BlzGetTriggerPlayerMouseButton()) == 0, \"mouse button ID is zero\")\n"
        "    set ticks = ticks + 1\n"
        "  endloop\n"
        "endfunction\n"));
}
#endif
