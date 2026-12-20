/*
 * test_config_merge.c - the launcher and the game it started share config.cfg (common/config_merge.c, Cvar_WriteConfig):
 * each writes the whole file, so the later writer took the other's changes back. Turning "Start the game directly" off
 * in the launcher during a game came back on once the game quit. In the test-commands binary.
 */
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "common/config_merge.h"
#include "test.h"

void test_commands_setup(void);

static void cfm_expect(cstring_t mine, cstring_t base, cstring_t now, cstring_t want) {
    string_t const out = Config_Merge(mine, base, now);
    T_STREQ(out, want);
    MemFree(out);
}

TEST(commands, config_merge_keeps_what_only_the_other_program_changed) {
    /* The other one changed b and added d; this one changed a. */
    cfm_expect("// head\nseta a \"2\"\nseta b \"1\"\n", "// head\nseta a \"1\"\nseta b \"1\"\n",
               "// head\nseta a \"1\"\nseta b \"9\"\nseta d \"4\"\n",
               "// head\nseta a \"2\"\nseta b \"9\"\nseta d \"4\"\n");
    /* Both changed a: the writer's own choice, the later one. */
    cfm_expect("seta a \"2\"\n", "seta a \"1\"\n", "seta a \"3\"\n", "seta a \"2\"\n");
    /* The other one unbound F5 and bound F6; a key this one unbound stays off. */
    cfm_expect("bind F5 \"save\"\n", "bind F5 \"save\"\nbind F7 \"x\"\n", "bind F6 \"load\"\nbind F7 \"x\"\n",
               "bind F6 \"load\"\n");
    /* bind and unbind are one setting of a key: F5 bound again there, F6 at its default there, F7 bound here. */
    cfm_expect("unbind F5\nunbind F6\nbind F7 \"x\"\n", "unbind F5\nunbind F6\n", "bind F5 \"save\"\nunbind F7\n",
               "bind F5 \"save\"\nbind F7 \"x\"\n");
    /* A cvar the other one does not know is no change; names are whole words. */
    cfm_expect("seta ab \"1\"\nseta a \"1\"\n", "seta ab \"1\"\nseta a \"1\"\n", "seta a \"5\"\n",
               "seta ab \"1\"\nseta a \"5\"\n");
    /* A file without a last newline. */
    cfm_expect("seta a \"1\"", "seta a \"1\"", "seta a \"2\"", "seta a \"2\"\n");
}

static bool cfm_holds(cstring_t path, cstring_t line) {
    static char text[65536];
    FILE *f = fopen(path, "rb");
    size_t const n = f ? fread(text, 1, sizeof(text) - 1, f) : 0;
    if (f) fclose(f);
    text[n] = '\0';
    return strstr(text, line) != NULL;
}

TEST(commands, config_write_keeps_the_launchers_change_made_during_the_game) {
    char path[MAX_PATHLEN];
    FILE *f;
    test_commands_setup();
    snprintf(path, sizeof(path), "%s", Test_TempPath("config-shared.cfg"));
    Cvar_Set("config", path);
    Cvar_Get("cfm_direct", "1", CVAR_ARCHIVE), Cvar_Get("cfm_volume", "50", CVAR_ARCHIVE);
    Cvar_Set("cfm_direct", "0"), Cvar_Set("cfm_volume", "50");
    remove(path);
    Cvar_WriteConfig(path);
    T_ASSERT(Cvar_LoadConfig(path)); /* the game reads it at its start */
    Cbuf_Execute();
    if ((f = fopen(path, "wb"))) fputs("seta cfm_direct \"1\"\nseta cfm_volume \"50\"\n", f), fclose(f); /* the launcher */
    Cvar_Set("cfm_volume", "80"); /* Options in the game */
    Cvar_WriteConfig(path);
    T_ASSERT(cfm_holds(path, "seta cfm_direct \"1\"\n"));
    T_ASSERT(cfm_holds(path, "seta cfm_volume \"80\"\n"));
    /* Options writes, then the quit writes again: the launcher's change still stands. */
    Cvar_WriteConfig(path);
    T_ASSERT(cfm_holds(path, "seta cfm_direct \"1\"\n"));
    /* This program's own next change of the same setting counts. */
    Cvar_Set("cfm_direct", "7");
    Cvar_WriteConfig(path);
    T_ASSERT(cfm_holds(path, "seta cfm_direct \"7\"\n"));
    remove(path);
    Cvar_Set("config", "");
}
