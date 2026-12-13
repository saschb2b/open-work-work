#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass_reforged(cstring_t src);

/* Lost Temple, neutral-sight.j (#1117). Removing the only Troll left both Peasants visible to
 * each neutral viewer, even the one hidden with ShowUnit. Their terrain queries stayed false. */
TEST(wc3_neutral_sight, unit_visibility_is_independent_of_ground_sight) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0),'hpea',512,512,0)\n"
        "  local integer i = 24\n"
        "  call BJassAssert(not IsUnitVisible(u,Player(1)), \"ordinary enemy\")\n"
        "  loop\n"
        "    exitwhen i > 27\n"
        "    call BJassAssert(not IsVisibleToPlayer(512,512,Player(i)), \"ground hidden\")\n"
        "    call BJassAssert(IsUnitVisible(u,Player(i)), \"neutral sees unit\")\n"
        "    set i = i+1\n"
        "  endloop\n"
        "  call ShowUnit(u,false)\n"
        "  call BJassAssert(IsUnitVisible(u,Player(24)), \"hidden unit\")\n"
        "  call BJassAssert(not IsUnitVisible(u,Player(0)), \"hidden from owner\")\n"
        "  call BJassAssert(not IsUnitVisible(null,Player(24)), \"invalid target\")\n"
        "endfunction\n"));
    G_FowShutdown();
}
#endif
