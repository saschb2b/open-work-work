/*
 * test_editor_sound.c - the Sound Editor (games/warcraft-3/editor/ed_sound.c, ed_sound_props.c,
 * docs/editor/sound-editor.md) with test_editor.h's hand, on the generated launch map of each edition: the tree
 * shows the data's sound files by folder and [MusicFiles]' rows of the edition, Use As Sound makes the sound World
 * Editor makes of a file a UI\SoundInfo table lists (the row's flags and EAX setting, which differ per edition), a
 * sound plays through the engine's mixer, [SoundPropsDialog] words the file's format with the edition's string,
 * renames the variable and takes the name to the region that plays it, the saved map's script creates the sound, a
 * delete warns of the region and clears it, Undo puts both back, and Use As Music makes music. The mixer is a
 * stand-in here that keeps what it was asked to play.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_sound.h"

#define TS_TEXTS 8 // texts of the running edition one assertion holds at once
#define TS_HORN "Sound\\Fixture\\Horn.wav"

/* An edition: its fs_expansion, its strings' tag, its map, where the test saves it, the flags and EAX setting its
 * UI\SoundInfo row gives a sound of Horn.wav, the row's label, and the format line of its string. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, saved;
    uint32_t flags;
    cstring_t eax, label, format;
} const ts_editions[] = {
    { "0", 'R', "Maps\\Launch-generated.w3m", "Maps\\Doc\\Sound.w3m", W3S_3D | W3S_STOP, "SpellsEAX", "FixtureHorn",
      "WAV-R: 8.00 kHz, 8 Bit, 1 Kanal-R" },
    { "1", 'X', "Maps\\Launch-generated.w3x", "Maps\\Doc\\Sound.w3x", 0, "HeroAcksEAX", "FixtureHornX",
      "WAV-X: 8.0 kHz, 8 Bit, 1 Kanal-X" },
};

static uint32_t ts_ed, ts_stops;
PATHSTR test_sound_played; /* the stand-in mixer's last file; the launcher's tests read it too */
float test_sound_volume = -1.0f;

/* The mixer's stand-ins: test_commands links no sound library. */
bool S_Init(void) { return true; }
void S_Shutdown(void) {}
void S_PlaySoundFileVolume(cstring_t path, float volume) {
    snprintf(test_sound_played, sizeof(test_sound_played), "%s", path);
    test_sound_volume = volume;
}
void S_PlaySoundFile(cstring_t path) { S_PlaySoundFileVolume(path, 1.0f); }
void S_StopAllSounds(void) { ts_stops++; }

static cstring_t TS_T(cstring_t text) {
    static char out[TS_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, ts_editions[ts_ed].tag, out[next++ % TS_TEXTS], ED_MAX_STRING);
}

static w3sSound_t const *TS_Sound(uint32_t i) {
    w3sFile_t const *w3s = Ed_SoundFile();
    return w3s && i < ARRAY_COUNT(w3s->sounds) ? &w3s->sounds[i] : NULL;
}

static uint32_t TS_Count(void) { return Ed_SoundFile() ? ARRAY_COUNT(Ed_SoundFile()->sounds) : 0; }
static w3rRegion_t *TS_Region(void) { return &((w3rFile_t *)ed.doc.place[LAYER_REGIONS])->regions[0]; }

/* Whether the saved map's script holds a text. */
static bool TS_ScriptHas(cstring_t text) {
    w3MapDoc_t doc;
    char err[160];
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(ts_editions[ts_ed].saved, &size);
    if (!saved || !W3Map_Open(&doc, saved, size, err, sizeof(err))) return free(saved), false;
    w3MapFile_t const *j = W3Map_Find(&doc, "war3map.j");
    bool has = false;
    for (uint32_t i = 0, n = (uint32_t)strlen(text); j && !has && i + n <= ARRAY_COUNT(j->bytes); i++)
        has = !memcmp(j->bytes + i, text, n);
    W3Map_Free(&doc), free(saved);
    return has;
}

static bool TS_Menu(cstring_t menu, cstring_t item, uint32_t first) {
    if (te.stage == first && TE_ClickModule(TS_T(menu))) te.stage++;
    else if (te.stage == first + 1 && TE_Click(TS_T(item))) te.stage++;
    return te.stage == first + 2;
}

static void TS_Step(void) {
    w3sSound_t const *s = TS_Sound(0);
    switch (te.stage) {
    case 0: if (ed.doc.open) TE_Key(SDLK_F5, 0), te.stage++; break;
    case 1:
        if (!TE_Find(TS_T("Klang-Editor-#"))) break;
        T_ASSERT(TE_Find(TS_T("Klangdatei-#")) && TE_Find(TS_T("Variable-#")) && !TE_Find("Sound"));
        if (TE_Click(TS_T("Klänge-#"))) te.stage++;
        break;
    case 2: if (TE_Click(TS_T("Eigene-#"))) te.stage++; break;
    case 3: if (TE_Click("Sound")) te.stage++; break;
    case 4: if (TE_Click("Fixture")) te.stage++; break;
    case 5:
        if (!TE_Find("Horn.wav")) break;
        T_ASSERT(TE_Find("Deep") && !TE_Find("Drum.wav")); /* a folder shut: its file is not listed */
        TE_Click("Horn.wav"), te.stage++;
        break;
    case 6: case 7:
        T_STREQ(edsn.file, TS_HORN);
        TS_Menu("Datei-#", "Als Klang nehmen-#", 6);
        break;
    case 8:
        T_EQ(TS_Count(), 1u);
        if (!s) break;
        T_STREQ(s->name, "gg_snd_Horn");
        T_STREQ(s->path, TS_HORN);
        T_STREQ(s->eax, ts_editions[ts_ed].eax);
        T_EQ(s->flags, ts_editions[ts_ed].flags);
        T_ASSERT(s->fadeIn == W3S_FADE && s->fadeOut == W3S_FADE && s->volume == W3S_UNSET && s->channel == W3S_UNSET);
        T_ASSERT(Ed_Dirty());
        te.stage++;
        break;
    case 9: case 10:
        T_ASSERT(TE_Find("Horn")); /* the list's variable, without gg_snd_ */
        TS_Menu("Bearbeiten-#", "Klang spielen-#", 9);
        break;
    case 11:
        T_STREQ(test_sound_played, TS_HORN);
        free(TS_Region()->sound), TS_Region()->sound = strdup("gg_snd_Horn"); /* the region plays the sound */
        TE_Key(SDLK_RETURN, 0), te.stage++;
        break;
    case 12:
        if (ed.dialog != DLG_MODULE || !TE_Find(TS_T("Klang-Eigenschaften-#"))) break;
        T_ASSERT(TE_Find(ts_editions[ts_ed].format) && TE_Find("0.500") && TE_Find(TS_HORN));
        T_ASSERT(TE_Find(TS_T("Schleife-#")) && TE_Find(TS_T("Spur-#")) && TE_Find(TS_T("Höchst-Abstand-#")));
        T_ASSERT(TE_Grey(TS_T("Höchst-Abstand-#")) == !ts_editions[ts_ed].flags); /* a 3D sound's alone */
        TE_Key(SDLK_a, KMOD_LCTRL), te.stage++;
        break;
    case 13: TE_Type("Tuba"), te.stage++; break;
    case 14: if (TE_Click(TS_T("Schleife-#"))) te.stage++; break;
    case 15: if (TE_Click(TS_T("OK-#"))) te.stage++; break;
    case 16:
        if (ed.dialog != DLG_NONE || !s) break;
        T_STREQ(s->name, "gg_snd_Tuba");
        T_EQ(s->flags, ts_editions[ts_ed].flags | W3S_LOOPING);
        T_STREQ(TS_Region()->sound, "gg_snd_Tuba");
        T_ASSERT(Ed_SaveAs(ts_editions[ts_ed].saved));
        T_ASSERT(TS_ScriptHas("set gg_snd_Tuba = CreateSound( \"Sound\\\\Fixture\\\\Horn.wav\","));
        T_ASSERT(TS_ScriptHas(ts_editions[ts_ed].label) && TS_ScriptHas("call SetSoundDuration( gg_snd_Tuba, 500 )"));
        T_ASSERT(TS_ScriptHas("call RegisterStackedSound( gg_snd_Tuba, true,") && !TS_ScriptHas("gg_snd_Horn"));
        if (TE_Click("Horn.wav")) te.stage++; /* the list's row, drawn after the tree's */
        break;
    case 17:
        T_EQ(edsn.sel, 0);
        TE_Key(SDLK_DELETE, 0), te.stage++;
        break;
    case 18:
        if (ed.dialog != DLG_MODULE) break;
        if (!TE_Find(TS_T(ts_ed ? "Diese Gebiete-# spielen den Klang:" : "Diese Gebiete spielen den Klang-#:"))) break;
        T_ASSERT(TE_Find(TS_Region()->name) && TS_Count() == 1);
        if (TE_Click(TS_T("Ja-#"))) te.stage++;
        break;
    case 19:
        if (ed.dialog != DLG_NONE) break;
        T_EQ(TS_Count(), 0u);
        T_STREQ(TS_Region()->sound, "");
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 20:
        T_ASSERT(s && !strcmp(s->name, "gg_snd_Tuba"));
        T_STREQ(TS_Region()->sound, "gg_snd_Tuba");
        if (TE_Click(TS_T("Musik-#"))) te.stage++;
        break;
    case 21:
        if (!TE_Find("Dirge.mp3")) break;
        T_ASSERT(!TE_Find("March.mp3") == !ts_ed && !TE_Find("Hymn.mp3") == !ts_ed); /* The Frozen Throne's rows */
        TE_Click("Dirge.mp3"), te.stage++;
        break;
    case 22: case 23: TS_Menu("Datei-#", "Als Musik nehmen-#", 22); break;
    case 24:
        T_EQ(TS_Count(), 2u);
        if (TS_Sound(1)) {
            T_STREQ(TS_Sound(1)->name, "gg_snd_Dirge");
            T_STREQ(TS_Sound(1)->path, "Sound\\Music\\Fixture\\Dirge.mp3");
            T_EQ(TS_Sound(1)->flags, W3S_MUSIC);
        }
        te.stage++;
        break;
    case 25: case 26: TS_Menu("Bearbeiten-#", "Wiedergabe anhalten-#", 25); break;
    case 27:
        T_EQ(ts_stops, 1u);
        T_ASSERT(Ed_SaveAs(ts_editions[ts_ed].saved));
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, sound_editor_makes_plays_edits_and_deletes_a_sound) {
    FOR_LOOP(e, sizeof(ts_editions) / sizeof(*ts_editions)) {
        ts_ed = e, ts_stops = 0, test_sound_played[0] = '\0';
        TE_Begin(TS_Step);
        Cvar_Set("fs_expansion", ts_editions[e].expansion);
        TE_Run(ts_editions[e].map);
        T_EQ(te.stage, 28u);
        T_ASSERT(TS_ScriptHas("gg_snd_Dirge = \"Sound\\\\Music\\\\Fixture\\\\Dirge.mp3\""));
        TE_RemoveSaved(ts_editions[e].saved);
    }
    Cvar_Set("fs_expansion", "0");
}

/* What the dialog's format line is read from (w3_jassdata.c): a WAV's fmt chunk, an MP3's first layer III frame past
 * an ID3v2 tag; other bytes are neither. */
TEST(editor, sound_format_reads_wav_and_mp3_headers) {
    uint8_t wav[44 + 8] = "RIFF", mp3[10 + 16 + 64] = { 'I', 'D', '3', 3, 0, 0, 0, 0, 0, 16 };
    w3SoundFormat_t f;
    memcpy(wav + 8, "WAVEfmt ", 8), wav[16] = 16, wav[20] = 1, wav[22] = 2;
    wav[24] = 0x22, wav[25] = 0x56, wav[34] = 16; /* 22050 samples a second, 16 bits, 2 channels */
    memcpy(wav + 36, "data", 4), wav[40] = 8;
    T_ASSERT(W3_SoundFormat(wav, sizeof(wav), &f));
    T_ASSERT(!f.mp3 && f.rate == 22050 && f.bits == 16 && f.channels == 2);
    mp3[26] = 0xFF, mp3[27] = 0xFB, mp3[28] = 0x80, mp3[29] = 0xC0; /* MPEG 1 layer III, 112 kbit/s, 44100 Hz, mono */
    T_ASSERT(W3_SoundFormat(mp3, sizeof(mp3), &f));
    T_ASSERT(f.mp3 && f.rate == 44100 && f.bits == 112 && f.channels == 1 && f.version == 1 && f.layer == 3);
    mp3[27] = 0xF3, mp3[29] = 0; /* MPEG 2: half the rate, 64 kbit/s, stereo */
    T_ASSERT(W3_SoundFormat(mp3, sizeof(mp3), &f));
    T_ASSERT(f.rate == 22050 && f.bits == 64 && f.channels == 2 && f.version == 2);
    T_ASSERT(!W3_SoundFormat((uint8_t const *)"neither a wave nor a frame", 26, &f));
}

/* A new sound's variable (w3_sounds.c): the file's name with every other character than a letter or digit as '_',
 * then two digits while the map has that name; a file no table lists gets World Editor's own parameters. */
TEST(editor, sound_names_and_defaults_follow_world_editor) {
    w3sSound_t have[] = { { .name = (char *)"gg_snd_My_Horn" }, { .name = (char *)"gg_snd_My_Horn01" } }, s;
    w3sFile_t w3s = { .version = 1, .sounds = have, .sounds_count = 2 };
    char name[W3S_NAME];
    W3_SoundName(&w3s, "war3mapImported\\My Horn.wav", name, sizeof(name));
    T_STREQ(name, "gg_snd_My_Horn02");
    T_ASSERT(W3_SoundNameFree(&w3s, "gg_snd_My_Horn", 0) && !W3_SoundNameFree(&w3s, "gg_snd_My_Horn", 1));
    T_ASSERT(W3_NewSound(&w3s, "war3mapImported\\Own.wav", false, NULL, &s));
    T_STREQ(s.name, "gg_snd_Own");
    T_ASSERT(s.flags == W3S_CUSTOM && s.volume == W3S_VOLUME && s.pitch == 1.0f && s.channel == 0);
    T_ASSERT(s.maxDist == W3S_MAX_DIST && s.cutoff == W3S_CUTOFF && s.priority == W3S_PRIORITY && !s.eax[0]);
    W3_ReleaseSound(&s);
}
