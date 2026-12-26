/*
 * test_launcher_replay.c - a start with a replay's file, which is all a double click on one passes (issue #3428): it goes
 * past the launcher and queues `replay` with the whole path (common/cmd.c). A launcher that has to ask for the Warcraft
 * III folder first starts the game with the replay once it knows, and one dropped on the launcher, as macOS hands over a
 * double click, opens at once (client/cl_launcher.c). The word used to be ignored, and the drop was refused as no
 * Warcraft III folder.
 */
#include <string.h>
#ifdef _WIN32
#include <stdlib.h>
#else
#include <unistd.h>
#endif

#include "test_launcher.h"

#define LRP_FILE "My games/First night.owr"

static PATHSTR lrp_opened, lrp_dir;
static uint32_t lrp_opens, lrp_others;

static void LRP_Replay_f(void) { snprintf(lrp_opened, sizeof(lrp_opened), "%s", Cmd_Argv(1)), lrp_opens++; }
static void LRP_Other_f(void) { lrp_others++; }

/* The program's late commands for a command line, as main() queues and runs them. */
static void LRP_Commands(cstring_t word, cstring_t next) {
    cstring_t argv[] = { "openwarcraft3", "-tft", word, next }, none[] = { "openwarcraft3" };
    test_commands_setup();
    if (!Cmd_Exists("replay")) Cmd_AddCommand("replay", LRP_Replay_f);
    if (!Cmd_Exists("lrp_other")) Cmd_AddCommand("lrp_other", LRP_Other_f);
    lrp_opens = lrp_others = 0, lrp_opened[0] = '\0';
    COM_InitArgv(next ? 4 : 3, argv);
    Cbuf_AddEarlyCommands(true);
    Cbuf_AddLateCommands();
    Cbuf_Execute();
    COM_InitArgv(1, none);
}

/* What the system calls the file a word names. */
static cstring_t LRP_Whole(cstring_t word) {
    static PATHSTR whole;
#ifdef _WIN32
    T_NOT_NULL(_fullpath(whole, word, sizeof(whole)));
#else
    PATHSTR dir;
    T_NOT_NULL(getcwd(dir, sizeof(dir)));
    T_ASSERT(snprintf(whole, sizeof(whole), "%s%s%s", *word == '/' ? "" : dir, *word == '/' ? "" : "/", word) < (int)sizeof(whole));
#endif
    return whole;
}

TEST(launcher, a_replays_file_on_the_command_line_opens_that_file) {
    /* a relative name, and two that would run a command of their own */
    cstring_t const files[] = { LRP_FILE, "/tmp/a//b;lrp_other;.OWR", "/tmp/x\";lrp_other;\".owr" };
    FOR_LOOP(i, sizeof(files) / sizeof(*files)) {
        LRP_Commands(files[i], NULL);
        T_EQ(lrp_opens, 1u);
        T_STREQ(lrp_opened, LRP_Whole(files[i]));
        T_EQ(lrp_others, 0u);
    }
    LRP_Commands("+echo", "x\nlrp_other\n.owr"); /* a line break in a word ends no command */
    T_EQ(lrp_others, 0u);
}

TEST(launcher, words_that_are_no_replays_file_open_nothing) {
    cstring_t const words[] = { "notes.txt", ".owr", "-First night.owr", "" };
    FOR_LOOP(i, sizeof(words) / sizeof(*words)) {
        LRP_Commands(words[i], NULL);
        T_EQ(lrp_opens, 0u);
    }
    LRP_Commands("+replay", "First night.owr"); /* the command's own word stays a name in the replays folder */
    T_EQ(lrp_opens, 1u);
    T_STREQ(lrp_opened, "First night.owr");
}

TEST(launcher, a_replays_file_goes_past_the_launcher) {
    cstring_t argv[] = { "openwarcraft3", LRP_FILE }, shown[] = { "openwarcraft3", "-launcher", LRP_FILE };
    LT_Begin(NULL);
    LT_Install("launcher-replay", true, lrp_dir);
    Cvar_Set("data", lrp_dir);
    T_EQ(LT_Run(2, argv), LAUNCH_PLAY);
    T_EQ(lt.renderer_inits, 0u);
    T_STREQ(Cvar_String("fs_expansion", ""), "1");
    T_ASSERT(!CL_LauncherDirectArg("Maps/(2)Rivercross.w3m"));

    launcherArgs_t args;
    CL_LauncherArgs(3, shown, &args);
    T_ASSERT(args.launcher);
    T_STREQ(args.replay, LRP_FILE);
    CL_LauncherArgs(1, shown, &args);
    T_NULL(args.replay);
}

/* The first start of all: the launcher asks for the folder, and the replay opens without a press of Play. A press of it
 * later starts a plain game. */
static void LRP_StepFolder(void) {
    switch (lt.stage) {
    case 0:
        if (!LT_Chooser()) return;
        T_EQ(lt.starts, 0u);
        LT_Drop(lrp_dir), lt.stage++;
        break;
    case 1:
        if (!lt.starts) return;
        T_ASSERT(strstr(lt.args, "-play") && strstr(lt.args, lrp_dir) && strstr(lt.args, "-tft"));
        T_ASSERT(strstr(lt.args, LRP_FILE) != NULL);
        lt.stage++, lt.frames = 0;
        break;
    case 2:
        if (lt.frames < 120) return; /* past LN_START_HOLD on the stand-in's clock */
        T_EQ(lt.starts, 1u);
        LT_Pad(SDL_CONTROLLER_BUTTON_START), lt.stage++;
        break;
    case 3:
        if (lt.starts != 2) return;
        T_ASSERT(strstr(lt.args, "-play") && !strstr(lt.args, LRP_FILE));
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT }), lt.stage++;
        break;
    }
}

TEST(launcher, the_first_start_opens_the_replay_once_it_knows_the_folder) {
    cstring_t argv[] = { "openwarcraft3", LRP_FILE };
    LT_Begin(LRP_StepFolder);
    LT_Install("launcher-replay-first", true, lrp_dir);
    lt.close_on_start = false;
    T_EQ(LT_Run(2, argv), LAUNCH_QUIT);
    T_EQ(lt.stage, 4u);
}

/* Dropped on the page, a replay opens at once; dropped while the launcher still asks for the folder, after that. */
static void LRP_StepDrop(void) {
    if (lt.stage == 0 && LT_Find("Play") && !LT_Chooser()) LT_Drop(LRP_FILE), lt.stage++;
}

static void LRP_StepDropEarly(void) {
    if (lt.stage == 0 && LT_Chooser()) {
        LT_Drop(LRP_FILE);
        T_EQ(lt.starts, 0u);
        LT_Drop(lrp_dir), lt.stage++;
    }
}

TEST(launcher, a_replay_dropped_on_the_launcher_opens) {
    char want[MAX_PATHLEN + 64];
    ltStep_t const steps[] = { LRP_StepDrop, LRP_StepDropEarly };
    FOR_LOOP(i, 2) {
        LT_Begin(steps[i]);
        LT_Install("launcher-replay-drop", true, lrp_dir);
        Cvar_Set("data", i ? "" : lrp_dir);
        T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
        T_EQ(lt.stage, 1u);
        T_EQ(lt.starts, 1u);
        snprintf(want, sizeof(want), "-play -data %s -tft %s", lrp_dir, LRP_FILE);
        T_STREQ(lt.args, want);
    }
}
