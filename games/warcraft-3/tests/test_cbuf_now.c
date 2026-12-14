/*
 * test_cbuf_now.c - a key's binding runs at once, ahead of a script that waits in the command buffer
 * (Cbuf_ExecuteNow, client/keys.c; tools/oww_input.py drives the game with such scripts).
 */
#include "common.h"
#include "test.h"

void test_commands_setup(void);

static uint32_t cbn_runs, cbn_order[4];

static void cbn_count_f(void) { cbn_order[cbn_runs++ % 4] = (uint32_t)atoi(Cmd_Argv(1)); }

TEST(commands, execute_now_runs_ahead_of_a_waiting_script) {
    test_commands_setup();
    if (!Cmd_Exists("cbn_count")) Cmd_AddCommand("cbn_count", cbn_count_f);
    Cbuf_Clear();
    cbn_runs = 0;
    Cbuf_AddText("wait 3\ncbn_count 9\n");
    Cbuf_Execute(); /* the script's wait holds the rest for three frames */
    T_EQ(cbn_runs, 0);
    Cbuf_ExecuteNow("cbn_count 1; cbn_count 2\ncbn_count \"3;\"");
    T_EQ(cbn_runs, 3); /* a binding's commands, split as the buffer splits them, ran now */
    T_EQ(cbn_order[0], 1);
    T_EQ(cbn_order[2], 3);
    Cbuf_Execute();
    Cbuf_Execute();
    T_EQ(cbn_runs, 3); /* and the script's wait was not spent on them: still two frames to go */
    Cbuf_Execute();
    Cbuf_Execute();
    T_EQ(cbn_runs, 4);
    T_EQ(cbn_order[3], 9);
}
