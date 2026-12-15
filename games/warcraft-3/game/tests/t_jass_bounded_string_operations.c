#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_bounded_string_operations, concatenation_preserves_the_first_4096_bytes) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local string value = \"0123456789ABCDEF\"\n"
        "  local string head = \"\"\n"
        "  local string exact\n"
        "  local string overflow\n"
        "  local string shifted\n"
        "  local string missing = null\n"
        "  local integer i = 0\n"
        "  local integer j = 0\n"
        "  loop\n"
        "    exitwhen i == 8\n"
        "    set value = value + value\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call BJassAssert(StringLength(value) == 4096, \"eight doublings reach the ceiling exactly\")\n"
        "  loop\n"
        "    exitwhen j == 12\n"
        "    set head = head + head + \"Q\"\n"
        "    set j = j + 1\n"
        "  endloop\n"
        "  call BJassAssert(StringLength(head) == 4095, \"one byte remains below the ceiling\")\n"
        "  set exact = head + \"X\"\n"
        "  set overflow = head + \"XY\"\n"
        "  call BJassAssert(StringLength(exact) == 4096 and SubString(exact, 4094, 4096) == \"QX\", \"last byte fits\")\n"
        "  call BJassAssert(StringLength(overflow) == 4096 and overflow == exact, \"excess right byte is discarded\")\n"
        "  set shifted = \"Z\" + value\n"
        "  call BJassAssert(SubString(shifted, 0, 4) == \"Z012\", \"left prefix survives\")\n"
        "  call BJassAssert(StringLength(shifted) == 4096 and SubString(shifted, 4094, 4096) == \"DE\", \"overflow cuts the tail\")\n"
        "  loop\n"
        "    exitwhen i == 12\n"
        "    set value = value + value\n"
        "    call BJassAssert(StringLength(value) == 4096, \"later doublings stay at the ceiling\")\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call BJassAssert(exact + missing == exact and missing + exact == exact, \"a null operand contributes no bytes\")\n"
        "  call BJassAssert(missing + missing == null, \"two null operands stay null\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_bounded_string_operations, reversed_valid_bounds_take_the_remaining_suffix) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(SubString(\"abcdef\", 4, 2) == \"ef\", \"reversed bounds preserve the suffix\")\n"
        "  call BJassAssert(SubString(\"abcdef\", 2, 1) == \"cdef\", \"suffix starts at the requested index\")\n"
        "  call BJassAssert(SubString(\"abcdef\", 2, 4) == \"cd\", \"ordinary slices keep the exclusive end\")\n"
        "  call BJassAssert(SubString(\"abcdef\", 2, 2) == \"\", \"equal bounds are empty\")\n"
        "  call BJassAssert(SubString(\"abcdef\", 6, 2) == \"\", \"suffix at the end is empty\")\n"
        "  call BJassAssert(SubString(\"abcdef\", 7, 2) == null, \"start past the end is null\")\n"
        "  call BJassAssert(SubString(\"abcdef\", -1, 3) == \"abc\", \"negative start remains clamped\")\n"
        "  call BJassAssert(SubString(\"abcdef\", 4, -1) == \"\", \"negative end still gives an empty slice\")\n"
        "endfunction\n"));
}
#endif
