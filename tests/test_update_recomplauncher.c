/*
 * test_update_recomplauncher.c — the updater and RecompLauncher (docs/recomplauncher.md): an archive may carry the
 * top-level recomplauncher.json the launcher reads beside the program, and RECOMPLAUNCHER=1 marks a copy the launcher
 * installs and updates, which never updates itself.
 */
#include "test.h"
#include "update.h"

#include <stdlib.h>

/* RECOMPLAUNCHER set to value, or removed for NULL. */
static void test_launcher_env(cstring_t value) {
#ifdef _WIN32
    _putenv_s("RECOMPLAUNCHER", value ? value : "");
#else
    value ? setenv("RECOMPLAUNCHER", value, 1) : unsetenv("RECOMPLAUNCHER");
#endif
}

TEST(update, archive_may_carry_the_recomplauncher_manifest_beside_the_program) {
    char out[MAX_PATHLEN];
    T_ASSERT(UPD_SafeEntry("recomplauncher.json", out, sizeof(out))); T_STREQ(out, "recomplauncher.json");
    T_ASSERT(UPD_SafeEntry("./recomplauncher.json", out, sizeof(out))); T_STREQ(out, "recomplauncher.json");
    cstring_t const bad[] = { "update.json", "RecompLauncher.json", "recomplauncher.json.bak", "Maps/recomplauncher.json",
                              "recompdata/config.cfg", NULL };
    for (cstring_t const *b = bad; *b; b++) T_ASSERT(!UPD_SafeEntry(*b, out, sizeof(out)));
}

TEST(update, a_copy_recomplauncher_started_does_not_update_itself) {
    cstring_t const was = getenv("RECOMPLAUNCHER");
    char keep[64] = "";
    if (was) strlcpy(keep, was, sizeof(keep));
    test_launcher_env("1");
    T_ASSERT(UPD_LauncherManaged());
    test_launcher_env("0");
    T_ASSERT(!UPD_LauncherManaged());
    test_launcher_env(NULL);
    T_ASSERT(!UPD_LauncherManaged());
    test_launcher_env(was ? keep : NULL);
}
