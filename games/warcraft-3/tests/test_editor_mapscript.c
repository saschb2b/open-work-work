/*
 * test_editor_mapscript.c - the map script the editor writes from the map's own files
 * (games/warcraft-3/editor/ed_mapscript.c, games/warcraft-3/common/w3_jassgen*.c and w3_triggers.c,
 * docs/editor/map-script.md) with test_editor.h's hand. The fixture data (resources-src/EditorData) gives each edition
 * a UI\TriggerData.txt of its own: Reign of Chaos's default trigger calls MeleeStartingAI and TestVictory, which the
 * script calls by its _ScriptName MeleeInitVictoryDefeat; The Frozen Throne's calls TestVictory, DoNothing and
 * MeleeStartingAI. Its name and comment are the edition's strings (Nahkampf-Initialisierung-R, -X). Maps\Launch-
 * generated.w3m and .w3x are New Map's map with a Footman, a region and a camera and the script maptool -jassgen
 * -save made for it (games/warcraft-3/game.mk), which test_map_launch_generated.c plays.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_units.h"
#include "games/warcraft-3/editor/ed_mapscript.h"
#include "games/warcraft-3/editor/ed_region.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define TM_TEXTS 4      // edition texts TM_T keeps at once: a step names at most this many
#define TM_WAV_RATE 3000 // bytes per second of the fixture WAV: 4601 bytes of samples play 1533.67 ms, written 1534
#define TM_WAV_DATA 4601 // bytes of samples in it
#define TM_WAV_HEAD 44  // bytes before them: RIFF, WAVE, a 16-byte fmt chunk and the data chunk's head

/* The edition a test runs in: its fs_expansion, the letter its strings end in, a new map's extension, the fixture map
 * with a generated script and where the test saves it, war3map.wtg's version. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t ext, generated, saved;
    uint32_t wtg;
} const tm_editions[] = {
    { "0", 'R', "w3m", "Maps\\Launch-generated.w3m", "Maps\\Doc\\MapScript.w3m", WTG_ROC },
    { "1", 'X', "w3x", "Maps\\Launch-generated.w3x", "Maps\\Doc\\MapScript.w3x", WTG_TFT },
};

static uint32_t tm_ed; /* the edition of the running test */

/* A fixture text of the running edition: text with each # the edition's letter. */
static cstring_t TM_T(cstring_t text) {
    static char out[TM_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    char *s = out[next++ % TM_TEXTS], *at = s;
    snprintf(s, ED_MAX_STRING, "%s", text);
    while ((at = strchr(at, '#'))) *at = tm_editions[tm_ed].tag;
    return s;
}

/* A new map's game path: WESTRING_UNTITLED and the edition's extension. */
static cstring_t TM_NewPath(void) {
    static char path[MAX_PATHLEN];
    snprintf(path, sizeof(path), "Maps\\Unbezeichnet-%c.%s", tm_editions[tm_ed].tag, tm_editions[tm_ed].ext);
    return path;
}

/* Choose the Unit palette's object of id and its owner menu's entry, as clicks in the palette do. */
static bool TM_Choose(cstring_t id, uint32_t owner) {
    edu.object = -1, edu.owner = owner;
    FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) if (o->b.value == FS_SLKKey(id)) edu.object = (int32_t)(o - edu.objects);
    return edu.object >= 0;
}

/* The open map's war3map.j as a string the caller frees; NULL without one. */
static char *TM_Script(w3MapDoc_t *map) {
    w3MapFile_t const *j = W3Map_Find(map, "war3map.j");
    blobFile_t const *b = j ? j->data : NULL;
    uint8_t const *bytes = b ? b->bytes : j ? j->bytes : NULL;
    uint32_t const n = b ? ARRAY_COUNT(b->bytes) : j ? ARRAY_COUNT(j->bytes) : 0;
    char *s = bytes ? malloc(n + 1) : NULL;
    if (s) memcpy(s, bytes, n), s[n] = '\0';
    return s;
}

/* A saved map's war3map.j, the caller's to free. */
static char *TM_SavedScript(cstring_t path) {
    w3MapDoc_t map;
    uint32_t size = 0;
    char err[160] = "", *s = NULL;
    uint8_t *saved = TE_ReadSaved(path, &size);
    T_ASSERT(saved != NULL);
    if (saved && W3Map_Open(&map, saved, size, err, sizeof(err))) s = TM_Script(&map), W3Map_Free(&map);
    return free(saved), s;
}

/* a before b in s, both there */
static bool TM_Before(char const *s, cstring_t a, cstring_t b) {
    char const *pa = strstr(s, a), *pb = strstr(s, b);
    return pa && pb && pa < pb;
}

/* ---- the generator on its own: sounds, regions, cameras ---- */

static char const tm_sounds_slk[] = "ID;PWXL;N;E\nB;X3;Y2;D0\nC;Y1;X1;K\"SoundName\"\nC;Y1;X2;K\"FileNames\"\n"
                                    "C;Y1;X3;K\"DirectoryBase\"\nC;Y2;X1;K\"TestWindLoop\"\n"
                                    "C;Y2;X2;K\"Other.wav,Wind.wav\"\nC;Y2;X3;K\"Sound\\Ambient\\Test\\\"\nE\n";

/* The data's files a sound asks for: one UI\SoundInfo table and the WAV its row lists; nothing else. */
static int TM_Read(cstring_t name, void **buf) {
    if (!strcmp(name, "UI\\SoundInfo\\AmbienceSounds.slk")) {
        *buf = malloc(sizeof(tm_sounds_slk));
        return memcpy(*buf, tm_sounds_slk, sizeof(tm_sounds_slk)), (int)sizeof(tm_sounds_slk) - 1;
    }
    if (strcmp(name, "Sound\\Ambient\\Test\\Wind.wav")) return -1;
    uint8_t *wav = calloc(1, TM_WAV_HEAD + TM_WAV_DATA);
    uint32_t const fmt = 16, rate = TM_WAV_RATE, data = TM_WAV_DATA;
    memcpy(wav, "RIFF", 4), memcpy(wav + 8, "WAVEfmt ", 8), memcpy(wav + 16, &fmt, 4), memcpy(wav + 28, &rate, 4);
    memcpy(wav + 36, "data", 4), memcpy(wav + 40, &data, 4);
    return *buf = wav, TM_WAV_HEAD + TM_WAV_DATA;
}

static void TM_Release(void *buf) { free(buf); }

/* Sounds, regions and cameras in World Editor's text form: a sound whose file a UI\SoundInfo table lists takes the
 * row's label and the file's length to the nearest millisecond, and only the parameters the map sets itself; one
 * whose file is not found (logged) gets no length and all of channel, volume and pitch; music is its path. A region
 * is its rectangle to one decimal, halves rounded away from zero, then its weather and its sound at its middle over
 * its width and height. A camera is its seven fields and its target. Their globals are declared by name. */
TEST(editor, mapscript_writes_sounds_regions_and_cameras_as_world_editor) {
    static float const unset = 4294967296.0f; /* war3map.w3s: the label's value, no call */
    w3sSound_t sounds[] = {
        { .name = (char *)"gg_snd_Wind", .path = (char *)"Sound\\Ambient\\Test\\Wind.wav", .eax = (char *)"DefaultEAXON",
          .flags = 3, .fadeIn = 10, .fadeOut = 12, .volume = -1, .pitch = unset, .channel = -1, .minDist = 600,
          .maxDist = 10000, .cutoff = 3000, .coneIn = unset, .coneDir = { unset, 0, 0 } },
        { .name = (char *)"gg_snd_Own", .path = (char *)"war3mapImported\\Own.wav", .eax = (char *)"", .fadeIn = 10,
          .fadeOut = 10, .volume = 127, .pitch = 1.0f, .channel = 0 },
        { .name = (char *)"gg_snd_Theme", .path = (char *)"Sound\\Music\\mp3Music\\Theme.mp3", .flags = 8 },
    };
    w3rRegion_t regions[] = {
        { .rect = { -256, -128, 256.25f, 128 }, .name = (char *)"Rain Field", .weather = MAKEFOURCC('R', 'A', 'h', 'r'),
          .sound = (char *)"gg_snd_Wind" },
        { .rect = { 0, 0, 64, 64 }, .name = (char *)"Plain", .index = 1 },
    };
    w3cCamera_t cameras[] = { { .target = { 100, 200 }, .rotation = 90, .aoa = 304, .distance = 1650, .fov = 70,
                                .farz = 5000, .name = (char *)"Cam 1" } };
    w3sFile_t w3s = { .version = 1, .sounds = sounds };
    w3rFile_t w3r = { .version = 5, .regions = regions };
    w3cFile_t w3c = { .cameras = cameras };
    w3iFile_t w3i = { .format = 18 };
    w3JassData_t data = { .read = TM_Read, .release = TM_Release };
    w3Text_t t = { 0 };
    ARRAY_COUNT(w3s.sounds) = 3, ARRAY_COUNT(w3r.regions) = 2, ARRAY_COUNT(w3c.cameras) = 1;
    w3JassIn_t const in = { .w3i = &w3i, .w3r = &w3r, .w3c = &w3c, .w3s = &w3s, .data = &data };

    W3_JassPart(&in, JG_SOUNDS, "\n", &t);
    T_ASSERT(t.text && strstr(t.text, "function InitSounds takes nothing returns nothing\n"));
    if (t.text) {
        T_ASSERT(strstr(t.text, "    set gg_snd_Wind = CreateSound( \"Sound\\\\Ambient\\\\Test\\\\Wind.wav\", true, true, false, "
                                "10, 12, \"DefaultEAXON\" )\n"
                                "    call SetSoundParamsFromLabel( gg_snd_Wind, \"TestWindLoop\" )\n"
                                "    call SetSoundDuration( gg_snd_Wind, 1534 )\n"
                                "    call SetSoundDistances( gg_snd_Wind, 600.0, 10000.0 )\n"
                                "    call SetSoundDistanceCutoff( gg_snd_Wind, 3000.0 )\n"));
        T_ASSERT(!strstr(t.text, "SetSoundChannel( gg_snd_Wind") && !strstr(t.text, "SetSoundConeAngles"));
        T_ASSERT(strstr(t.text, "    set gg_snd_Own = CreateSound( \"war3mapImported\\\\Own.wav\", false, false, false, 10, 10, "
                                "\"\" )\n"
                                "    call SetSoundChannel( gg_snd_Own, 0 )\n"
                                "    call SetSoundVolume( gg_snd_Own, 127 )\n"
                                "    call SetSoundPitch( gg_snd_Own, 1.0 )\n"));
        T_ASSERT(!strstr(t.text, "SetSoundDuration( gg_snd_Own"));
        T_ASSERT(strstr(t.text, "    set gg_snd_Theme = \"Sound\\\\Music\\\\mp3Music\\\\Theme.mp3\"\n"));
    }
    W3_TextFree(&t);

    W3_JassPart(&in, JG_REGIONS, "\r\n", &t);
    T_ASSERT(t.text != NULL);
    if (t.text) {
        T_ASSERT(strstr(t.text, "function CreateRegions takes nothing returns nothing\r\n    local weathereffect we\r\n\r\n"
                                "    set gg_rct_Rain_Field = Rect( -256.0, -128.0, 256.3, 128.0 )\r\n"
                                "    set we = AddWeatherEffect( gg_rct_Rain_Field, 'RAhr' )\r\n"
                                "    call EnableWeatherEffect( we, true )\r\n"
                                "    call SetSoundPosition( gg_snd_Wind, 0.1, 0.0, 0.0 )\r\n"
                                "    call RegisterStackedSound( gg_snd_Wind, true, 512.3, 256.0 )\r\n"
                                "    set gg_rct_Plain = Rect( 0.0, 0.0, 64.0, 64.0 )\r\nendfunction\r\n"));
        T_ASSERT(!strstr(t.text, "gg_rct_Plain, '"));
    }
    W3_TextFree(&t);

    W3_JassPart(&in, JG_CAMERAS, "\n", &t);
    T_ASSERT(t.text != NULL);
    if (t.text)
        T_ASSERT(strstr(t.text, "function CreateCameras takes nothing returns nothing\n\n"
                                "    set gg_cam_Cam_1 = CreateCameraSetup(  )\n"
                                "    call CameraSetupSetField( gg_cam_Cam_1, CAMERA_FIELD_ZOFFSET, 0.0, 0.0 )\n"
                                "    call CameraSetupSetField( gg_cam_Cam_1, CAMERA_FIELD_ROTATION, 90.0, 0.0 )\n"
                                "    call CameraSetupSetField( gg_cam_Cam_1, CAMERA_FIELD_ANGLE_OF_ATTACK, 304.0, 0.0 )\n"
                                "    call CameraSetupSetField( gg_cam_Cam_1, CAMERA_FIELD_TARGET_DISTANCE, 1650.0, 0.0 )\n"
                                "    call CameraSetupSetField( gg_cam_Cam_1, CAMERA_FIELD_ROLL, 0.0, 0.0 )\n"
                                "    call CameraSetupSetField( gg_cam_Cam_1, CAMERA_FIELD_FIELD_OF_VIEW, 70.0, 0.0 )\n"
                                "    call CameraSetupSetField( gg_cam_Cam_1, CAMERA_FIELD_FARZ, 5000.0, 0.0 )\n"
                                "    call CameraSetupSetDestPosition( gg_cam_Cam_1, 100.0, 200.0, 0.0 )\n\nendfunction\n"));
    W3_TextFree(&t);

    W3_JassPart(&in, JG_GLOBALS, "\n", &t);
    T_ASSERT(t.text != NULL);
    if (t.text) {
        T_ASSERT(strstr(t.text, "    // Generated\n    rect                    gg_rct_Rain_Field          = null\n") == t.text);
        T_ASSERT(strstr(t.text, "    camerasetup             gg_cam_Cam_1               = null\n"));
        T_ASSERT(strstr(t.text, "    sound                   gg_snd_Wind                = null\n"));
        T_ASSERT(strstr(t.text, "    string                  gg_snd_Theme\n")); /* music: a path, set in InitSounds */
    }
    W3_TextFree(&t);

    w3r.regions = NULL, ARRAY_COUNT(w3r.regions) = 0; /* a map without regions has no section, and main no call */
    W3_JassPart(&in, JG_REGIONS, "\n", &t);
    T_EQ(t.len, 0u);
    W3_TextFree(&t), W3_FreeJassData(&data);
}

/* A sound file's length as World Editor writes it: a WAV's samples over its byte rate, an MP3's bits from its first
 * frame on over that frame's bit rate (past an ID3v2 tag), each to the nearest millisecond; 0 for other bytes. */
TEST(editor, mapscript_measures_wav_and_mp3_lengths) {
    uint8_t mp3[10 + 16 + 1400] = { 'I', 'D', '3', 3, 0, 0, 0, 0, 0, 16 }; /* a tag of 16 bytes after its head */
    void *wav = NULL;
    int const size = TM_Read("Sound\\Ambient\\Test\\Wind.wav", &wav);
    T_EQ(W3_SoundLength(wav, (uint32_t)size), 1534u);
    free(wav);
    mp3[26] = 0xFF, mp3[27] = 0xFB, mp3[28] = 0x80; /* MPEG 1 layer III, 112 kbit/s, 44100 Hz */
    T_EQ(W3_SoundLength(mp3, sizeof(mp3)), 100u); /* 1400 bytes are 11200 bits */
    T_EQ(W3_SoundLength((uint8_t const *)"neither a wave nor a frame", 26), 0u);
}

/* ---- war3map.wtg and war3map.wct ---- */

static char const tm_trigdata[] = "[TriggerEvents]\nMapInitializationEvent=0,nothing\nTimerEvent=0,real\n"
                                  "[TriggerConditions]\nIsTrue=0,nothing\n"
                                  "[TriggerActions]\nFirst=0,nothing\nSecond=0,nothing\n_Second_ScriptName=SecondBJ\n"
                                  "Tell=0,force,StringExt\n"
                                  "[DefaultTriggerCategories]\nNumCategories=1\nCategory01=KEY_CATEGORY\n"
                                  "[DefaultTriggers]\nNumTriggers=1\nTrigger01Name=KEY_NAME\n"
                                  "Trigger01Comment=KEY_COMMENT\nTrigger01Category=1\nTrigger01Events=1\n"
                                  "Trigger01Event01=MapInitializationEvent\nTrigger01Conditions=0\n"
                                  "Trigger01Actions=2\nTrigger01Action01=Second\nTrigger01Action02=First\n";

static cstring_t TM_Text(void *ctx, cstring_t key) {
    static char text[64];
    return snprintf(text, sizeof(text), "%s of %s", key, (cstring_t)ctx), text;
}

/* The triggers written and read back; false with the reader's reason in err. */
static bool TM_RoundTrip(w3Triggers_t const *t, stbIniCache_t const *data, w3Triggers_t *back, char *err, size_t size) {
    w3Bytes_t wtg = { 0 }, wct = { 0 };
    T_ASSERT(W3_WriteTriggers(t, &wtg, &wct));
    bool const ok = W3_ReadTriggers(wtg, wct, data, back, err, size);
    return free(wtg.bytes), free(wct.bytes), ok;
}

/* The default triggers of UI\TriggerData.txt in each edition's file version, written and read back the same; and
 * what the files hold besides: a function the data does not list is refused with its reason, a condition and a
 * function with parameters read and write but have no script form yet, a disabled, initially-off or custom-text
 * trigger reads, writes and has one (w3_jassgen_trig.c). */
TEST(editor, mapscript_reads_and_writes_the_default_triggers) {
    char *text = strdup(tm_trigdata), err[160];
    stbIniCache_t data = { 0 };
    T_ASSERT(text && Stb_IniCacheLoadBuffer(&data, text));
    FOR_LOOP(tft, 2) {
        w3Triggers_t t, back;
        T_ASSERT(W3_DefaultTriggers(&data, TM_Text, (void *)"test", tft, &t));
        T_ASSERT(t.version == (tft ? WTG_TFT : WTG_ROC) && ARRAY_COUNT(t.categories) == 1 && ARRAY_COUNT(t.triggers) == 1);
        T_STREQ(t.categories[0].name, "KEY_CATEGORY of test");
        T_STREQ(t.triggers[0].name, "KEY_NAME of test");
        T_STREQ(t.triggers[0].desc, "KEY_COMMENT of test");
        T_ASSERT(!tft == !t.note); /* The Frozen Throne's war3map.wct holds a comment over the custom script code */
        T_ASSERT(ARRAY_COUNT(t.triggers[0].funcs) == 3 && W3_TriggerRunsAtInit(&t.triggers[0]));
        T_STREQ(W3_TriggerScriptName(&data, t.triggers[0].funcs[1].name), "SecondBJ");
        T_STREQ(W3_TriggerScriptName(&data, t.triggers[0].funcs[2].name), "First");
        err[0] = '\0';
        T_ASSERT(TM_RoundTrip(&t, &data, &back, err, sizeof(err)));
        T_STREQ(err, "");
        T_ASSERT(back.version == t.version && ARRAY_COUNT(back.triggers) == 1 && ARRAY_COUNT(back.triggers[0].funcs) == 3);
        T_STREQ(back.triggers[0].name, t.triggers[0].name);
        T_STREQ(back.triggers[0].funcs[1].name, "Second");
        T_ASSERT(back.triggers[0].funcs[0].kind == WTG_EVENT && back.triggers[0].funcs[2].kind == WTG_ACTION);
        W3_FreeTriggers(&back);

        /* a function the data does not list is refused by the reader with its reason; a condition and a function
         * with parameters read, write, and now fit the GUI script generator; an unset parameter is refused */
        wtgParam_t held[2] = { { .type = WTG_STRING, .value = (char *)"all" }, { .type = WTG_STRING, .value = (char *)"text" } };
        wtgParam_t unset[2] = { { .type = WTG_UNSET, .value = (char *)"" }, { .type = WTG_STRING, .value = (char *)"text" } };
        wtgFunc_t *f = &t.triggers[0].funcs[2];
        char *const name = f->name;
        f->name = (char *)"Unlisted";
        T_ASSERT(!TM_RoundTrip(&t, &data, &back, err, sizeof(err)) && strstr(err, "is not in UI\\TriggerData.txt"));
        f->name = (char *)"IsTrue", f->kind = WTG_CONDITION;
        T_ASSERT(TM_RoundTrip(&t, &data, &back, err, sizeof(err)) && back.triggers[0].funcs[2].kind == WTG_CONDITION);
        T_ASSERT(W3_JassTriggersFit(&back, &data, err, sizeof(err)));
        W3_FreeTriggers(&back);
        f->name = (char *)"Tell", f->kind = WTG_ACTION, f->params = held, ARRAY_COUNT(f->params) = 2;
        T_ASSERT(TM_RoundTrip(&t, &data, &back, err, sizeof(err)) && ARRAY_COUNT(back.triggers[0].funcs[2].params) == 2);
        T_STREQ(back.triggers[0].funcs[2].params[1].value, "text");
        T_ASSERT(W3_JassTriggersFit(&back, &data, err, sizeof(err)));
        W3_FreeTriggers(&back);
        f->params = unset;
        T_ASSERT(TM_RoundTrip(&t, &data, &back, err, sizeof(err)));
        T_ASSERT(!W3_JassTriggersFit(&back, &data, err, sizeof(err)) && strstr(err, "unset parameter"));
        W3_FreeTriggers(&back);
        f->name = name, f->params = NULL, ARRAY_COUNT(f->params) = 0;
        /* a disabled, an initially-off and a custom-text trigger read and write, and the generator writes them */
        static struct { size_t at; uint32_t value; } const flags[] = {
            { offsetof(wtgTrigger_t, enabled), 0 },
            { offsetof(wtgTrigger_t, off), 1 },
            { offsetof(wtgTrigger_t, custom), 1 },
        };
        FOR_LOOP(k, sizeof(flags) / sizeof(*flags)) {
            uint32_t *flag = (uint32_t *)((char *)&t.triggers[0] + flags[k].at), old = *flag;
            *flag = flags[k].value;
            T_ASSERT(TM_RoundTrip(&t, &data, &back, err, sizeof(err)));
            T_EQ(*(uint32_t *)((char *)&back.triggers[0] + flags[k].at), flags[k].value);
            T_ASSERT(W3_JassTriggersFit(&back, &data, err, sizeof(err)));
            W3_FreeTriggers(&back);
            *flag = old;
        }
        T_ASSERT(TM_RoundTrip(&t, &data, &back, err, sizeof(err))); /* put back, it reads again */
        W3_FreeTriggers(&back), W3_FreeTriggers(&t);
    }
    w3Triggers_t none;
    stbIniCache_t empty = { 0 };
    char *nothing = strdup("[TriggerActions]\n");
    T_ASSERT(nothing && Stb_IniCacheLoadBuffer(&empty, nothing));
    T_ASSERT(!W3_DefaultTriggers(&empty, TM_Text, (void *)"test", false, &none)); /* logged: the data has none */
    Stb_IniCacheFree(&empty), free(nothing), Stb_IniCacheFree(&data), free(text);
}

/* ---- the rewrite's rule for main ---- */

/* main calls InitGlobals and InitCustomTriggers for every map; a script that lacks one of the two functions is not
 * World Editor's, and its main is left as it is rather than given a call of a function the script does not hold. */
TEST(editor, mapscript_leaves_a_main_whose_script_lacks_world_editors_functions) {
    static char const script[] = "globals\n    // Generated\nendglobals\n\n"
                                 "function InitGlobals takes nothing returns nothing\nendfunction\n\n"
                                 "function main takes nothing returns nothing\n"
                                 "    call SetCameraBounds( 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 )\n"
                                 "    call InitBlizzard(  )\nendfunction\n\n"
                                 "function config takes nothing returns nothing\nendfunction\n";
    w3iFile_t w = { .format = 18 };
    w3eFile_t e = { .width = 33, .height = 33 };
    w3JassIn_t const in = { .w3i = &w, .w3e = &e };
    w3Text_t out = { 0 };
    w3JassResult_t const r = W3_JassRewrite(&in, script, (uint32_t)strlen(script), &out);
    T_ASSERT(r.foreign & 1u << JG_MAIN && !r.changed);
    T_ASSERT(out.len == strlen(script) && !memcmp(out.text, script, out.len));
    W3_TextFree(&out);
}

/* ---- New Map, placed objects, save ---- */

static uint32_t tm_strokes;

/* File > New Map in each edition, then what a map maker places: a Footman, a hero and a building of player 1, a creep
 * of Neutral Hostile, a gold mine (a unit, not a building, in the fixture's tables) and an item, and a region dragged with the Region palette; Ctrl+S, asking for a
 * name, writes the map with the whole script World Editor would write. Until the save the map has its default
 * triggers and no script. */
static void TM_StepNewMap(void) {
    struct nk_vec2 p;
    float x, y;
    switch (te.stage) {
    case 0: if (!ed.doc.open && ed.dialog == DLG_NONE) TE_Key(SDLK_n, KMOD_LCTRL), te.stage++; break;
    case 1: if (TE_Find(TM_T("Neue Karte erzeugen-#")) && TE_Click(TM_T("OK-#"))) te.stage++; break;
    case 2: {
        if (!ed.doc.open || ed.dialog != DLG_NONE) break;
        uint32_t const hostile = edu.num_owners - 2;
        T_ASSERT(W3Map_Find(&ed.doc.map, "war3map.wtg") && W3Map_Find(&ed.doc.map, "war3map.wct"));
        T_ASSERT(!W3Map_Find(&ed.doc.map, "war3map.j") && Ed_ScriptMissing());
        T_ASSERT(TM_Choose("hfoo", 0) && Ed_UnitPlaceAt(128, -128));
        T_ASSERT(TM_Choose("HXhe", 0) && Ed_UnitPlaceAt(-200, 100));
        T_ASSERT(TM_Choose("hXbl", 0) && Ed_UnitPlaceAt(-512, -512));
        T_ASSERT(TM_Choose("nXcr", hostile) && Ed_UnitPlaceAt(400, 400));
        T_ASSERT(TM_Choose("ngol", hostile + 1) && Ed_UnitPlaceAt(640, -640));
        T_ASSERT(TM_Choose("iXpm", 0) && Ed_UnitPlaceAt(-400, 300));
        T_ASSERT(!W3Map_Find(&ed.doc.map, "war3map.j")); /* the script is the save's */
        TE_Key(SDLK_r, 0), te.stage++;
        break;
    }
    case 3:
        if (!TE_Find(TM_T("Gebiet-Palette-#"))) break;
        if (TE_Icon(TM_T("TestLocation-#"), &x, &y)) TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 4:
        if (!edr.add || !Ed_Project(70, -70, 0, &p)) break;
        tm_strokes = te.strokes;
        TE_Down(p.x, p.y), te.stage++;
        break;
    case 5: if (Ed_Project(180, -180, 0, &p)) TE_Move(p.x, p.y), te.stage++; break;
    case 6: TE_Up(), te.stage++; break;
    case 7: {
        w3rFile_t const *w3r = ed.doc.place[LAYER_REGIONS];
        if (!w3r || ARRAY_COUNT(w3r->regions) != 1) break;
        T_STREQ(w3r->regions[0].name, TM_T("Gebiet-# 000"));
        TE_Key(SDLK_s, KMOD_LCTRL), te.stage++;
        break;
    }
    case 8: if (TE_Find(TM_T("Karte speichern unter-#")) && TE_Click(TM_T("OK-#"))) te.stage++; break;
    case 9: {
        if (!ed.doc.disk[0] || ed.dialog != DLG_NONE) break;
        char *s = TM_Script(&ed.doc.map);
        T_ASSERT(s && !Ed_ScriptMissing() && !Ed_Dirty()); /* the document holds what was written */
        T_ASSERT(!strstr(ed.status, TM_T("Eigener Skript-Code-#"))); /* nothing of anybody's was rewritten */
        free(s), TE_Close(), te.stage++;
        break;
    }
    }
}

TEST(editor, mapscript_new_map_saves_with_world_editors_whole_script) {
    FOR_LOOP(e, 2) {
        char line[160];
        tm_ed = e;
        TE_Begin(TM_StepNewMap);
        Cvar_Set("fs_expansion", tm_editions[e].expansion);
        TE_RemoveSaved(TM_NewPath());
        TE_Run(NULL);
        T_EQ(te.stage, 10u);
        char *s = TM_SavedScript(TM_NewPath());
        T_ASSERT(s != NULL);
        if (!s) continue;
        /* World Editor's layout: the header, the globals, the sections in its order, the players, main, config */
        T_ASSERT(!strncmp(s, "//===========================================================================\r\n// \r\n// ", 84));
        T_ASSERT(strstr(s, "//   Warcraft III map script\r\n//   Generated by the Warcraft III World Editor\r\n//   Date: "));
        T_ASSERT(TM_Before(s, "//*  Global Variables\r\n", "function InitGlobals takes nothing returns nothing\r\n"));
        T_ASSERT(TM_Before(s, "//*  Items\r\n", "//*  Unit Creation\r\n") && TM_Before(s, "//*  Unit Creation\r\n", "//*  Regions\r\n"));
        T_ASSERT(TM_Before(s, "//*  Regions\r\n", "//*  Triggers\r\n") && TM_Before(s, "//*  Triggers\r\n", "//*  Players\r\n"));
        T_ASSERT(TM_Before(s, "//*  Players\r\n", "//*  Main Initialization\r\n"));
        T_ASSERT(TM_Before(s, "//*  Main Initialization\r\n", "//*  Map Configuration\r\n"));
        T_ASSERT(!strstr(s, "//*  Cameras") && !strstr(s, "//*  Sounds") && !strstr(s, "InitSounds"));
        /* the placed objects */
        T_ASSERT(strstr(s, "function CreateUnitsForPlayer0 takes nothing returns nothing\r\n    local player p = Player(0)\r\n"));
        T_ASSERT(strstr(s, "    set u = CreateUnit( p, 'hfoo', 128.0, -128.0, "));
        T_ASSERT(strstr(s, "    set u = CreateUnit( p, 'HXhe', -200.0, 100.0, "));
        T_ASSERT(TM_Before(s, "function CreateBuildingsForPlayer0 takes", "    set u = CreateUnit( p, 'hXbl', "));
        T_ASSERT(TM_Before(s, "function CreateNeutralHostile takes", "    set u = CreateUnit( p, 'nXcr', 400.0, 400.0, "));
        T_ASSERT(strstr(s, "    call SetUnitAcquireRange( u, 200.0 )\r\n")); /* a creep's Camp */
        snprintf(line, sizeof(line), "    call SetResourceAmount( u, %u )\r\n", W3_UNIT_GOLD);
        T_ASSERT(TM_Before(s, "function CreateNeutralPassive takes", line) && strstr(s, "'ngol'"));
        T_ASSERT(TM_Before(s, "function CreateAllItems takes", "    call CreateItem( 'iXpm', -400.0, 300.0 )\r\n"));
        T_ASSERT(!strstr(s, "CreateUnit( p, 'iXpm'"));
        T_ASSERT(strstr(s, TM_T("    set gg_rct_Gebiet_#_000 = Rect( 64.0, -192.0, 192.0, -64.0 )\r\n")));
        T_ASSERT(strstr(s, TM_T("    rect                    gg_rct_Gebiet_#_000        = null\r\n")));
        /* the default trigger of the edition's UI\TriggerData.txt, an action by its script name */
        T_ASSERT(strstr(s, TM_T("// Trigger: Nahkampf-Initialisierung-#\r\n//\r\n// Standard-Nahkampf-Initialisierung-#\r\n")));
        T_ASSERT(strstr(s, e ? "_X_Actions takes nothing returns nothing\r\n    call MeleeInitVictoryDefeat(  )\r\n"
                               "    call DoNothing(  )\r\n    call MeleeStartingAI(  )\r\nendfunction\r\n"
                             : "_R_Actions takes nothing returns nothing\r\n    call MeleeStartingAI(  )\r\n"
                               "    call MeleeInitVictoryDefeat(  )\r\nendfunction\r\n"));
        T_ASSERT(!strstr(s, "TestVictory") && (e || !strstr(s, "DoNothing")));
        T_ASSERT(strstr(s, TM_T("    call ConditionalTriggerExecute( gg_trg_Nahkampf_Initialisierung_# )\r\n")));
        /* main calls what the script holds, in World Editor's order */
        T_ASSERT(strstr(s, "    call CreateRegions(  )\r\n    call CreateAllItems(  )\r\n    call CreateAllUnits(  )\r\n"
                           "    call InitBlizzard(  )\r\n    call InitGlobals(  )\r\n    call InitCustomTriggers(  )\r\n"
                           "    call RunInitializationTriggers(  )\r\n\r\nendfunction\r\n"));
        T_ASSERT(!strstr(s, "call CreateCameras(  )") && !strstr(s, "\n\n")); /* World Editor's line ends */
        free(s);
    }
    Cvar_Set("fs_expansion", "0");
}

/* ---- a map with a script: its parts rewritten at a save ---- */

/* A map whose script World Editor (here maptool, as the editor) wrote, opened and saved under another name: nothing
 * changed, so the script is byte for byte the map's. A creep placed, the next save rewrites the Unit Creation section
 * from war3mapUnits.doo and says so once on the status bar, under World Editor's own notice, naming the part; the
 * save after the next placement rewrites again and says nothing more. */
TEST(editor, mapscript_save_rewrites_the_parts_of_a_changed_map_and_says_so_once) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    FOR_LOOP(e, 2) {
        tm_ed = e;
        Cvar_Set("fs_expansion", tm_editions[e].expansion);
        TE_RemoveSaved(tm_editions[e].saved);
        T_ASSERT(ex.Init(tm_editions[e].generated));
        char *first = TM_Script(&ed.doc.map);
        T_ASSERT(first && strstr(first, "    set u = CreateUnit( p, 'hfoo', 128.0, -128.0, ") && !strstr(first, "nXcr"));
        T_ASSERT(Ed_SaveAs(tm_editions[e].saved));
        char *same = TM_SavedScript(tm_editions[e].saved);
        T_ASSERT(same && first && !strcmp(same, first));
        T_ASSERT(!strstr(ed.status, TM_T("Eigener Skript-Code-#")));
        free(same);

        uint32_t const hostile = edu.num_owners - 2;
        T_ASSERT(TM_Choose("nXcr", hostile) && Ed_UnitPlaceAt(300, 200) && Ed_Save());
        char *one = TM_SavedScript(tm_editions[e].saved);
        T_ASSERT(one && TM_Before(one, "function CreateNeutralHostile takes", "    set u = CreateUnit( p, 'nXcr', 300.0, 200.0, "));
        T_ASSERT(one && strstr(one, "function CreateAllUnits takes nothing returns nothing\r\n"
                                    "    call CreatePlayerBuildings(  )\r\n    call CreateNeutralHostile(  )\r\n"
                                    "    call CreatePlayerUnits(  )\r\nendfunction\r\n"));
        T_ASSERT(strstr(ed.status, TM_T("Eigener Skript-Code-# (war3map.j: Unit Creation)")));
        /* all else is the script's as it was: its header and date, the trigger, main */
        if (one && first) {
            char const *a = strstr(first, "//*  Regions"), *b = strstr(one, "//*  Regions");
            T_ASSERT(a && b && !strcmp(a, b) && !strncmp(first, one, (size_t)(strstr(first, "//*  Unit Creation") - first)));
        }

        T_ASSERT(TM_Choose("hfoo", 0) && Ed_UnitPlaceAt(-300, -200) && Ed_Save());
        char *two = TM_SavedScript(tm_editions[e].saved);
        T_ASSERT(two && strstr(two, "    set u = CreateUnit( p, 'hfoo', -300.0, -200.0, ") && strstr(two, "'nXcr', 300.0, 200.0, "));
        T_ASSERT(!strstr(ed.status, TM_T("Eigener Skript-Code-#"))); /* told once for this map */
        free(first), free(one), free(two);
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}
