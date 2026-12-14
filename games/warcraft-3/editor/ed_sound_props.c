/*
 * ed_sound_props.c - [SoundPropsDialog] (ed_sound.h, docs/editor/sound-editor.md): a sound's file, path, format and
 * length, its variable, and for a sound that is no music its options, volume, fade rates, pitch, EAX effect, channel
 * and 3D distances. The dialog works on a copy; OK puts it into war3map.w3s as one edit and, when the variable was
 * renamed, gives the regions that play the sound its new name. A number field left empty leaves that value to the
 * sound's label, which is how war3map.w3s holds a sound of a file the UI\SoundInfo tables list (w3_sounds.h).
 */
#include "ed_sound.h"
#include "games/warcraft-3/common/w3_jassgen_local.h"
#include "games/warcraft-3/common/w3_regions.h"

#define ED_SND_KHZ 1000.0 // samples per second in a kHz of World Editor's format line
#define ED_SND_MS 1000u   // milliseconds per second of its length

/* A number field: its label and field, its text, where the sound holds it, whether as a float, and whether only a
 * 3D sound has it. */
typedef struct {
    edSndPart_t label, part;
    edSndKey_t text;
    size_t offset;
    bool real, dist;
} edSndNum_t;

static edSndNum_t const ed_snd_nums[ED_SND_NUMS] = {
    { SP_VOLUME_LABEL, SP_VOLUME, SK_P_VOLUME, offsetof(w3sSound_t, volume), false, false },
    { SP_FADEIN_LABEL, SP_FADEIN, SK_P_FADEIN, offsetof(w3sSound_t, fadeIn), false, false },
    { SP_FADEOUT_LABEL, SP_FADEOUT, SK_P_FADEOUT, offsetof(w3sSound_t, fadeOut), false, false },
    { SP_PITCH_LABEL, SP_PITCH, SK_P_PITCH, offsetof(w3sSound_t, pitch), true, false },
    { SP_MINDIST_LABEL, SP_MINDIST, SK_P_MINDIST, offsetof(w3sSound_t, minDist), true, true },
    { SP_MAXDIST_LABEL, SP_MAXDIST, SK_P_MAXDIST, offsetof(w3sSound_t, maxDist), true, true },
    { SP_DISTCUT_LABEL, SP_DISTCUT, SK_P_DISTCUT, offsetof(w3sSound_t, cutoff), true, true },
};

/* war3map.w3s's EAX settings in WESTRING_EAX_*'s order, as the 773 sounds of the 1.29.2 install's maps hold them
 * (364 hold none, which the dialog shows as the first and keeps until another is chosen). */
static cstring_t const ed_snd_eax[ED_SND_EAX] = {
    "DefaultEAXON", "CombatSoundsEAX", "KotoDrumsEAX", "SpellsEAX", "MissilesEAX", "HeroAcksEAX", "DoodadsEAX",
};

/* What the file is and how long it plays, in World Editor's words, read from the map first and then the data. */
void Ed_SoundDescribe(cstring_t path, edSoundInfo_t *out) {
    void *buf = NULL;
    w3SoundFormat_t f;
    int const size = Ed_MapRead(path, &buf);
    out->format[0] = out->length[0] = '\0';
    if (size < 0) return (void)fprintf(stderr, "editor: %s is in neither the map nor the data; its format is unknown\n", path);
    uint32_t const ms = W3_SoundLength(buf, (uint32_t)size);
    bool const known = W3_SoundFormat(buf, (uint32_t)size, &f);
    Ed_MapRelease(buf);
    if (!known) return (void)fprintf(stderr, "editor: %s is no WAV and no MP3 the editor reads\n", path);
    /* TODO: World Editor 1.29.2's wording of the length is not compared; seconds to the millisecond here */
    snprintf(out->length, sizeof(out->length), "%u.%03u", ms / ED_SND_MS, ms % ED_SND_MS);
    edArg_t const wav[] = { { 'f', f.rate / ED_SND_KHZ, NULL }, { 'd', f.bits, NULL }, { 'd', f.channels, NULL },
                            { 's', 0, edsn.text[f.channels == 1 ? SK_ONE_CHANNEL : SK_CHANNELS] } };
    edArg_t const mp3[] = { { 'f', f.rate / ED_SND_KHZ, NULL }, { 'd', f.bits, NULL },
                            { 's', 0, edsn.text[f.version == 1 ? SK_MPEG1 : SK_MPEG2] }, { 'd', f.layer, NULL } };
    Ed_ModFormat(out->format, sizeof(out->format), edsn.text[f.mp3 ? SK_FORMAT_MP3 : SK_FORMAT_WAV], f.mp3 ? mp3 : wav, 4);
}

void Ed_SoundPropsOpen(void) {
    w3sSound_t const *s = &Ed_SoundFile()->sounds[edsn.sel];
    cstring_t const name = s->name ? s->name : "";
    bool const prefixed = !strncmp(name, W3S_PREFIX, strlen(W3S_PREFIX));
    if (!W3_CopySound(s, &edsn.work)) return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for a sound's copy");
    snprintf(edsn.var, sizeof(edsn.var), "%s", name + (prefixed ? strlen(W3S_PREFIX) : 0));
    FOR_LOOP(i, ED_SND_NUMS) {
        void const *at = (uint8_t const *)s + ed_snd_nums[i].offset;
        edsn.num[i][0] = '\0';
        if (ed_snd_nums[i].real && *(float const *)at != W3S_UNSET_F) snprintf(edsn.num[i], ED_SND_NUM, "%g", *(float const *)at);
        if (!ed_snd_nums[i].real && *(int32_t const *)at != W3S_UNSET) snprintf(edsn.num[i], ED_SND_NUM, "%d", *(int32_t const *)at);
    }
    Ed_SoundDescribe(s->path ? s->path : "", &edsn.info);
    edsn.dialog = SND_PROPS, ed.dialog = DLG_MODULE, edsn.focus = true;
}

/* OK: the copy with the fields as typed replaces the sound. A variable another sound has is refused with World
 * Editor's error; a new one goes to the regions that play the sound. */
static void Ed_SpOK(void) {
    w3sFile_t *w3s = Ed_SoundFile();
    w3sSound_t *s = &w3s->sounds[edsn.sel];
    char name[W3S_NAME], err[ED_MOD_TEXT];
    W3_VarName(W3S_PREFIX, edsn.var, name, sizeof(name));
    if (!edsn.var[0]) snprintf(name, sizeof(name), "%s", s->name);
    if (!W3_SoundNameFree(w3s, name, edsn.sel)) {
        Ed_ModFormat(err, sizeof(err), edsn.text[SK_ERR_EXISTS], (edArg_t[]){ { 's', 0, edsn.var } }, 1);
        return Ed_ModSay(err, name);
    }
    char *put = W3_StrDup(name);
    if (!put || !Ed_FilesBegin((cstring_t[]){ "war3map.w3s", "war3map.w3r" }, 2)) return free(put);
    FOR_LOOP(i, ED_SND_NUMS) {
        void *at = (uint8_t *)&edsn.work + ed_snd_nums[i].offset;
        if (ed_snd_nums[i].real) *(float *)at = edsn.num[i][0] ? (float)atof(edsn.num[i]) : W3S_UNSET_F;
        else *(int32_t *)at = edsn.num[i][0] ? atoi(edsn.num[i]) : W3S_UNSET;
    }
    if (strcmp(s->name, name)) W3_SoundRegions(ed.doc.place[LAYER_REGIONS], s->name, name);
    free(edsn.work.name), edsn.work.name = put;
    W3_ReleaseSound(s);
    *s = edsn.work, edsn.work = (w3sSound_t){ 0 };
    Ed_FilesEnd(S_MENU_MODULE_SOUND);
    Ed_SoundDone();
}

static struct nk_rect Ed_SpPart(edSndPart_t p) {
    edRect_t const *r = &edsn.parts[p];
    return nk_rect((float)r->x, (float)r->y, (float)r->w, (float)r->h);
}

static void Ed_SpLabel(edSndPart_t p, cstring_t text) {
    struct nk_rect const r = Ed_SpPart(p);
    Ed_Put(r.x, r.y, r.w, r.h);
    nk_label(ed.nk, text, NK_TEXT_LEFT);
}

/* A check box of one of the sound's flags: the layout gives its place, it reaches to the dialog's right edge. */
static void Ed_SpCheck(edSndPart_t p, edSndKey_t text, uint32_t flag) {
    struct nk_rect const r = Ed_SpPart(p);
    nk_bool on = (edsn.work.flags & flag) != 0;
    Ed_Put(r.x, r.y, (float)edsn.parts[SP_DLG].w - 2 * r.x, (float)ed.lay[LAY_LABEL].height);
    nk_checkbox_label(ed.nk, edsn.text[text], &on);
    edsn.work.flags = on ? edsn.work.flags | flag : edsn.work.flags & ~flag;
}

/* The options, numbers and menus a sound has and music has not. The layout gives a number field its width alone:
 * it is as high as the variable's field. Stop when out of range and the distances are a 3D sound's. */
static void Ed_SpSound(void) {
    struct nk_context *nk = ed.nk;
    cstring_t eax[ED_SND_EAX], channels[ED_SND_CHANNELS];
    uint32_t effect = 0;
    Ed_SpLabel(SP_OPTIONS_LABEL, edsn.text[SK_P_OPTIONS]);
    Ed_SpCheck(SP_LOOP, SK_P_LOOPING, W3S_LOOPING), Ed_SpCheck(SP_THREED, SK_P_3D, W3S_3D);
    bool const flat = !(edsn.work.flags & W3S_3D);
    if (flat) Ed_Grey(true);
    Ed_SpCheck(SP_STOPOOR, SK_P_STOPOOR, W3S_STOP);
    if (flat) Ed_Grey(false);
    FOR_LOOP(i, ED_SND_NUMS) {
        struct nk_rect const r = Ed_SpPart(ed_snd_nums[i].part);
        bool const grey = flat && ed_snd_nums[i].dist;
        if (grey) Ed_Grey(true);
        Ed_SpLabel(ed_snd_nums[i].label, edsn.text[ed_snd_nums[i].text]);
        Ed_Put(r.x, r.y, r.w, (float)edsn.parts[SP_VAR].h);
        nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD, edsn.num[i], ED_SND_NUM, nk_filter_float);
        if (grey) Ed_Grey(false);
    }
    FOR_LOOP(i, ED_SND_EAX) {
        eax[i] = edsn.text[SK_EAX_0 + i];
        if (!strcmp(edsn.work.eax, ed_snd_eax[i])) effect = i;
    }
    FOR_LOOP(i, ED_SND_CHANNELS) channels[i] = edsn.text[SK_CHANNEL_0 + i];
    Ed_SpLabel(SP_EFFECT_LABEL, edsn.text[SK_P_EFFECT]), Ed_SpLabel(SP_CHANNEL_LABEL, edsn.text[SK_P_CHANNEL]);
    int32_t const channel = edsn.work.channel >= 0 && edsn.work.channel < ED_SND_CHANNELS ? edsn.work.channel : 0;
    int32_t const now = Ed_Combo(Ed_SpPart(SP_CHANNEL), channels, ED_SND_CHANNELS, (uint32_t)channel);
    int32_t const picked = Ed_Combo(Ed_SpPart(SP_EFFECT), eax, ED_SND_EAX, effect);
    char *put = picked >= 0 ? W3_StrDup(ed_snd_eax[picked]) : NULL;
    if (now >= 0) edsn.work.channel = now;
    if (put) free(edsn.work.eax), edsn.work.eax = put;
}

void Ed_SoundPropsDialog(void) {
    bool const music = edsn.work.flags & W3S_MUSIC;
    struct nk_rect const dlg = Ed_SpPart(music ? SP_MUSIC_DLG : SP_DLG);
    cstring_t const path = edsn.work.path, slash = strrchr(path, '\\');
    bool const shown = Ed_DialogBegin("soundprops", edsn.text[SK_PROPS], dlg.w, dlg.h);
    if (shown) {
        Ed_SpLabel(SP_FILE_LABEL, edsn.text[SK_P_FILE]), Ed_SpLabel(SP_FILE, slash ? slash + 1 : path);
        Ed_SpLabel(SP_PATH_LABEL, edsn.text[SK_P_PATH]), Ed_SpLabel(SP_PATH, path);
        Ed_SpLabel(SP_FORMAT_LABEL, edsn.text[SK_P_FORMAT]), Ed_SpLabel(SP_FORMAT, edsn.info.format);
        Ed_SpLabel(SP_LENGTH_LABEL, edsn.text[SK_P_LENGTH]), Ed_SpLabel(SP_LENGTH, edsn.info.length);
        Ed_SpLabel(SP_VAR_LABEL, edsn.text[SK_P_VARIABLE]);
        bool const enter = Ed_ModField(Ed_SpPart(SP_VAR), edsn.var, sizeof(edsn.var), &edsn.focus);
        if (!music) Ed_SpSound();
        int const hit = Ed_Buttons(dlg.w, dlg.h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (hit == 0 || (enter && hit < 0)) Ed_SpOK();
        else if (hit == 1) Ed_SoundDone();
    }
    Ed_DialogEnd(shown);
}
