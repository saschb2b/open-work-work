/*
 * test_com_error.c - Com_Error never returns (common/common.c, docs/architecture/runtime.md#errors). ERR_DROP unwinds
 * to the frame its own thread armed, ERR_FATAL ends the process (or, under com_fatalunwinds, unwinds like a drop so a
 * test sees it). It used to print and return for every code, so a caller ran on with the state it had just refused:
 * SV_ClearWorld wrote through the NULL cell array it had reported. Part of the test-commands binary.
 */
#include <stdio.h>
#include <string.h>

#include "common.h"
#include "test.h"

/* Raise code with an armed frame: what setjmp returned (0 if Com_Error came back) and whether the line after the
 * call ran. The frame is disarmed again, as Main_Frame leaves it between frames. */
static int com_error_raise(errorCode_t code, cstring_t text, bool *after) {
    jmp_buf frame;
    int volatile caught;
    *after = false;
    com_abortframe = &frame;
    if (!(caught = setjmp(frame))) {
        Com_Error(code, "%s", text);
        *after = true; /* NOTREACHED with the fix; the old Com_Error returned here */
    }
    com_abortframe = NULL;
    return caught;
}

/* A drop unwinds to the armed frame with ERR_DROP + 1 and leaves its text in com_errormsg for the catcher. */
TEST(com_error, drop_unwinds_to_the_armed_frame) {
    bool after;
    T_EQ(com_error_raise(ERR_DROP, "bad configstring 9999", &after), ERR_DROP + 1);
    T_ASSERT(!after);
    T_STREQ(com_errormsg, "bad configstring 9999");
}

/* The first error used to set the recursion guard for good, so every later error was reported as recursive. After a
 * drop has been caught the next error is an error of its own. */
TEST(com_error, a_caught_drop_does_not_make_the_next_error_recursive) {
    bool after;
    T_EQ(com_error_raise(ERR_DROP, "first", &after), ERR_DROP + 1);
    T_EQ(com_error_raise(ERR_DROP, "second", &after), ERR_DROP + 1);
    T_ASSERT(!after);
    T_STREQ(com_errormsg, "second");
}

/* A fatal error never returns either: the game shuts down and exits(1). The test harness's hook unwinds it instead. */
TEST(com_error, fatal_does_not_return) {
    bool after;
    com_fatalunwinds = true;
    int const caught = com_error_raise(ERR_FATAL, "out of memory for a 4x4 area grid", &after);
    com_fatalunwinds = false;
    T_EQ(caught, ERR_FATAL + 1);
    T_ASSERT(!after);
    T_STREQ(com_errormsg, "out of memory for a 4x4 area grid");
}

/* POSIX threads; the Windows build does not run this harness (as test_threads.c). */
#ifndef _WIN32
#include <pthread.h>

/* The server thread arms a frame of its own (Com_ServerWorkerMain): a longjmp may only return into its own thread's
 * stack, so com_abortframe and the message are per thread, and a drop there never lands in the main thread's frame. */
static void *Test_DropOnThread(void *result) {
    bool after;
    *(int *)result = com_error_raise(ERR_DROP, "server-thread drop", &after) == ERR_DROP + 1 && !after &&
        !strcmp(com_errormsg, "server-thread drop");
    return NULL;
}

TEST(com_error, a_drop_unwinds_on_its_own_thread) {
    jmp_buf frame;
    pthread_t thread;
    int ok = 0;
    com_abortframe = &frame;
    snprintf(com_errormsg, MAXPRINTMSG, "main");
    T_EQ(pthread_create(&thread, NULL, Test_DropOnThread, &ok), 0);
    T_EQ(pthread_join(thread, NULL), 0);
    T_ASSERT(ok);
    T_ASSERT(com_abortframe == &frame);
    T_STREQ(com_errormsg, "main");
    com_abortframe = NULL;
}
#endif
