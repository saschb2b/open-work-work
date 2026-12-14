#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "jass/jass.h"

/* jass_profile, the `jass` column of wc3_frame_profile (docs/games/warcraft-3/server-tick.md): the VM reads the
 * host clock only at its outermost call or resume, never while profiling is off, and a script that calls back into
 * the VM (ExecuteFunc inside an action) counts once. The fake clock moves 1 ms per read. */
extern jassModule_t jass_funcs[];
extern jassRawcode_t jass_rawcodes[];

static uint32_t tjp_reads;
static double tjp_clock(void) { return (double)++tjp_reads; }

TEST(wc3_jass_profile, outermost_calls_read_the_clock_once_each_and_only_while_on) {
    char source[] =
        "native ExecuteFunc takes string funcName returns nothing\n"
        "globals\n"
        "integer ran = 0\n"
        "endglobals\n"
        "function inner takes nothing returns nothing\n"
        "set ran = ran + 1\n"
        "endfunction\n"
        "function outer takes nothing returns nothing\n"
        "call ExecuteFunc(\"inner\")\n"
        "call ExecuteFunc(\"inner\")\n"
        "endfunction\n";
    jass_sethost(&(jassHost_t){ .MemAlloc = gi.MemAlloc, .MemFree = gi.MemFree, .GetTime = gi.GetTime, .natives = jass_funcs, .rawcodes = jass_rawcodes, .HandleId = G_JassHandleId, .Clock = tjp_clock });
    jass_t *vm = jass_newstate();
    T_ASSERT(jass_dobuffer(vm, source));
    tjp_reads = 0;
    jass_profile(false);
    jass_callbyname(vm, "outer", false);
    T_EQ(tjp_reads, 0u);
    T_ASSERT(jass_profile(true) == 0.0);
    jass_callbyname(vm, "outer", false); /* synchronous: jass_call's bracket, the two ExecuteFuncs inside it */
    T_EQ(tjp_reads, 2u);
    jass_callbyname(vm, "outer", true); /* as a trigger action: jass_resume's bracket */
    jass_runevents(vm);
    T_EQ(tjp_reads, 4u);
    T_ASSERT(jass_profile(false) == 2.0);
    T_ASSERT(jass_profile(false) == 0.0);
    T_ASSERT(!jass_rterror_pending(vm));
    jass_close(vm);
}
#endif
