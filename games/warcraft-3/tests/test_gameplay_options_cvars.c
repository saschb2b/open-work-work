/* test_gameplay_options_cvars.c — the in-game Options dialog's Gameplay and Sound controls are game-authored: the
 * client edits only cvars their owner offered to such UI (CVAR_UI), so each one carries the flag
 * (docs/gameplay-and-sound-options.md#in-game-options). */
#include "common.h"
#include "test.h"
#include "common/options_controls.h"

void test_commands_setup(void);

TEST(commands, gameplay_and_sound_options_cvars_are_offered_to_ui) {
    test_commands_setup();
    Cvar_Init();
    FOR_LOOP(i, OPTC_COUNT) {
        uint32_t const flags = Cvar_Flags(options_controls[i].cvar);
        if ((flags & (CVAR_UI | CVAR_ARCHIVE)) != (CVAR_UI | CVAR_ARCHIVE))
            fprintf(stderr, "%s: flags %#x, not archived and offered to UI\n", options_controls[i].cvar, (unsigned)flags);
        T_ASSERT((flags & (CVAR_UI | CVAR_ARCHIVE)) == (CVAR_UI | CVAR_ARCHIVE));
    }
    Cvar_EndConfig();
}
