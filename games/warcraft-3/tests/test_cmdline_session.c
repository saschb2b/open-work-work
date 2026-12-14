/*
 * test_cmdline_session.c - a value the command line sets (+set, +<cvar> value) holds for that run only: config.cfg
 * keeps what the user's config said (Cvar_WriteConfig, common/cvar.c). A scripted run's `+set cl_camera_edge_scroll 0
 * +set vid_fullscreen 0`, ended by a kill, wrote both into the player's config, and the next game started windowed
 * with the screen edge scroll off. In the test-commands binary; it shares test_commands.c's engine start-up.
 */
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "test.h"

#define CMS_CONFIG "build/tests/cmdline_session.cfg"

void test_commands_setup(void);

/* The line config.cfg holds for name, into line; false when it holds none. */
static bool cms_config_line(cstring_t name, char *line, size_t size) {
    char want[64], text[256];
    FILE *file;
    bool found = false;

    Cvar_WriteConfig(CMS_CONFIG);
    file = fopen(CMS_CONFIG, "rb");
    T_NOT_NULL(file);
    if (!file) return false;
    snprintf(want, sizeof(want), "seta %s \"", name);
    while (!found && fgets(text, sizeof(text), file))
        if (!strncmp(text, want, strlen(want))) found = true, snprintf(line, size, "%s", text);
    fclose(file);
    return found;
}

/* Com_Init's order: the command line once before the configs (paths, hidden window), the user's config, the command
 * line again over it. The run sees the command line's values; config.cfg keeps the config's. */
TEST(commands, command_line_values_are_not_written_into_the_config) {
    cstring_t argv[] = { "test_commands", "+set", "cms_edge", "0", "+cms_mode", "4", "+set", "cms_fresh", "7" };
    cstring_t keep[] = { "test_commands", "-config", "" };
    char line[256];

    test_commands_setup();
    COM_InitArgv(9, argv);
    Cbuf_AddEarlyCommands(false);
    Cmd_ExecuteString("seta cms_edge 1"); /* the user's config.cfg */
    Cmd_ExecuteString("seta cms_mode 4"); /* a config line equal to the command line's value */
    Cbuf_AddEarlyCommands(true);
    Cvar_Get("cms_fresh", "2", CVAR_ARCHIVE); /* a module registers it later, archived; no config named it */
    T_STREQ(Cvar_String("cms_edge", NULL), "0");
    T_STREQ(Cvar_String("cms_mode", NULL), "4");
    T_STREQ(Cvar_String("cms_fresh", NULL), "7");
    T_ASSERT(cms_config_line("cms_edge", line, sizeof(line)));
    T_STREQ(line, "seta cms_edge \"1\"\n");
    T_ASSERT(cms_config_line("cms_mode", line, sizeof(line)));
    T_STREQ(line, "seta cms_mode \"4\"\n");
    T_ASSERT(!cms_config_line("cms_fresh", line, sizeof(line)));
    /* The player changes it in the run (Options, the console): that choice is kept. */
    Cvar_Set("cms_edge", "2");
    T_ASSERT(cms_config_line("cms_edge", line, sizeof(line)));
    T_STREQ(line, "seta cms_edge \"2\"\n");
    Cvar_Set("cms_fresh", "3");
    T_ASSERT(cms_config_line("cms_fresh", line, sizeof(line)));
    T_STREQ(line, "seta cms_fresh \"3\"\n");
    remove(CMS_CONFIG);
    COM_InitArgv(3, keep);
}
