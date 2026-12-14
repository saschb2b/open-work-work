#ifdef BZ_TESTS
/*
 * t_launch_probe.c - the launched map's script asked from a test (games/warcraft-3/tests/test_map_launch_generated.c,
 * docs/editor/map-script.md): a map whose script the editor generated holds no assertion of its own, so the launch
 * test adds a function to the running script and calls it.
 */
#include "../g_local.h"
#include "t_utils.h"

/* Adds src, which defines the function TestProbe, to the launched map's script and calls it. False when the map's
 * main() left a JASS runtime error, or TestProbe does (a failed BJassAssert, a name the script lacks). */
bool G_TestProbeMapScript(cstring_t src) {
    size_t const len = strlen(src);
    if (!level.vm || !level.scriptsStarted || jass_rterror_pending(level.vm)) return false;
    string_t buf = gi.MemAlloc(len + 1); /* jass_dobuffer changes the text in place */
    memcpy(buf, src, len + 1);
    bool const read = jass_dobuffer(level.vm, buf);
    gi.MemFree(buf);
    if (!read) return false;
    jass_callbyname(level.vm, "TestProbe", false);
    return !jass_rterror_pending(level.vm);
}
#endif
