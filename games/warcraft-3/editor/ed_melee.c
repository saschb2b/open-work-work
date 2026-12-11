/*
 * ed_melee.c - war3map.w3i's melee flag as World Editor 1.29.2 keeps it (docs/editor/melee.md). World Editor judges
 * the map while it is edited: its status bar says whether it is a melee map (WESTRING_STAT_MELEE) and an edit that
 * ends it warns with the reason (WESTRING_WARNING_NOLONGERMELEE, WESTRING_NOTMELEE_*). The rule itself is
 * w3_melee.c's, measured against every map of the install (maptool -melee).
 */
#include "ed_local.h"
#include "ed_melee.h"
#include "games/warcraft-3/common/w3_melee.h"
#include "common/mapinfo.h"

enum { M_STAT, M_YES, M_NO, M_WARNING, M_REASONS, M_TEXTS = M_REASONS + W3_NM_COUNT };

/* What World Editor's data gives: the texts (the reasons after the four others) and the default triggers; triggers is
 * false when UI\TriggerData.txt has none, and a map's war3map.wtg then counts as the default (logged at load). */
static struct {
    char text[M_TEXTS][ED_MAX_STRING];
    w3DefTriggers_t def;
    bool triggers;
} edm;

static cstring_t const ed_melee_keys[M_REASONS] = {
    [M_STAT] = "WESTRING_STAT_MELEE",
    [M_YES] = "WESTRING_YES",
    [M_NO] = "WESTRING_NO",
    [M_WARNING] = "WESTRING_WARNING_NOLONGERMELEE",
};

void Ed_LoadMelee(stbIniCache_t const *ini) {
    char *text = Ed_ReadText("UI\\TriggerData.txt");
    stbIniCache_t data = { 0 };
    FOR_LOOP(i, M_REASONS) Ed_Resolve(ini, ed_melee_keys[i], edm.text[i]);
    FOR_LOOP(i, W3_NM_COUNT) Ed_Resolve(ini, w3_notmelee_keys[i], edm.text[M_REASONS + i]);
    edm.triggers = text && Stb_IniCacheLoadBuffer(&data, text) && W3_LoadDefaultTriggers(&data, &edm.def);
    if (!edm.triggers) fprintf(stderr, "editor: no default triggers: a map's war3map.wtg is not judged as custom\n");
    Stb_IniCacheFree(&data), free(text);
}

void Ed_MeleeToggle(void) {
    if (ed.doc.w3i) ed.doc.w3i->flags ^= melee_map;
}

/* TODO: World Editor shows the warning in a message box that lists every reason; the status bar has the first, the
 * log all of them. */
void Ed_MeleeSync(void) {
    edDoc_t *doc = &ed.doc;
    if (!doc->open || !doc->w3i || !doc->done) return;
    uint32_t const why = W3_NotMelee(&doc->map, edm.triggers ? &edm.def : NULL);
    if (!(doc->w3i->flags & melee_map) == !!why) return;
    Ed_MeleeToggle(), doc->history[doc->done - 1].melee ^= true;
    if (!why) return;
    FOR_LOOP(i, W3_NM_COUNT) if (why & 1u << i) fprintf(stderr, "editor: %s %s\n", edm.text[M_WARNING], edm.text[M_REASONS + i]);
    FOR_LOOP(i, W3_NM_COUNT) {
        if (!(why & 1u << i)) continue;
        /* after what the edit itself said (the Scenario dialog's WESTRING_CUSTOMSCRIPT), which stays readable */
        size_t const had = strlen(ed.status);
        snprintf(ed.status + had, sizeof(ed.status) - had, had ? "   %s %s" : "%s %s", edm.text[M_WARNING], edm.text[M_REASONS + i]);
        break;
    }
}

void Ed_MeleeStatus(char *out, size_t size) {
    w3iFile_t const *w = ed.doc.w3i;
    if (!w) { if (size) out[0] = '\0'; return; }
    snprintf(out, size, "%s: %s", edm.text[M_STAT], edm.text[w->flags & melee_map ? M_YES : M_NO]);
}
