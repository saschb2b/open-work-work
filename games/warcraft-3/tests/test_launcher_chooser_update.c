/*
 * test_launcher_chooser_update.c - an update is in reach from the install chooser (client/cl_setup.c,
 * docs/first-run-setup.md#the-chooser). Without a Warcraft III folder the chooser cannot be left, and it used to take
 * every input while the page's update banner lay dimmed under it: a release that fixes the data import could not be
 * installed before a folder was chosen. The updater's test copy (CL_UpdateTestState) stands where a release build's
 * look leaves it, since this dev build never finds a newer release.
 */
#include "test_launcher.h"

#define LCU_UPS 6 // D-pad presses that reach the chooser's top from its buttons over at most five rows (SETUP_MAX_ROWS)

static PATHSTR lcu_root; /* the install root an Update writes into; without .oww-update its download fails at once */

/* A text of the chooser's: drawn after its title, so in its dialog. The page's own banner lies dimmed under it. */
static bool LCU_InChooser(cstring_t part) {
    ltText_t const *title = LT_Find("Find Warcraft III");
    if (!title) title = LT_Find("Select Warcraft III");
    for (ltText_t const *t = title ? title + 1 : NULL; t && t < lt.texts + lt.num_texts; t++)
        if (strstr(t->text, part)) return true;
    return false;
}

static bool LCU_Downloading(void) {
    updateStatus_t st;
    CL_UpdateStatus(&st);
    return st.state == UPDATE_DOWNLOADING;
}

/* The first start's chooser, once the start's own look is over (an Update needs the updater idle): 0.3.0 is out. */
static bool LCU_Offer(updateState_t state) {
    updateStatus_t st;
    CL_UpdateStatus(&st);
    if (!LT_Chooser() || st.looking) return false;
    CL_UpdateTestState(state, "0.3.0", lcu_root);
    return true;
}

static void LCU_Begin(ltStep_t step) {
    LT_Begin(step);
    snprintf(lcu_root, sizeof(lcu_root), "%s", Test_TempPath("launcher-chooser-update-root"));
    lt.wait = LCU_Downloading;
}

/* Mouse: the chooser shows the offer and its Update; the click downloads, and a failed download keeps Try Again
 * there too. */
static void LCU_StepMouse(void) {
    if (lt.stage == 0 && LCU_Offer(UPDATE_AVAILABLE)) lt.stage++;
    else if (lt.stage == 1 && LCU_InChooser("Open Work Work 0.3.0 is available") && LCU_InChooser("Update"))
        LT_Click("Update"), lt.stage++;
    else if (lt.stage == 2 && LCU_InChooser("Update failed") && LCU_InChooser("Try Again"))
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT }), lt.stage++;
}

TEST(launcher, chooser_offers_the_update_before_any_folder) {
    LCU_Begin(LCU_StepMouse);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 3u);
    CL_UpdateTestState(UPDATE_NONE, "", "");
}

/* Controller: up from wherever the chooser's focus starts reaches the update's button, and A on Restart closes the
 * launcher to start the new version, with no folder chosen. */
static void LCU_StepPad(void) {
    if (lt.stage == 0 && LCU_Offer(UPDATE_READY)) lt.stage++;
    else if (lt.stage == 1 && LCU_InChooser("Open Work Work 0.3.0 is ready") && LCU_InChooser("Restart")) {
        for (int i = 0; i < LCU_UPS; i++) LT_Pad(SDL_CONTROLLER_BUTTON_DPAD_UP);
        LT_Pad(SDL_CONTROLLER_BUTTON_A);
        lt.stage++;
    }
}

TEST(launcher, chooser_restarts_into_the_update_from_the_controller) {
    LCU_Begin(LCU_StepPad);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 2u);
    T_ASSERT(CL_UpdateTestRestart());
    T_STREQ(Cvar_String("data", ""), "");
    CL_UpdateTestState(UPDATE_NONE, "", "");
    T_ASSERT(!CL_UpdateTestRestart());
}

/* F5 in the chooser searches again and looks for an update too. This dev build's look finds nothing newer than
 * itself, so the offer the test put there goes, which shows that the look ran. */
static void LCU_StepF5(void) {
    updateStatus_t st;
    CL_UpdateStatus(&st);
    if (lt.stage == 0 && LCU_Offer(UPDATE_AVAILABLE)) lt.stage++;
    else if (lt.stage == 1 && LCU_InChooser("Open Work Work 0.3.0 is available")) LT_Key(SDLK_F5), lt.stage++;
    else if (lt.stage == 2 && !st.looking && !LCU_InChooser("is available") &&
             (LCU_InChooser("Search finished.") || LCU_InChooser("Still nothing found")))
        SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT }), lt.stage++;
}

TEST(launcher, chooser_f5_searches_and_looks_for_an_update) {
    LCU_Begin(LCU_StepF5);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 3u);
    CL_UpdateTestState(UPDATE_NONE, "", "");
}
