/*
 * ed_sound.c - World Editor's Sound Editor (ed_sound.h, docs/editor/sound-editor.md): the window, its tree of sound
 * files and its list of the map's sounds, and the commands of its File and Edit menus. The game's sound files are
 * what the data's archives list as *.wav, shown by folder; music is [MusicFiles] of UI\WorldEditData.txt; an imported
 * sound is an entry of war3map.imp. A sound of the map is made by w3_sounds.c as World Editor makes it, between
 * Ed_FilesBegin and Ed_FilesEnd, so Undo takes it back; deleting one clears it from the regions that play it.
 */
#include "ed_sound.h"
#include "ed_import.h"

/* TODO: World Editor's window is a splitter the user drags, its widths its code's; these shares of the window's
 * width are the editor's own: the tree and the list, and in the list the file's name and the variable. */
#define ED_SND_PANES { 0.4f, 0.6f }
#define ED_SND_COLUMNS { 0.5f, 0.5f }

static cstring_t const ed_snd_keys[SK_COUNT] = {
    [SK_TITLE] = "WESTRING_MODULE_SOUND",
    [SK_SOUNDS] = "WESTRING_SNE_SOUNDS",
    [SK_MUSIC] = "WESTRING_SNE_MUSIC",
    [SK_INTERNAL] = "WESTRING_SNE_INTERNAL",
    [SK_IMPORTED] = "WESTRING_SNE_IMPORTED",
    [SK_FILENAME] = "WESTRING_SNE_FILENAME",
    [SK_VARNAME] = "WESTRING_SNE_VARNAME",
    [SK_USESOUND] = "WESTRING_MENU_USESOUND",
    [SK_USEMUSIC] = "WESTRING_MENU_USEMUSIC",
    [SK_PLAY] = "WESTRING_MENU_PLAYSOUND",
    [SK_STOP] = "WESTRING_MENU_STOPLAYBACK",
    [SK_EDIT] = "WESTRING_MENU_VIEWSOUNDPROPS",
    [SK_DELETE] = "WESTRING_MENU_DELETESOUNDVAR",
    [SK_PROPS] = "WESTRING_SOUNDPROPS",
    [SK_P_FILE] = "WESTRING_SNDPROPS_FILE",
    [SK_P_PATH] = "WESTRING_SNDPROPS_PATH",
    [SK_P_FORMAT] = "WESTRING_SNDPROPS_FORMAT",
    [SK_P_LENGTH] = "WESTRING_SNDPROPS_LENGTH",
    [SK_P_VARIABLE] = "WESTRING_SNDPROPS_VARIABLE",
    [SK_P_OPTIONS] = "WESTRING_SNDPROPS_OPTIONS",
    [SK_P_LOOPING] = "WESTRING_SNDPROPS_LOOPING",
    [SK_P_3D] = "WESTRING_SNDPROPS_3DSOUND",
    [SK_P_STOPOOR] = "WESTRING_SNDPROPS_STOPOOR",
    [SK_P_VOLUME] = "WESTRING_SNDPROPS_VOLUME",
    [SK_P_FADEIN] = "WESTRING_SNDPROPS_FADEINRATE",
    [SK_P_FADEOUT] = "WESTRING_SNDPROPS_FADEOUTRATE",
    [SK_P_PITCH] = "WESTRING_SNDPROPS_PITCH",
    [SK_P_EFFECT] = "WESTRING_SNDPROPS_EFFECT",
    [SK_P_CHANNEL] = "WESTRING_SNDPROPS_CHANNEL",
    [SK_P_MINDIST] = "WESTRING_SNDPROPS_MINDIST",
    [SK_P_MAXDIST] = "WESTRING_SNDPROPS_MAXDIST",
    [SK_P_DISTCUT] = "WESTRING_SNDPROPS_DISTCUT",
    [SK_FORMAT_WAV] = "WESTRING_SNE_FORMAT_WAV",
    [SK_FORMAT_MP3] = "WESTRING_SNE_FORMAT_MP3",
    [SK_MPEG1] = "WESTRING_SNE_MPEG1",
    [SK_MPEG2] = "WESTRING_SNE_MPEG2",
    [SK_ONE_CHANNEL] = "WESTRING_SNE_CHANNEL",
    [SK_CHANNELS] = "WESTRING_SNE_CHANNELS",
    [SK_ERR_EXISTS] = "WESTRING_ERROR_SOUNDVAREXISTS",
    [SK_ASK_REGIONS1] = "WESTRING_WARNING_SOUNDUSEDBYREGIONS1",
    [SK_ASK_REGIONS2] = "WESTRING_WARNING_SOUNDUSEDBYREGIONS2",
    [SK_CHANNEL_0] = "WESTRING_SOUNDCHANNEL_GENERAL",
    "WESTRING_SOUNDCHANNEL_UNITSELECT",
    "WESTRING_SOUNDCHANNEL_UNITACK",
    "WESTRING_SOUNDCHANNEL_UNITMOVE",
    "WESTRING_SOUNDCHANNEL_UNITREADY",
    "WESTRING_SOUNDCHANNEL_COMBAT",
    "WESTRING_SOUNDCHANNEL_ERROR",
    "WESTRING_SOUNDCHANNEL_MUSIC",
    "WESTRING_SOUNDCHANNEL_UI",
    "WESTRING_SOUNDCHANNEL_LOOPMOVE",
    "WESTRING_SOUNDCHANNEL_LOOPAMB",
    "WESTRING_SOUNDCHANNEL_ANIM",
    "WESTRING_SOUNDCHANNEL_CONSTRUCTION",
    "WESTRING_SOUNDCHANNEL_BIRTH",
    "WESTRING_SOUNDCHANNEL_FIRE",
    [SK_EAX_0] = "WESTRING_EAX_DEFAULT",
    "WESTRING_EAX_COMBAT",
    "WESTRING_EAX_KOTODRUMS",
    "WESTRING_EAX_SPELLS",
    "WESTRING_EAX_MISSILES",
    "WESTRING_EAX_HERO",
    "WESTRING_EAX_DOODADS",
};

static cstring_t const ed_snd_parts[SP_COUNT] = {
    [SP_DLG] = "Dlg",
    [SP_MUSIC_DLG] = "MusicDlg",
    [SP_FILE_LABEL] = "FileLabel",
    [SP_FILE] = "FileText",
    [SP_PATH_LABEL] = "PathLabel",
    [SP_PATH] = "PathText",
    [SP_FORMAT_LABEL] = "FormatLabel",
    [SP_FORMAT] = "FormatText",
    [SP_LENGTH_LABEL] = "LengthLabel",
    [SP_LENGTH] = "LengthText",
    [SP_VAR_LABEL] = "VarLabel",
    [SP_VAR] = "VarEdit",
    [SP_OPTIONS_LABEL] = "OptionsLabel",
    [SP_LOOP] = "LoopCheck",
    [SP_THREED] = "ThreeDCheck",
    [SP_STOPOOR] = "StopOORCheck",
    [SP_VOLUME_LABEL] = "VolumeLabel",
    [SP_VOLUME] = "VolumeEdit",
    [SP_FADEIN_LABEL] = "FadeInLabel",
    [SP_FADEIN] = "FadeInEdit",
    [SP_FADEOUT_LABEL] = "FadeOutLabel",
    [SP_FADEOUT] = "FadeOutEdit",
    [SP_PITCH_LABEL] = "PitchLabel",
    [SP_PITCH] = "PitchEdit",
    [SP_EFFECT_LABEL] = "EffectLabel",
    [SP_EFFECT] = "EffectMenu",
    [SP_CHANNEL_LABEL] = "ChannelLabel",
    [SP_CHANNEL] = "ChannelMenu",
    [SP_MINDIST_LABEL] = "MinDistLabel",
    [SP_MINDIST] = "MinDistEdit",
    [SP_MAXDIST_LABEL] = "MaxDistLabel",
    [SP_MAXDIST] = "MaxDistEdit",
    [SP_DISTCUT_LABEL] = "DistCutLabel",
    [SP_DISTCUT] = "DistCutEdit",
};

/* The tree's fixed nodes as the open list keys them: no archive path has a colon. */
static char const ed_snd_sounds[] = ":sounds", ed_snd_internal[] = ":internal", ed_snd_imported[] = ":imported";
static char const ed_snd_music[] = ":music", ed_snd_file[] = "war3map.w3s", ed_snd_id[] = "sounds";
/* The endings of the files an imported sound has. */
static cstring_t const ed_snd_exts[] = { ".wav", ".mp3" };

edSound_t edsn = { .sel = -1 };

static void Ed_SnCmdUseSound(void);
static void Ed_SnCmdUseMusic(void);
static void Ed_SnCmdPlay(void);
static void Ed_SnCmdStop(void) { ed.ei.StopSounds(); }
static void Ed_SnCmdEdit(void) { Ed_SoundPropsOpen(); }
static void Ed_SnCmdDelete(void);
static bool Ed_SnHasFile(void) { return edsn.file[0] != '\0'; }
static bool Ed_SnHasSel(void) {
    w3sFile_t const *w3s = Ed_SoundFile();
    return w3s && edsn.sel >= 0 && (uint32_t)edsn.sel < ARRAY_COUNT(w3s->sounds);
}
static bool Ed_SnCanPlay(void) { return Ed_SnHasFile() || Ed_SnHasSel(); }

/* File - Use As Sound and Use As Music, Edit - Play Sound, Stop Playback, Edit Sound Properties and Delete Sound
 * Variable, as World Editor's commands name their menus (WESTRING_WECOMMAND_SNE_*). TODO: Import, Export, Remove and
 * Replace Sound, Rename (the properties dialog renames), Sort, Move Up and Down and Find are not built; Enter and
 * Delete are the editor's keys, World Editor's accelerators being in its code. */
static edModItem_t const ed_snd_filemenu[] = {
    { edsn.text[SK_USESOUND], 0, 0, Ed_SnCmdUseSound, Ed_SnHasFile },
    { edsn.text[SK_USEMUSIC], 0, 0, Ed_SnCmdUseMusic, Ed_SnHasFile },
};

static edModItem_t const ed_snd_editmenu[] = {
    { edsn.text[SK_PLAY], 0, 0, Ed_SnCmdPlay, Ed_SnCanPlay },
    { edsn.text[SK_STOP], 0, 0, Ed_SnCmdStop, Ed_HasMap },
    { edsn.text[SK_EDIT], SDLK_RETURN, 0, Ed_SnCmdEdit, Ed_SnHasSel },
    { edsn.text[SK_DELETE], SDLK_DELETE, 0, Ed_SnCmdDelete, Ed_SnHasSel },
};

static edModMenu_t const ed_snd_menus[] = {
    { S_MENU_FILE, ed_snd_filemenu, sizeof(ed_snd_filemenu) / sizeof(*ed_snd_filemenu) },
    { S_MENU_EDIT, ed_snd_editmenu, sizeof(ed_snd_editmenu) / sizeof(*ed_snd_editmenu) },
};

void Ed_FreeSound(void) {
    FOR_LOOP(i, ARRAY_COUNT(edsn.wavs)) free(edsn.wavs[i]);
    free(edsn.wavs);
    edsn.wavs = NULL, ARRAY_COUNT(edsn.wavs) = 0, edsn.listed = false;
}

/* The strings, and [MusicFiles] of UI\WorldEditData.txt: rows numbered from 00, "path" or "path,1". */
void Ed_LoadSound(stbIniCache_t const *strings) {
    char key[ED_SND_NUM], *text = Ed_ReadText("UI\\WorldEditData.txt");
    stbIniCache_t ini = { 0 };
    bool const ok = text && Stb_IniCacheLoadBuffer(&ini, text);
    cstring_t row;
    FOR_LOOP(k, SK_COUNT) Ed_Resolve(strings, ed_snd_keys[k], edsn.text[k]);
    Ed_FreeSound();
    /* An editor started again in the same program begins with the window closed and nothing opened or chosen. */
    edsn.open = false, edsn.num_open = 0, edsn.file[0] = '\0', edsn.sel = -1, edsn.dialog = SND_NONE;
    for (edsn.num_music = 0; ok; edsn.num_music++) {
        snprintf(key, sizeof(key), "%02u", edsn.num_music);
        if (!(row = Stb_IniCacheFind(&ini, "MusicFiles", key))) break;
        if (edsn.num_music == ED_SND_MUSIC) {
            fprintf(stderr, "editor: [MusicFiles] has more than %d rows; the rest is not listed\n", ED_SND_MUSIC);
            break;
        }
        edsn.music[edsn.num_music] = (edMusic_t){ 0 };
        sscanf(row, " %255[^,\r\n] , %u", edsn.music[edsn.num_music].path, &edsn.music[edsn.num_music].tft);
    }
    if (ok && !edsn.num_music) fprintf(stderr, "editor: UI\\WorldEditData.txt has no [MusicFiles]; no music is listed\n");
    Stb_IniCacheFree(&ini), free(text);
}

void Ed_SoundLayout(stbIniCache_t const *layout) {
    FOR_LOOP(p, SP_COUNT)
        if (layout) Ed_ReadPart(layout, "SoundPropsDialog", ed_snd_parts[p], &edsn.parts[p]);
        else edsn.parts[p] = (edRect_t){ 0 };
}

w3sFile_t *Ed_SoundFile(void) {
    w3MapFile_t const *f = ed.doc.open ? W3Map_Find(&ed.doc.map, ed_snd_file) : NULL;
    return f ? f->data : NULL;
}

void Ed_SoundOpen(void) { edsn.open = edsn.front = true; }
void Ed_SoundDone(void) { W3_ReleaseSound(&edsn.work), edsn.dialog = SND_NONE, ed.dialog = DLG_NONE; }

void Ed_SoundReset(void) {
    if (!Ed_SnHasSel()) edsn.sel = -1;
    if (edsn.dialog != SND_NONE) Ed_SoundDone();
}

bool Ed_SoundShortcut(SDL_Event const *e) {
    return edsn.open && Ed_ModKeys(ed_snd_id, ed_snd_menus, sizeof(ed_snd_menus) / sizeof(*ed_snd_menus), e);
}

/* FS_FindFiles' callback: the paths come sorted, a folder's files one after another. */
static void Ed_SnFound(cstring_t path, void *user) {
    uint32_t *room = user;
    char *kept = strdup(path), **grown = edsn.wavs;
    if (kept && ARRAY_COUNT(edsn.wavs) == *room) grown = realloc(edsn.wavs, (*room = MAX(*room * 2, 1024u)) * sizeof(*grown));
    if (!kept || !grown) {
        fprintf(stderr, "editor: out of memory listing the sound files; %s is left out\n", path);
        return free(kept);
    }
    edsn.wavs = grown, edsn.wavs[ARRAY_COUNT(edsn.wavs)++] = kept;
}

/* Use As Sound, Use As Music: the chosen file's sound joins war3map.w3s, which a map without one gets. */
static void Ed_SnUse(bool music) {
    w3MapDoc_t *doc = &ed.doc.map;
    if (!Ed_FilesBegin((cstring_t[]){ ed_snd_file }, 1)) return;
    w3sFile_t *made = W3Map_Find(doc, ed_snd_file) ? NULL : calloc(1, sizeof(*made));
    if (made) made->version = 1;
    if (made && !W3Map_AddData(doc, ed_snd_file, made)) free(made);
    w3sFile_t *w3s = Ed_SoundFile();
    w3sSound_t *grown = w3s ? realloc(w3s->sounds, (ARRAY_COUNT(w3s->sounds) + 1) * sizeof(*grown)) : NULL;
    if (grown) w3s->sounds = grown;
    bool const ok = grown && Ed_MapNewSound(w3s, edsn.file, music, &grown[ARRAY_COUNT(w3s->sounds)]);
    if (ok) edsn.sel = (int32_t)ARRAY_COUNT(w3s->sounds)++;
    Ed_FilesEnd(S_MENU_MODULE_SOUND);
    if (!ok) Ed_Fail(S_ERROR_SYSTEM, edsn.file, "no sound was made: %s", w3s ? "out of memory" : "war3map.w3s is kept as read");
}

static void Ed_SnCmdUseSound(void) { Ed_SnUse(false); }
static void Ed_SnCmdUseMusic(void) { Ed_SnUse(true); }

/* The chosen sound's file, or the tree's chosen file, through the engine's mixer. TODO: a file of the map itself (an
 * imported sound) is not in the data the mixer reads from, so it does not play here; it plays in the game. */
static void Ed_SnCmdPlay(void) {
    cstring_t const path = Ed_SnHasSel() ? Ed_SoundFile()->sounds[edsn.sel].path : edsn.file;
    if (W3Map_Find(&ed.doc.map, path)) return Ed_Fail(S_ERROR_CANTOPEN, path, "the editor does not play a file of the map yet");
    ed.ei.PlaySound(path);
}

/* The regions that play a sound, their names after one another; how many. */
static uint32_t Ed_SnRegions(cstring_t name, char *out, size_t size) {
    w3rFile_t const *w3r = ed.doc.place[LAYER_REGIONS];
    uint32_t count = 0;
    size_t n = 0;
    out[0] = '\0';
    FOR_LOOP(i, w3r ? ARRAY_COUNT(w3r->regions) : 0) {
        w3rRegion_t const *r = &w3r->regions[i];
        if (!r->sound || strcmp(r->sound, name)) continue;
        n += (size_t)snprintf(out + n, size - n, "%s%s", count++ ? ", " : "", r->name ? r->name : "");
        n = MIN(n, size - 1);
    }
    return count;
}

static void Ed_SnDelete(void) {
    w3sFile_t *w3s = Ed_SoundFile();
    w3sSound_t *s = &w3s->sounds[edsn.sel];
    if (!Ed_FilesBegin((cstring_t[]){ ed_snd_file, "war3map.w3r" }, 2)) return;
    W3_SoundRegions(ed.doc.place[LAYER_REGIONS], s->name, "");
    W3_ReleaseSound(s);
    memmove(s, s + 1, (--ARRAY_COUNT(w3s->sounds) - (uint32_t)edsn.sel) * sizeof(*s));
    Ed_FilesEnd(S_MENU_MODULE_SOUND);
    if (!Ed_SnHasSel()) edsn.sel = (int32_t)ARRAY_COUNT(w3s->sounds) - 1;
}

/* Delete Sound Variable: at once for a sound no region plays, else after World Editor's warning. */
static void Ed_SnCmdDelete(void) {
    char names[ED_MOD_TEXT];
    if (!Ed_SnRegions(Ed_SoundFile()->sounds[edsn.sel].name, names, sizeof(names))) Ed_SnDelete();
    else edsn.dialog = SND_DELETE, ed.dialog = DLG_MODULE;
}

/* World Editor's warning: its first line, the regions, its second line; Yes deletes and clears the regions' sound. */
static void Ed_SnDeleteDialog(void) {
    char names[ED_MOD_TEXT], text[2 * ED_MOD_TEXT];
    Ed_SnRegions(Ed_SoundFile()->sounds[edsn.sel].name, names, sizeof(names));
    snprintf(text, sizeof(text), "%s|n%s|n%s", edsn.text[SK_ASK_REGIONS1], names, edsn.text[SK_ASK_REGIONS2]);
    int const hit = Ed_ModAsk("sounddelete", text);
    if (hit >= 0) Ed_SoundDone();
    if (hit == 0) Ed_SnDelete();
}

bool Ed_SoundDialog(void) {
    if (edsn.dialog == SND_NONE) return false;
    if (!Ed_SnHasSel()) Ed_SoundDone();
    else if (edsn.dialog == SND_PROPS) Ed_SoundPropsDialog();
    else Ed_SnDeleteDialog();
    return true;
}

/* ------------------------------------------------------------------------------------------------ the window */

static bool Ed_SnIsOpen(cstring_t key) {
    FOR_LOOP(i, edsn.num_open) if (!strcasecmp(edsn.opened[i], key)) return true;
    return false;
}

static void Ed_SnToggle(cstring_t key) {
    FOR_LOOP(i, edsn.num_open) {
        if (strcasecmp(edsn.opened[i], key)) continue;
        memmove(&edsn.opened[i], &edsn.opened[i + 1], (--edsn.num_open - i) * sizeof(*edsn.opened));
        return;
    }
    if (edsn.num_open == ED_SND_OPEN) memmove(edsn.opened, edsn.opened + 1, --edsn.num_open * sizeof(*edsn.opened));
    snprintf(edsn.opened[edsn.num_open++], sizeof(*edsn.opened), "%s", key);
}

/* A node's row; whether it is open after a click on it. */
static bool Ed_SnNode(uint32_t depth, cstring_t key, cstring_t text) {
    bool twice, open = Ed_SnIsOpen(key);
    if (Ed_ModTreeRow(depth, text, open ? NK_SYMBOL_TRIANGLE_DOWN : NK_SYMBOL_TRIANGLE_RIGHT, false, &twice))
        Ed_SnToggle(key), open = !open;
    return open;
}

/* A file's row: a click chooses it, a double click plays it. */
static void Ed_SnLeaf(uint32_t depth, cstring_t path, cstring_t text) {
    bool twice;
    if (Ed_ModTreeRow(depth, text, -1, !strcasecmp(edsn.file, path), &twice) || twice)
        snprintf(edsn.file, sizeof(edsn.file), "%s", path), edsn.sel = -1;
    if (twice && ed.dialog == DLG_NONE) Ed_SnCmdPlay();
}

/* The game's sound files by folder. The paths are sorted, so a folder's files follow one another: a folder's row is
 * drawn where the path before it was outside the folder, and a closed folder's paths are passed over. */
static void Ed_SnInternal(uint32_t depth) {
    PATHSTR prev = "", key;
    for (uint32_t i = 0; i < ARRAY_COUNT(edsn.wavs);) {
        cstring_t const path = edsn.wavs[i];
        size_t at = 0, shut = 0;
        uint32_t d = depth;
        for (cstring_t s; !shut && (s = strchr(path + at, '\\')); d++) {
            size_t const len = (size_t)(s - path);
            snprintf(key, sizeof(key), "%.*s", (int)len, path);
            bool const fresh = strncasecmp(prev, path, len + 1) != 0;
            if (!(fresh ? Ed_SnNode(d, key, key + at) : Ed_SnIsOpen(key))) shut = len + 1;
            at = len + 1;
        }
        snprintf(prev, sizeof(prev), "%s", path);
        if (!shut) Ed_SnLeaf(d, path, path + at);
        for (i++; shut && i < ARRAY_COUNT(edsn.wavs) && !strncasecmp(edsn.wavs[i], path, shut);) i++;
    }
}

static void Ed_SnImported(uint32_t depth) {
    char name[W3_IMPORT_PATH];
    FOR_LOOP(i, Ed_ImportCount()) {
        Ed_ImportPath(i, name, sizeof(name));
        cstring_t const slash = strrchr(name, '\\');
        size_t const n = strlen(name);
        FOR_LOOP(e, sizeof(ed_snd_exts) / sizeof(*ed_snd_exts))
            if (n > strlen(ed_snd_exts[e]) && !strcasecmp(name + n - strlen(ed_snd_exts[e]), ed_snd_exts[e]))
                Ed_SnLeaf(depth, name, slash ? slash + 1 : name);
    }
}

/* The tree: Sounds with the game's own by folder and the imported ones, Music with [MusicFiles]' rows, a row of The
 * Frozen Throne only in its data. */
static void Ed_SnTree(void) {
    bool const tft = atoi(ed.ei.CvarString("fs_expansion", "0"));
    if (Ed_SnNode(0, ed_snd_sounds, edsn.text[SK_SOUNDS])) {
        if (Ed_SnNode(1, ed_snd_internal, edsn.text[SK_INTERNAL])) Ed_SnInternal(2);
        if (Ed_SnNode(1, ed_snd_imported, edsn.text[SK_IMPORTED])) Ed_SnImported(2);
    }
    if (!Ed_SnNode(0, ed_snd_music, edsn.text[SK_MUSIC])) return;
    FOR_LOOP(i, edsn.num_music) {
        cstring_t const path = edsn.music[i].path, slash = strrchr(path, '\\');
        if (tft || !edsn.music[i].tft) Ed_SnLeaf(1, path, slash ? slash + 1 : path);
    }
}

/* The map's sounds: World Editor's column heads, each sound's file and its variable without gg_snd_. A click chooses
 * a sound, a double click opens its properties. TODO: whether World Editor 1.29.2's list shows the prefix is not
 * compared. */
static void Ed_SnList(void) {
    struct nk_context *nk = ed.nk;
    w3sFile_t const *w3s = Ed_SoundFile();
    float const h = (float)ed.lay[LAY_LABEL].height, cols[] = ED_SND_COLUMNS;
    nk_layout_row(nk, NK_DYNAMIC, h, 2, cols);
    nk_label(nk, edsn.text[SK_FILENAME], NK_TEXT_LEFT);
    nk_label(nk, edsn.text[SK_VARNAME], NK_TEXT_LEFT);
    FOR_LOOP(i, w3s ? ARRAY_COUNT(w3s->sounds) : 0) {
        w3sSound_t const *s = &w3s->sounds[i];
        cstring_t const path = s->path ? s->path : "", slash = strrchr(path, '\\'), name = s->name ? s->name : "";
        bool const chosen = edsn.sel == (int32_t)i, prefixed = !strncmp(name, W3S_PREFIX, strlen(W3S_PREFIX));
        nk_layout_row(nk, NK_DYNAMIC, h, 2, cols);
        bool const twice = nk_input_is_mouse_click_in_rect(&nk->input, NK_BUTTON_DOUBLE, nk_widget_bounds(nk));
        if (nk_select_label(nk, slash ? slash + 1 : path, NK_TEXT_LEFT, chosen) != chosen || twice)
            edsn.sel = (int32_t)i, edsn.file[0] = '\0';
        nk_label(nk, name + (prefixed ? strlen(W3S_PREFIX) : 0), NK_TEXT_LEFT);
        if (twice && ed.dialog == DLG_NONE) Ed_SnCmdEdit();
    }
}

void Ed_SoundFrame(void) {
    struct nk_context *nk = ed.nk;
    uint32_t room = 0;
    if (!edsn.open || !ed.doc.open) return;
    if (!edsn.listed) edsn.listed = true, ed.ei.FS_FindFiles("*.wav", Ed_SnFound, &room);
    if (Ed_ModBegin(ed_snd_id, edsn.text[SK_TITLE], &edsn.front)) {
        Ed_ModMenu(ed_snd_menus, sizeof(ed_snd_menus) / sizeof(*ed_snd_menus));
        struct nk_rect const area = nk_window_get_content_region(nk);
        float const used = ED_MENU_H + 2 * nk->style.window.spacing.y;
        nk_layout_row(nk, NK_DYNAMIC, MAX(area.h - used, ED_MENU_H), 2, (float[])ED_SND_PANES);
        if (nk_group_begin(nk, "soundtree", NK_WINDOW_BORDER)) Ed_SnTree(), nk_group_end(nk);
        if (nk_group_begin(nk, "soundlist", NK_WINDOW_BORDER)) Ed_SnList(), nk_group_end(nk);
    }
    if (Ed_ModEnd(ed_snd_id)) edsn.open = false;
}
