/*
 * ed_import_dis.c - the disabled icon an imported command button icon lacks (ed_import_dis.h,
 * docs/editor/disabled-icons.md). World Editor 1.29.2 makes none; modders make DISBTN art by hand in an image tool.
 * Here a toast offers it after an import, as one button, and the art is made as retail's is: every pair of
 * ReplaceableTextures\CommandButtons\BTN*.blp and CommandButtonsDisabled\DISBTN*.blp measured keeps 60 percent of
 * a pixel's colour around its luma, at 0.49 of its brightness, black at the bevel and ramping up over the next pixels.
 */
#include "ed_import_dis.h"
#include "ed_batch.h"
#include "ed_import.h"
#include "ed_ownstr.h"
#include "editor/edp.h"

#define ED_DIS_MAX 32           // icons one offer holds; a folder of more is offered its first ones, the rest logged
#define ED_DIS_SCALE 0.49f      // brightness of retail's DISBTN against its BTN, fitted over eight 1.29.2 pairs
#define ED_DIS_COLOUR 0.6f      // share of a pixel's colour kept around its luma; the rest of retail's DISBTN is grey
#define ED_DIS_EDGE 2.75f       // pixels from a 64-pixel icon's edge that stay black: retail blacks out the bevel
#define ED_DIS_RAMP 7.5f        // pixels after the black over which the brightness ramps up to ED_DIS_SCALE
#define ED_DIS_ICON 64.0f       // pixels; a retail icon's side, the size ED_DIS_EDGE and ED_DIS_RAMP are measured at
#define ED_DIS_QUALITY 80       // IJG JPEG quality; the quantization tables of every retail BTN and DISBTN measured
#define ED_DIS_SKINS "UI\\war3skins.txt"

/* The editor's own texts: the offer, its button, what was made. */
typedef enum { DS_OFFER, DS_MAKE, DS_DONE, DS_COUNT } edDisText_t;

static cstring_t const ed_dis_keys[DS_COUNT] = {
    [DS_OFFER] = "OWWSTRING_DISBTN_OFFER",
    [DS_MAKE] = "OWWSTRING_DISBTN_MAKE",
    [DS_DONE] = "OWWSTRING_DISBTN_DONE",
};

/* The art path war3skins.txt gives, the icons the toast on screen offers (its Edp_ToastAction id, 0 none). */
static struct {
    char text[DS_COUNT][ED_MAX_STRING], prefix[W3_IMPORT_PATH];
    char icons[ED_DIS_MAX][W3_IMPORT_PATH];
    uint32_t count, toast;
} eddis;

void Ed_ImportDisLoad(void) {
    char *text = Ed_ReadText(ED_DIS_SKINS);
    stbIniCache_t ini = { 0 };
    cstring_t const path = text && Stb_IniCacheLoadBuffer(&ini, text) ? Stb_IniCacheFind(&ini, "Default", "CommandButtonDisabledArtPath") : NULL;
    Ed_OwnStrings(ed_dis_keys, DS_COUNT, eddis.text);
    snprintf(eddis.prefix, sizeof(eddis.prefix), "%s", path ? path : "");
    if (!path) fprintf(stderr, "editor: %s has no CommandButtonDisabledArtPath in [Default]; no disabled icons offered\n", ED_DIS_SKINS);
    Stb_IniCacheFree(&ini), free(text);
    eddis.count = eddis.toast = 0;
}

static cstring_t Ed_DisBase(cstring_t path) {
    cstring_t const back = strrchr(path, '\\');
    return back ? back + 1 : path;
}

bool Ed_ImportDisPath(cstring_t icon, char *out, size_t size) {
    return *eddis.prefix && snprintf(out, size, "%sDIS%s", eddis.prefix, Ed_DisBase(icon)) < (int)size;
}

void Ed_ImportDisImage(w3Image_t *img) {
    float const unit = ED_DIS_ICON / (float)MAX(MIN(img->width, img->height), 1u);
    FOR_LOOP(y, img->height) FOR_LOOP(x, img->width) {
        uint8_t *p = &img->rgba[(y * img->width + x) * 4];
        uint32_t const edge = MIN(MIN(x, y), MIN(img->width - 1 - x, img->height - 1 - y));
        float const ramp = MIN(MAX(((float)edge * unit - ED_DIS_EDGE) / ED_DIS_RAMP, 0.0f), 1.0f);
        float const luma = 0.299f * p[0] + 0.587f * p[1] + 0.114f * p[2]; /* Rec. 601, as the fit used */
        FOR_LOOP(c, 3) p[c] = (uint8_t)(ramp * ED_DIS_SCALE * (ED_DIS_COLOUR * p[c] + (1.0f - ED_DIS_COLOUR) * luma) + 0.5f);
    }
}

/* One icon's disabled art into the map at its path; false, logged, when the icon is gone or does not read. */
static bool Ed_DisMake(cstring_t icon) {
    char dis[W3_IMPORT_PATH], err[160];
    uint8_t *blp = NULL;
    uint32_t size = 0;
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, icon);
    w3Image_t *img = f ? W3_ReadBLP(f->bytes, ARRAY_COUNT(f->bytes), err, sizeof(err)) : NULL;
    if (!f) return fprintf(stderr, "editor: %s left the map; no disabled icon made\n", icon), false;
    if (!img) return fprintf(stderr, "editor: %s does not read as a BLP (%s); no disabled icon made\n", icon, err), false;
    Ed_ImportDisImage(img);
    bool ok = Ed_ImportDisPath(icon, dis, sizeof(dis)) && W3_WriteBLPJpeg(img, ED_DIS_QUALITY, &blp, &size);
    if (!ok) fprintf(stderr, "editor: the disabled icon of %s does not encode\n", icon);
    ok = ok && Ed_ImportAdd(dis, true, blp, size);
    return free(img), free(blp), ok;
}

/* The toast's button: every offered icon's disabled art, one edit. */
static void Ed_DisAct(uint32_t act, void *user) {
    uint32_t made = 0;
    (void)act, (void)user, eddis.toast = 0;
    if (!ed.doc.open) return (void)(eddis.count = 0);
    Ed_BatchBegin();
    FOR_LOOP(i, eddis.count) made += Ed_DisMake(eddis.icons[i]);
    Ed_BatchClose();
    Ed_ModFormat(ed.status, sizeof(ed.status), eddis.text[DS_DONE], (edArg_t[]){ { 'd', made, NULL }, { 's', 0, eddis.prefix } }, 2);
    fprintf(stderr, "editor: %s\n", ed.status);
    if (made) Edp_Toast(made == eddis.count ? EDP_TOAST_SUCCESS : EDP_TOAST_WARNING, ed.status);
    eddis.count = 0;
}

void Ed_ImportDisNote(cstring_t name) {
    char dis[W3_IMPORT_PATH], msg[ED_MAX_STRING];
    cstring_t const base = Ed_DisBase(name);
    size_t const n = strlen(base);
    if (strncasecmp(base, "BTN", 3) || n < 8 || strcasecmp(base + n - 4, ".blp")) return; /* BTN, a name, .blp */
    if (!Ed_ImportDisPath(name, dis, sizeof(dis)) || W3Map_Find(&ed.doc.map, dis)) return;
    if (!Edp_ToastShown(eddis.toast)) eddis.count = 0; /* the last offer went unanswered */
    FOR_LOOP(i, eddis.count) if (!strcasecmp(eddis.icons[i], name)) return;
    if (eddis.count == ED_DIS_MAX) return (void)fprintf(stderr, "editor: %s is past the %u icons one offer holds; make its disabled icon by importing it alone\n", name, ED_DIS_MAX);
    snprintf(eddis.icons[eddis.count++], W3_IMPORT_PATH, "%s", name);
    Ed_ModFormat(msg, sizeof(msg), eddis.text[DS_OFFER], (edArg_t[]){ { 'd', eddis.count, NULL } }, 1);
    Edp_ToastDismiss(eddis.toast);
    eddis.toast = Edp_ToastAction(&(edpToastAct_t){ .kind = EDP_TOAST_INFO, .msg = msg, .acts = { eddis.text[DS_MAKE] }, .fn = Ed_DisAct });
}
