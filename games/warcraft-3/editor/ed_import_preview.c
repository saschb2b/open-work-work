/*
 * ed_import_preview.c - the Import Manager's preview of the chosen file (ed_import_preview.h,
 * docs/editor/import-preview.md). The renderer and the mixer read the map's files through the editor's overlay
 * (ed_assets.c), so an image is drawn and a sound is played by its path in the archive, imports not yet saved among
 * them. The texts are the editor's own (UI\OpenWorkWorkEditStrings.txt) but for the sound's, which are the Sound
 * Editor's (Play, Stop, [SoundPropsDialog]'s Format and Length).
 */
#include "ed_import_preview.h"
#include "ed_model_view.h"
#include "ed_ownstr.h"
#include "ed_sound.h"
#include "games/warcraft-3/common/w3_imports.h"

/* The texts, keys of UI\OpenWorkWorkEditStrings.txt. */
typedef enum { IV_PICK, IV_NONE, IV_SIZE, IV_COUNT } edImpvString_t;

static cstring_t const ed_impv_keys[IV_COUNT] = {
    [IV_PICK] = "OWWSTRING_IMPORTPREVIEW_PICK",
    [IV_NONE] = "OWWSTRING_IMPORTPREVIEW_NONE",
    [IV_SIZE] = "OWWSTRING_IMPORTPREVIEW_SIZE",
};

static struct {
    char text[IV_COUNT][ED_MAX_STRING];
    char sound[W3_IMPORT_PATH]; /* the sound info describes, "": none read */
    edSoundInfo_t info;
} edpv;

void Ed_ImportPreviewLoad(void) { Ed_OwnStrings(ed_impv_keys, IV_COUNT, edpv.text), Ed_ModelViewLoad(); }
void Ed_ImportPreviewForget(void) { edpv.sound[0] = '\0'; }

/* An image: as large as the strip is high, its sides as the texture's, and its size in pixels beside it. */
static void Ed_ImpvImage(cstring_t name, float side) {
    struct nk_context *nk = ed.nk;
    struct nk_rect r;
    char line[ED_MOD_TEXT];
    texture_t *tex = ed.re->LoadTexture(name);
    size2_t const size = ed.re->GetTextureSize(tex);
    float const big = (float)MAX(MAX(size.width, size.height), 1), w = side * (float)size.width / big, h = side * (float)size.height / big;
    nk_layout_row_template_begin(nk, side);
    nk_layout_row_template_push_static(nk, side);
    nk_layout_row_template_push_dynamic(nk);
    nk_layout_row_template_end(nk);
    if (nk_widget(&r, nk)) {
        struct nk_image const img = nk_image_id((int)ed.re->GetTextureGLName(tex));
        nk_draw_image(nk_window_get_canvas(nk), nk_rect(r.x + (side - w) / 2, r.y + (side - h) / 2, w, h), &img, nk_rgb(255, 255, 255));
    }
    Ed_ModFormat(line, sizeof(line), edpv.text[IV_SIZE], (edArg_t[]){ { 'd', size.width, NULL }, { 'd', size.height, NULL } }, 2);
    nk_label(nk, line, NK_TEXT_LEFT);
}

/* A model: turning in a square as large as the strip is high (ed_model_view.c), or a line that it does not load. */
static void Ed_ImpvModel(cstring_t name, float side) {
    struct nk_rect r;
    nk_layout_row_static(ed.nk, side, (int)side, 1);
    if (nk_widget(&r, ed.nk)) Ed_ModelView(ED_MV_IMPORT, name, r);
}

/* A sound: Play and Stop as the Sound Editor's, its format and length read once for each file chosen. */
static void Ed_ImpvSound(cstring_t name, float row) {
    struct nk_context *nk = ed.nk;
    char line[2 * ED_MOD_TEXT];
    if (strcmp(edpv.sound, name)) snprintf(edpv.sound, sizeof(edpv.sound), "%s", name), Ed_SoundDescribe(name, &edpv.info);
    /* each button as wide as the wider of the two words and the padding a button gives its text on either side */
    float const pad = 2 * (nk->style.button.padding.x + nk->style.button.border + nk->style.button.rounding);
    nk_layout_row_static(nk, row, (int)(MAX(Ed_TextWidth(edsn.text[SK_PLAY]), Ed_TextWidth(edsn.text[SK_STOP])) + pad), 2);
    if (nk_button_label(nk, edsn.text[SK_PLAY])) ed.ei.PlaySound(name);
    if (nk_button_label(nk, edsn.text[SK_STOP])) ed.ei.StopSounds();
    nk_layout_row_dynamic(nk, row, 1);
    snprintf(line, sizeof(line), "%s %s", edsn.text[SK_P_FORMAT], edpv.info.format), nk_label(nk, line, NK_TEXT_LEFT);
    snprintf(line, sizeof(line), "%s %s", edsn.text[SK_P_LENGTH], edpv.info.length), nk_label(nk, line, NK_TEXT_LEFT);
}

void Ed_ImportPreview(cstring_t name, edImpView_t view, float h) {
    struct nk_context *nk = ed.nk;
    float const row = (float)ed.lay[LAY_LABEL].height;
    nk_layout_row_dynamic(nk, h, 1);
    if (!nk_group_begin(nk, "importpreview", NK_WINDOW_BORDER | NK_WINDOW_NO_SCROLLBAR)) return;
    /* the group's own padding and its border off the strip's height: the thumbnail fills the rest */
    float const side = MAX(h - 2 * nk->style.window.group_padding.y - 2 * nk->style.window.group_border, row);
    if (name && view == IMPV_IMAGE) Ed_ImpvImage(name, side);
    else if (name && view == IMPV_SOUND) Ed_ImpvSound(name, row);
    else if (name && view == IMPV_MODEL) Ed_ImpvModel(name, side);
    else nk_layout_row_dynamic(nk, row, 1), nk_label(nk, edpv.text[name ? IV_NONE : IV_PICK], NK_TEXT_LEFT);
    nk_group_end(nk);
}
