/*
 * ed_sound.h - World Editor's Sound Editor (ed_sound.c, ed_sound_props.c, docs/editor/sound-editor.md): the Module
 * menu's window on war3map.w3s. On the left the sound files, the game's own by folder, the map's imported ones and
 * the music of [MusicFiles]; on the right the map's sounds, each a file under a variable. Use As Sound and Use As
 * Music make a sound of the chosen file, [SoundPropsDialog] edits one, a sound plays through the engine's mixer.
 * Each change is one edit of whole files (ed_filecmd.h). ed_we.c hands it the strings and the layout, ed_ui.c the
 * menu item, the window and the dialogs, ed_doc.c a map's close and an edit's undo.
 */
#ifndef ed_sound_h
#define ed_sound_h

#include "ed_module.h"
#include "ed_mapscript.h"

#define ED_SND_MUSIC 64    // [MusicFiles] rows read: 1.29.2 has 43; one past this many is logged, left out
#define ED_SND_OPEN 64     // tree nodes open at once; opening one more closes the one opened first
#define ED_SND_CHANNELS 15 // WESTRING_SOUNDCHANNEL_* names: war3map.w3s's channel 0 (General) to 14 (Fire)
#define ED_SND_EAX 7       // WESTRING_EAX_* names: the EAX settings a sound takes (ed_snd_eax)
#define ED_SND_NUMS 7      // [SoundPropsDialog]'s number fields (ed_snd_nums)
#define ED_SND_NUM 16      // bytes; a number field's text: a distance of the install's maps has 5 digits

/* The module's strings: one key of UI\WorldEditStrings.txt each (ed_snd_keys); the channels' and the EAX settings'
 * names follow, in war3map.w3s's order. */
typedef enum {
    SK_TITLE, SK_SOUNDS, SK_MUSIC, SK_INTERNAL, SK_IMPORTED, SK_FILENAME, SK_VARNAME, SK_USESOUND, SK_USEMUSIC,
    SK_PLAY, SK_STOP, SK_EDIT, SK_DELETE, SK_PROPS, SK_P_FILE, SK_P_PATH, SK_P_FORMAT, SK_P_LENGTH, SK_P_VARIABLE,
    SK_P_OPTIONS, SK_P_LOOPING, SK_P_3D, SK_P_STOPOOR, SK_P_VOLUME, SK_P_FADEIN, SK_P_FADEOUT, SK_P_PITCH,
    SK_P_EFFECT, SK_P_CHANNEL, SK_P_MINDIST, SK_P_MAXDIST, SK_P_DISTCUT, SK_FORMAT_WAV, SK_FORMAT_MP3, SK_MPEG1,
    SK_MPEG2, SK_ONE_CHANNEL, SK_CHANNELS, SK_ERR_EXISTS, SK_ASK_REGIONS1, SK_ASK_REGIONS2,
    SK_CHANNEL_0, SK_EAX_0 = SK_CHANNEL_0 + ED_SND_CHANNELS, SK_COUNT = SK_EAX_0 + ED_SND_EAX
} edSndKey_t;

/* [SoundPropsDialog]'s parts: a key each with _Pos and _Size after it (ed_snd_parts). */
typedef enum {
    SP_DLG, SP_MUSIC_DLG, SP_FILE_LABEL, SP_FILE, SP_PATH_LABEL, SP_PATH, SP_FORMAT_LABEL, SP_FORMAT, SP_LENGTH_LABEL,
    SP_LENGTH, SP_VAR_LABEL, SP_VAR, SP_OPTIONS_LABEL, SP_LOOP, SP_THREED, SP_STOPOOR, SP_VOLUME_LABEL, SP_VOLUME,
    SP_FADEIN_LABEL, SP_FADEIN, SP_FADEOUT_LABEL, SP_FADEOUT, SP_PITCH_LABEL, SP_PITCH, SP_EFFECT_LABEL, SP_EFFECT,
    SP_CHANNEL_LABEL, SP_CHANNEL, SP_MINDIST_LABEL, SP_MINDIST, SP_MAXDIST_LABEL, SP_MAXDIST, SP_DISTCUT_LABEL,
    SP_DISTCUT, SP_COUNT
} edSndPart_t;

/* The dialog the module has up while ed.dialog is DLG_MODULE. */
typedef enum { SND_NONE, SND_PROPS, SND_DELETE } edSndDialog_t;

/* A [MusicFiles] row, "path[,1]": the file and whether only The Frozen Throne has it. */
typedef struct {
    PATHSTR path;
    uint32_t tft;
} edMusic_t;

/* What a sound file is and how long it plays (Ed_SoundDescribe): [SoundPropsDialog]'s lines, and the Import
 * Manager's preview (ed_import_preview.c). Both empty: the file is not there or no WAV and no MP3. */
typedef struct {
    char format[ED_MOD_TEXT], length[ED_SND_NUM];
} edSoundInfo_t;

/* The module's data and state; ed_sound.c owns it, ed_sound_props.c draws the dialog from it. */
typedef struct {
    char text[SK_COUNT][ED_MAX_STRING];
    edRect_t parts[SP_COUNT];
    edMusic_t music[ED_SND_MUSIC];
    uint32_t num_music;
    ARRAY(char *, wavs);     /* the data's *.wav paths, sorted, listed when the window first opens */
    bool listed;
    PATHSTR opened[ED_SND_OPEN]; /* the tree's open nodes: a folder's path, or a fixed node's key */
    uint32_t num_open;
    bool open, front, focus; /* the window; it comes to the front; the dialog's field takes the keyboard */
    PATHSTR file;            /* the tree's chosen file, "": none */
    int32_t sel;             /* the list's chosen sound of war3map.w3s, -1: none */
    edSndDialog_t dialog;
    w3sSound_t work;         /* [SoundPropsDialog]'s copy of the sound, which OK puts into the file */
    char var[W3S_NAME];      /* its variable as typed, without gg_snd_ */
    char num[ED_SND_NUMS][ED_SND_NUM]; /* its number fields as typed; empty: left to the sound's label */
    edSoundInfo_t info;      /* what the file is and how long it plays, read when it opened */
} edSound_t;

extern edSound_t edsn;

void Ed_LoadSound(stbIniCache_t const *strings);
void Ed_SoundLayout(stbIniCache_t const *layout);
void Ed_FreeSound(void);
void Ed_SoundOpen(void);
void Ed_SoundClose(void);
/* The map closed, or an edit of its files was undone or redone: the choice is of the list as it is now. */
void Ed_SoundReset(void);
bool Ed_SoundShortcut(SDL_Event const *e);
void Ed_SoundFrame(void);
/* The module's dialog, while DLG_MODULE is up; false when it has none up. */
bool Ed_SoundDialog(void);
/* ed_sound.c for ed_sound_props.c: the map's war3map.w3s (NULL: none, or kept as read), the dialog closed */
w3sFile_t *Ed_SoundFile(void);
void Ed_SoundDone(void);
/* ed_sound_props.c: the dialog opened on the chosen sound; drawn */
void Ed_SoundPropsOpen(void);
void Ed_SoundPropsDialog(void);
/* A file of the map or the data (Ed_MapRead) worded with the edition's strings; logged when it is not there or not
 * read. */
void Ed_SoundDescribe(cstring_t path, edSoundInfo_t *out);

#endif
