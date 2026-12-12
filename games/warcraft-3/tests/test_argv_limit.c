/*
 * test_argv_limit.c - the command line's argument limit (COM_InitArgv, common/common.c). A scripted run's long line
 * of +screenshot/+wait steps is kept whole, a line over MAX_NUM_ARGVS is refused before anything is written, and the
 * engine state beside com_argv is left alone either way. In the test-commands binary; it shares test_commands.c's
 * engine start-up and fixture archive (test_commands_setup).
 */
#include <stdio.h>
#include "common.h"
#include "test.h"

#define ARGV_TEST_STEPS 100 // "+set test_argv_step N" triples; 301 arguments, past Quake 2's 50 and the 64 a
                            // screenshot tour (+screenshot 20 +wait 60, repeated) went over and crashed at
#define ARGV_TEST_VAL 12 // bytes; any int's 10 digits, its sign and the NUL: with 8, GCC's -Wformat-truncation
                         // (CI's -Werror) cannot rule out a cut "%d" of an int argument

void test_commands_setup(void);

/* argv[0], then steps "+set test_argv_step <1..steps>": the cvar's value says how far the line was read. */
static int argv_test_line(cstring_t *argv, char (*vals)[ARGV_TEST_VAL], int steps) {
    argv[0] = "test_commands";
    for (int i = 0; i < steps; i++) {
        snprintf(vals[i], sizeof(vals[i]), "%d", i + 1);
        argv[1 + i * 3] = "+set", argv[2 + i * 3] = "test_argv_step", argv[3 + i * 3] = vals[i];
    }
    return 1 + steps * 3;
}

/* The archive table lies beside com_argv in the binary, and the old 64-argument check printed and went on copying
 * every argument past the 65th into it: the run crashed in the filesystem. Every argument is kept, the last one is
 * read, and the fixture archive still reads. */
TEST(argv, long_scripted_line_keeps_every_argument) {
    static cstring_t argv[1 + ARGV_TEST_STEPS * 3];
    static char vals[ARGV_TEST_STEPS][ARGV_TEST_VAL];
    cstring_t keep[] = { "test_commands", "-config", "" };
    int const argc = argv_test_line(argv, vals, ARGV_TEST_STEPS);

    test_commands_setup();
    Cvar_Set("test_argv_step", "0");
    COM_InitArgv(argc, argv);
    T_EQ(COM_Argc(), argc);
    T_STREQ(COM_Argv(argc - 1), "100");
    Cbuf_AddEarlyCommands(true);
    T_STREQ(Cvar_String("test_argv_step", NULL), "100");
    T_ASSERT(FS_FileExists("Scripts\\common.j"));
    COM_InitArgv(3, keep);
}

/* MAX_NUM_ARGVS arguments are taken whole; one more refuses the line before anything is written, so the line before
 * stays and nothing past com_argv changes. Com_Init then exits with a failure status. */
TEST(argv, line_over_the_limit_is_refused_whole) {
    static cstring_t argv[MAX_NUM_ARGVS + 1];
    cstring_t keep[] = { "test_commands", "-config", "" };

    test_commands_setup();
    for (int i = 0; i < MAX_NUM_ARGVS - 1; i++) argv[i] = "1";
    argv[MAX_NUM_ARGVS - 1] = "last", argv[MAX_NUM_ARGVS] = "over";
    T_ASSERT(COM_InitArgv(MAX_NUM_ARGVS, argv));
    T_EQ(COM_Argc(), MAX_NUM_ARGVS);
    T_STREQ(COM_Argv(MAX_NUM_ARGVS - 1), "last");
    T_ASSERT(COM_InitArgv(3, keep));
    T_ASSERT(!COM_InitArgv(MAX_NUM_ARGVS + 1, argv));
    T_EQ(COM_Argc(), 3);
    T_STREQ(COM_Argv(1), "-config");
    T_STREQ(COM_Argv(MAX_NUM_ARGVS - 1), "");
    T_ASSERT(FS_FileExists("Scripts\\common.j"));
}
