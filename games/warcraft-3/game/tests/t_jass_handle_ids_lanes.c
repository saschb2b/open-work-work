#ifdef BZ_TESTS
/* An object a native makes once on every machine takes one handle number. Retail runs GetCameraTargetPositionLoc, or
 * Location given a camera coordinate, once per machine, and each machine's location gets the same next number. The
 * VM runs such a native once per player lane, and each lane's object took its own number: 16 numbers for one call, so
 * every later GetHandleId was off and Random Farm TD's tamper check faded the screen to black (#2897). */
#include "t_utils.h"
#include "script/handle_ids.h"

TEST(wc3_jass_handle_ids_lanes, a_per_player_object_takes_one_number) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local location before = Location(0.0, 0.0)\n"
        "  local location cam = GetCameraTargetPositionLoc()\n"
        "  local location eye = GetCameraEyePositionLoc()\n"
        "  local location mid = Location(0.0, 0.0)\n"
        "  local location made = Location(GetCameraTargetPositionX(), GetCameraTargetPositionY())\n"
        "  local location after = Location(0.0, 0.0)\n"
        "  local rect seen = Rect(0.0, 0.0, GetCameraTargetPositionX(), GetCameraTargetPositionY())\n"
        "  local location last = Location(0.0, 0.0)\n"
        "  local integer first = GetHandleId(before)\n"
        "  call BJassAssert(GetHandleId(cam) == first + 1, \"each machine's camera target has the next number\")\n"
        "  call BJassAssert(GetHandleId(eye) == first + 2, \"each machine's camera eye has the next number\")\n"
        "  call BJassAssert(GetHandleId(mid) == first + 3, \"the camera natives took one number each\")\n"
        "  call BJassAssert(GetHandleId(made) == first + 4, \"each machine's location has the next number\")\n"
        "  call BJassAssert(GetHandleId(after) == first + 5, \"a native given per-player values took one number\")\n"
        "  call BJassAssert(GetHandleId(seen) == first + 6 and GetHandleId(last) == first + 7, \"a rect takes one too\")\n"
        "  call RemoveRect(seen)\n"
        "  call RemoveLocation(cam)\n"
        "  call RemoveLocation(eye)\n"
        "  call RemoveLocation(made)\n"
        "endfunction\n"));
    T_NULL(currentplayer);
}
#endif
