/*
 * ed_melee.c - war3map.w3i's melee flag as World Editor 1.29.2 keeps it (docs/editor/melee.md). World Editor judges
 * the map while it is edited: its status bar says whether it is a melee map (WESTRING_STAT_MELEE) and an edit that
 * ends it warns with the reason (WESTRING_WARNING_NOLONGERMELEE, WESTRING_NOTMELEE_*). The rule itself is
 * w3_melee.c's, measured against every map of the install (maptool -melee). The warning's toast, the Inspector's
 * line and the What changes? dialog are ed_meleetoast.c's.
 */
#include "ed_local.h"
#include "ed_melee.h"
#include "ed_meleetoast.h"
#include "ed_changes.h"
#include "games/warcraft-3/common/w3_melee.h"
#include "common/mapinfo.h"

enum { M_TEXTS = MELEE_REASONS + W3_NM_COUNT };

/* What World Editor's data gives: the texts (the reasons after the four others) and the default triggers; triggers is
 * false when UI\TriggerData.txt has none, and a map's war3map.wtg then counts as the default (logged at load). why
 * is the rule's verdict on the open map at revision rev (Ed_Rev), what the Inspector shows without asking each frame. */
static struct {
    char text[M_TEXTS][ED_MAX_STRING];
    w3DefTriggers_t def;
    bool triggers;
    uint32_t why, rev;
} edm;

static cstring_t const ed_melee_keys[MELEE_REASONS] = {
    [MELEE_STAT] = "WESTRING_STAT_MELEE",
    [MELEE_YES] = "WESTRING_YES",
    [MELEE_NO] = "WESTRING_NO",
    [MELEE_WARNING] = "WESTRING_WARNING_NOLONGERMELEE",
};

void Ed_LoadMelee(stbIniCache_t const *ini) {
    char *text = Ed_ReadText("UI\\TriggerData.txt");
    stbIniCache_t data = { 0 };
    FOR_LOOP(i, MELEE_REASONS) Ed_Resolve(ini, ed_melee_keys[i], edm.text[i]);
    FOR_LOOP(i, W3_NM_COUNT) Ed_Resolve(ini, w3_notmelee_keys[i], edm.text[MELEE_REASONS + i]);
    edm.triggers = text && Stb_IniCacheLoadBuffer(&data, text) && W3_LoadDefaultTriggers(&data, &edm.def);
    if (!edm.triggers) fprintf(stderr, "editor: no default triggers: a map's war3map.wtg is not judged as custom\n");
    Stb_IniCacheFree(&data), free(text);
}

cstring_t Ed_MeleeText(uint32_t which) { return which < M_TEXTS ? edm.text[which] : ""; }

static uint32_t Ed_MeleeJudge(void) {
    edm.rev = Ed_Rev(), edm.why = W3_NotMelee(&ed.doc.map, edm.triggers ? &edm.def : NULL);
    return edm.why;
}

uint32_t Ed_MeleeWhy(void) { return !ed.doc.open ? 0 : edm.rev == Ed_Rev() ? edm.why : Ed_MeleeJudge(); }

void Ed_MeleeToggle(void) {
    if (ed.doc.w3i) ed.doc.w3i->flags ^= melee_map;
}

/* World Editor's message box listing every reason is the toast's What changes? dialog; the status bar has the first
 * reason, the log all of them. */
void Ed_MeleeSync(void) {
    edDoc_t *doc = &ed.doc;
    if (!doc->open || !doc->w3i || !doc->done) return;
    uint32_t const why = Ed_MeleeJudge();
    if (!(doc->w3i->flags & melee_map) == !!why) return;
    Ed_MeleeToggle(), doc->history[doc->done - 1].melee ^= true;
    if (!why) return;
    FOR_LOOP(i, W3_NM_COUNT) if (why & 1u << i) fprintf(stderr, "editor: %s %s\n", edm.text[MELEE_WARNING], edm.text[MELEE_REASONS + i]);
    FOR_LOOP(i, W3_NM_COUNT) {
        if (!(why & 1u << i)) continue;
        /* after what the edit itself said (the Scenario dialog's WESTRING_CUSTOMSCRIPT), which stays readable */
        size_t const had = strlen(ed.status);
        snprintf(ed.status + had, sizeof(ed.status) - had, had ? "   %s %s" : "%s %s", edm.text[MELEE_WARNING], edm.text[MELEE_REASONS + i]);
        Ed_MeleeEnded(edm.text[MELEE_REASONS + i]);
        break;
    }
}

void Ed_MeleeStatus(char *out, size_t size) {
    w3iFile_t const *w = ed.doc.w3i;
    if (!w) { if (size) out[0] = '\0'; return; }
    snprintf(out, size, "%s: %s", edm.text[MELEE_STAT], edm.text[w->flags & melee_map ? MELEE_YES : MELEE_NO]);
}
