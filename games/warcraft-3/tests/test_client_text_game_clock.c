/* test_client_text_game_clock.c — a frame bound to UI_STAT_GAME_CLOCK_TEXT shows the seconds the game put in
 * UI_PLAYERSTAT_GAME_CLOCK as h:mm:ss, hours shown at zero and never wrapped (the elapsed-game timer, issue #564). */
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"

void test_client_stubs_init(void);

static struct {
    uint32_t seconds;
    cstring_t text;
} const gct_rows[] = {
    { 0, "0:00:00" },
    { 59, "0:00:59" },
    { 3725, "1:02:05" },
    { 36000, "10:00:00" },
    { 100000, "27:46:40" }, /* past what a 16-bit stat held */
};

TEST(client_layout, game_clock_text_is_h_mm_ss) {
    uiFrame_t const frame = { .stat = UI_STAT_GAME_CLOCK_TEXT };
    test_client_stubs_init();
    FOR_LOOP(i, sizeof(gct_rows) / sizeof(*gct_rows)) {
        cl.playerstate.stats[UI_PLAYERSTAT_GAME_CLOCK] = gct_rows[i].seconds;
        T_STREQ(SCR_GetStringValue(&frame), gct_rows[i].text);
    }
    cl.playerstate.stats[UI_PLAYERSTAT_GAME_CLOCK] = 0;
}
