/*
 * test_launcher.h - shared stand-ins and input helpers for the launcher test suites (test_launcher.c and
 * test_launcher_behavior.c). Each test drives CL_Launcher through SDL's own event queue against a stand-in renderer.
 */
#ifndef test_launcher_h
#define test_launcher_h

#include "client/client.h"
#include "client/cl_editor.h"
#include "client/cl_http.h"
#include "client/cl_launcher.h"
#include "test.h"

#define LT_WINDOW_W 1280  // pixels; the stand-in's window, 16:9 like most screens
#define LT_WINDOW_H 720   // pixels
#define LT_MAX_FRAMES 900 // launcher frames on the stand-in clock before the window closes itself: a stuck step fails
#define LT_MAX_TEXTS 192  // texts the stand-in keeps from one frame; the page draws about 70 with their shadows
#define LT_CHAR_W 0.0062f // FDF units per character in the stand-in's measure, about the launcher's body font
#define LT_LINE_H 0.015f  // FDF units per line in the stand-in's measure

void test_commands_setup(void);
void test_wc3data_install(cstring_t dir, bool tft);

/* One text of the last frame, in FDF units (the launcher's own coordinates). */
typedef struct {
    char text[192];
    rect_t rect;
    color32_t color;
} ltText_t;

/* A test's script: called after each launcher frame is drawn, so it sees that frame; its input lands in the next. */
typedef void (*ltStep_t)(void);

/* What the stand-ins saw during one test. */
typedef struct {
    ltText_t texts[LT_MAX_TEXTS];
    uint32_t num_texts;
    uint32_t frames;         /* launcher frames so far */
    uint32_t stage;          /* the step's progress */
    uint32_t renderer_inits; /* CL_InitRenderer calls: the launcher showed */
    uint32_t init_flags;     /* the display the last CL_InitRenderer asked for (videoFlag_t) */
    uint32_t window_sets;
    size2_t window;          /* the last re.SetWindowSize */
    uint32_t window_flags;   /* its display (videoFlag_t): 0, a plain window */
    windowChrome_t chrome;   /* the last re.SetWindowChrome's title bar */
    bool framed;             /* the window has the system's frame: re.SetWindowChrome(NULL), or none yet */
    windowState_t state;     /* re.SetWindowState's last, which re.GetWindowState answers */
    uint32_t starts;         /* CL_StartSelf calls: the launcher's Play and Editor */
    char args[512];          /* the last start's arguments, joined by spaces */
    bool close_on_start;     /* the window closes after a start, so a test that plays ends there (LT_Begin: on) */
    bool timed_out;
    bool editor;             /* CL_EditorPresent's answer: a libeditor module is beside the program */
    bool fail_start;         /* CL_StartSelf starts nothing, as on a platform without processes */
    uint32_t running_game;   /* CL_ProcessRunning(false) stand-in count */
    uint32_t running_editor; /* CL_ProcessRunning(true) stand-in count */
    bool fail_pending;       /* CL_ProcessTakeFailure stand-in flag */
    bool fail_editor;        /* CL_ProcessTakeFailure stand-in editor flag */
    int fail_code;           /* CL_ProcessTakeFailure stand-in exit code */
    uint32_t sound_plays;    /* S_PlaySoundByName/Volume calls (click sound) */
    float sound_file_volume; /* last volume passed to S_PlaySoundFileVolume */
    float sound_click_volume; /* last scale passed to S_PlaySoundByNameVolume */
    int32_t music_volume;    /* last volume passed to CL_MusicSetVolume (-1: none) */
    int32_t music_fade_ms;   /* last fade_ms passed to CL_MusicPlayMenuFade (-1: none) */
    uint32_t music_stops;    /* CL_MusicStopMenu calls */
    PATHSTR music_playlist;  /* active playlist passed to CL_MusicPlayMenuFade */
    soundMix_t mix;          /* last mix passed to S_SetMix */
    uint32_t mix_sets;       /* S_SetMix calls */
    uint32_t audio_init_frame; /* frame on which CL_SkinInitAudio ran (0: not yet) */
    float display_scale;     /* CL_DisplayScale stand-in (0 -> 1.0) */
    ltStep_t step;
    bool (*wait)(void);      /* true while the step waits on a real thread (not the update check): frames then sleep
                              * 1 ms and do not count toward LT_MAX_FRAMES, as for the update check; LT_Begin: none */
    bool (*http_post_hook)(cstring_t url, httpRequest_t *req, char err[256]); /* optional HTTP_PostJSON override */
    char url[256];           /* the last page Sys_OpenURL opened */
    char feed[MAX_PATHLEN];
} ltState_t;

extern ltState_t lt;
extern cstring_t const lt_plain[];

void LT_Begin(ltStep_t step);
launchResult_t LT_Run(int argc, cstring_t *argv);
void LT_Install(cstring_t name, bool tft, string_t out);
void LT_ShareReset(void); /* test_launcher_share.c, for LT_Begin: sharing off, and the chooser's search off the network */
void LT_Feed(cstring_t tag, cstring_t title); /* update.json in the feed: a release, its title and two entries */
ltText_t const *LT_Find(cstring_t text);
bool LT_DrawnPart(cstring_t part);
bool LT_Chooser(void);
bool LT_Off(cstring_t label);
void LT_Move(int x, int y);
bool LT_Click(cstring_t label);
void LT_Key(SDL_Keycode sym);
void LT_Pad(SDL_GameControllerButton button);
void LT_Drop(cstring_t path);

#endif
