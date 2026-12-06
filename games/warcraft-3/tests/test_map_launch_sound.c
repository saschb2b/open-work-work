/*
 * test_map_launch_sound.c - a map with an imported file and a sound made of it, launched through SV_Map
 * (docs/editor/import-manager.md, docs/editor/sound-editor.md). Launch-sound is Launch-generated's map with a WAV
 * imported as the Import Manager imports it (war3mapImported\Horn.wav, listed in war3map.imp), its sound made as the
 * Sound Editor's Use As Sound makes it and given to the region as its ambient sound (maptool -imports), then saved
 * with the script the editor's save writes (maptool -jassgen -save). The fixture data holds no Horn.wav, so the
 * game finds the file in the map alone.
 */
#include "client/client.h"
#include "server/server.h"
#include "shared/test.h"

bool G_TestLaunchedPlayer(uint32_t number, uint32_t *controller, bool *melee_ai);
bool G_TestProbeMapScript(cstring_t src);

/* The imported file as the game reads it (500 ms: tools/wc3fixturegen.py's 4000 samples at 8 kHz), the sound
 * InitSounds made of it with the length World Editor writes into the script, and the sound started. */
static char const sound_probe[] =
    "function TestProbe takes nothing returns nothing\n"
    "    call BJassAssert(GetSoundFileDuration(\"war3mapImported\\\\Horn.wav\") == 500, \"the game reads the imported file\")\n"
    "    call BJassAssert(gg_snd_Horn != null, \"InitSounds made the sound\")\n"
    "    call BJassAssert(GetSoundDuration(gg_snd_Horn) == 500, \"the script holds the file's length\")\n"
    "    call BJassAssert(gg_rct_Region_000 != null, \"CreateRegions made the region the sound plays in\")\n"
    "    call StartSound(gg_snd_Horn)\n"
    "endfunction\n";

static void expect_sound_map_plays(cstring_t map) {
    uint32_t controller = ~0u;
    bool ai = true;

    T_ASSERT(!svs.lobby.active);
    Cvar_Set("wc3_load_units_from_map_data", "0");
    SV_Map(map);
    T_EQ(sv.state, ss_game);
    T_ASSERT(G_TestLaunchedPlayer(0, &controller, &ai)); /* config() and main() ran without a script error */
    T_ASSERT(G_TestProbeMapScript(sound_probe));
    T_ASSERT(!G_TestProbeMapScript("function TestProbe takes nothing returns nothing\n"
                                   "    call BJassAssert(GetSoundFileDuration(\"war3mapImported\\\\None.wav\") == 500, "
                                   "\"the probe fails for a file the map lacks\")\n"
                                   "endfunction\n"));
}

TEST(process_map_launch, sound_roc_map_holds_the_imported_file_and_its_sound) {
    expect_sound_map_plays("Maps/Launch-sound.w3m");
}

TEST(process_map_launch, sound_tft_map_holds_the_imported_file_and_its_sound) {
    expect_sound_map_plays("Maps/Launch-sound.w3x");
}
