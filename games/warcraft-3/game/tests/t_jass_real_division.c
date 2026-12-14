#ifdef BZ_TESTS
#include "t_utils.h"

/* A real zero divisor ends its own thread, including through ModuloReal's scripted quotient. */
TEST(wc3_jass_real_division, zero_divisors_end_only_the_current_thread) {
    static cstring_t const expressions[] = {
        "5.0 / zero",
        "zero / zero",
        "ModuloReal(5.0, zero)",
        "5.0 / 0",
        "5 / 0.0",
        "5.0 / (-0.0)",
    };

    for (size_t i = 0; i < sizeof(expressions) / sizeof(expressions[0]); ++i) {
        char script[1500];
        snprintf(script, sizeof(script),
            "native ExecuteFunc takes string name returns nothing\n"
            "native I2R takes integer i returns real\n"
            "native R2I takes real r returns integer\n"
            "globals\n"
            "  real zero = 0.0\n"
            "  boolean finished = false\n"
            "endglobals\n"
            "function ModuloReal takes real dividend, real divisor returns real\n"
            "  local real modulus = dividend - I2R(R2I(dividend / divisor)) * divisor\n"
            "  if modulus < 0.0 then\n"
            "    set modulus = modulus + divisor\n"
            "  endif\n"
            "  return modulus\n"
            "endfunction\n"
            "function Divide takes nothing returns nothing\n"
            "  local real result = %s\n"
            "  set finished = true\n"
            "endfunction\n"
            "function OtherThread takes nothing returns nothing\n"
            "  call BJassAssert(5.0 / 2.0 == 2.5, \"real quotient retains the fraction\")\n"
            "  call BJassAssert(5 / 2.0 == 2.5 and 5.0 / 2 == 2.5, \"mixed quotients retain the fraction\")\n"
            "  call BJassAssert(5 / 2 == 2, \"two integers still divide as integers\")\n"
            "  call QuestSetCompleted(CreateQuest(), true)\n"
            "endfunction\n"
            "function main takes nothing returns nothing\n"
            "  call ExecuteFunc(\"Divide\")\n"
            "  call BJassAssert(not finished, \"zero divisor must end its thread\")\n"
            "  call ExecuteFunc(\"OtherThread\")\n"
            "endfunction\n", expressions[i]);
        T_ASSERT(run_test_jass_error(script, "real division by zero"));
        T_ASSERT(level.quests[0].completed);
        G_RemoveQuest(&level.quests[0]);
    }
}
#endif
