/* test_sound_menu_ambient.c — menu.h's PlayAmbient through the client (client/cl_sound.c, #857): a menu screen's loop
 * reaches the mixer unpositioned on the ambient bus while the menu owns presentation, and leaves it the first frame a
 * world loads or a movie plays. Links with test_sound.c, whose FS_ReadFile serves "stereo.wav". */
#include "client/client.h"
#include "sound/s_local.h"
#include "shared/test.h"

struct client_static cls;
struct client_state cl;
static bool mat_movie;
float test_ambient_user_gain = 1.0f;

bool CL_MovieActive(void) { return mat_movie; }
cstring_t Cvar_String(cstring_t name, cstring_t fallback) { (void)name; return fallback; }
float Cvar_Value(cstring_t name, float fallback) {
    return !strcmp(name, "s_ambientvolume") ? test_ambient_user_gain : fallback;
}

/* The mixer's looping channel of the menu's sound, NULL without one. */
static typeof(s.channels[0]) const *mat_loop(void) {
    FOR_LOOP(ch, S_MAX_CHANNELS)
        if (s.channels[ch].active && s.channels[ch].looping) return &s.channels[ch];
    return NULL;
}

TEST(sound_menu_ambient, loops_on_the_ambient_bus_while_the_menu_shows_and_stops_for_a_world_or_a_movie) {
    memset(&s, 0, sizeof(s));
    s.initialized = true;
    s.mix = S_MIX_DEFAULT;
    s.gain = 1;
    cls.state = ca_disconnected;
    cl.playerstate.client_ui_state = CLIENT_UI_GAME;
    mat_movie = false;
    CL_MenuAmbient("stereo.wav", 0.5f);
    CL_SoundFrame();
    T_ASSERT(mat_loop() != NULL);
    T_EQ(mat_loop()->bus, S_BUS_AMBIENT);
    T_ASSERT(!mat_loop()->is_positional);
    T_ASSERT(mat_loop()->master_vol == 0.5f);
    CL_SoundFrame();
    T_ASSERT(mat_loop() != NULL); /* kept frame after frame */
    mat_movie = true;
    CL_SoundFrame();
    T_ASSERT(mat_loop() == NULL); /* a movie silences it as it suspends the music */
    mat_movie = false;
    CL_SoundFrame();
    T_ASSERT(mat_loop() != NULL);
    cls.state = ca_connected;
    cl.playerstate.client_ui_state = CLIENT_UI_LOADING;
    CL_SoundFrame();
    T_ASSERT(mat_loop() == NULL); /* a load owns presentation: the menu's loop is gone */
    cls.state = ca_disconnected;
    cl.playerstate.client_ui_state = CLIENT_UI_GAME;
    CL_MenuAmbient(NULL, 0);
    CL_SoundFrame();
    T_ASSERT(mat_loop() == NULL);
    FOR_LOOP(i, ARRAY_COUNT(s.known_sfx)) free(s.known_sfx[i].cache);
    free(s.known_sfx);
    memset(&s, 0, sizeof(s));
}
