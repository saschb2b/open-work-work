/* The quiet support link shares the news footer, but never the release destination. */
#include "test_launcher.h"

static void coffee_step(void) {
    ltText_t const *notes = LT_Find("Release Notes"), *coffee = LT_Find("Buy me a coffee");
    if (!notes) return;
    switch (lt.stage) {
    case 0:
        T_ASSERT(!lt.url[0]);
        T_NOT_NULL(coffee);
        if (!coffee) {
            Cmd_ExecuteString("launcher_quit");
            return;
        }
        T_ASSERT(coffee->rect.x > notes->rect.x + notes->rect.w);
        T_ASSERT(LT_Click("Buy me a coffee"));
        lt.stage++;
        break;
    case 1:
        T_STREQ(lt.url, "https://buymeacoffee.com/saschb2b");
        LT_Key(SDLK_LEFT);
        LT_Key(SDLK_RETURN);
        lt.stage++;
        break;
    case 2:
        T_ASSERT(strstr(lt.url, "github.com/saschb2b/open-work-work/releases/"));
        LT_Pad(SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
        LT_Pad(SDL_CONTROLLER_BUTTON_A);
        lt.stage++;
        break;
    case 3:
        T_STREQ(lt.url, "https://buymeacoffee.com/saschb2b");
        T_EQ(lt.starts, 0u);
        Cmd_ExecuteString("launcher_quit");
        lt.stage++;
        break;
    }
}

TEST(launcher, coffee_link_beside_release_notes) {
    PATHSTR dir;
    LT_Begin(coffee_step);
    LT_Install("launcher-coffee", true, dir);
    Cvar_Set("data", dir);
    /* Release Notes shows once update.json was read: this test's own look, not one an earlier test happened to run */
    Cmd_ExecuteString("update_check");
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 4u);
}
