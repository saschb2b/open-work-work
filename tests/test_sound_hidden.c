/* test_sound_hidden.c — a hidden run (vid_hidden 1: tools/oww.py shot, the parity harness, scripted probes) opens no
 * audio device, so an agent's background run never plays on the desktop's speakers (docs/running-the-game.md). The
 * sound paths then behave as on a machine without a device: nothing plays and a receipt-tracked sound is rejected,
 * so the game never waits on a sound that will not end. Links with test_sound.c and test_sound_menu_ambient.c. */
#include "sound/s_local.h"
#include "shared/test.h"

static int hidden_run; /* what Cvar_Integer("vid_hidden") answers */

int Cvar_Integer(cstring_t name, int fallback) { return !strcmp(name, "vid_hidden") ? hidden_run : fallback; }

TEST(sound_hidden, a_hidden_run_opens_no_audio_device_and_rejects_what_it_is_asked_to_play) {
    soundPolicy_t const policy = { .user = 1, .request = 7, .max_total = 1, .max_channel = 1 };
    soundEvent_t event;
    uint32_t const audio = SDL_WasInit(SDL_INIT_AUDIO);
    memset(&s, 0, sizeof(s));
    hidden_run = 1;
    T_ASSERT(!S_Init());
    hidden_run = 0;
    T_ASSERT(!s.initialized);
    T_EQ(s.device, 0);
    T_EQ(SDL_WasInit(SDL_INIT_AUDIO), audio); /* not even SDL's audio subsystem was started */
    S_ClearSoundEvents();
    T_ASSERT(!S_PlaySoundPolicy("stereo.wav", NULL, false, 0, 1, 0, 0, &policy));
    T_ASSERT(S_PollSoundEvent(&event));
    T_EQ(event.request, 7u);
    T_EQ(event.event, (uint32_t)SOUND_REJECTED);
    T_ASSERT(!S_PollSoundEvent(&event));
    S_Shutdown(); /* a no-op, as for a machine without a device */
}
