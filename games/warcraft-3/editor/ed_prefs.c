/*
 * ed_prefs.c - World Editor's Preferences dialog (ed_prefs.h, docs/editor/preferences.md). World Editor 1.29.2 has
 * seven tabs (WESTRING_PREFTAB_*); the editor lists only the pages it has, so a page in the list always does
 * something, and Test Map is the one so far. Its four preferences apply as they change, with the page's Reset to
 * Defaults as the way back (an undo instead of an OK/Cancel question, the game-design skill's
 * guidance-and-feedback.md), and last as archived cvars, as World Editor keeps them in the registry.
 */
#include "ed_prefs.h"
#include "ed_local.h"
#include "games/warcraft-3/common/w3_testmap.h"
#include "games/warcraft-3/common/difficulty.h"
#include <stdio.h>
#include <string.h>

#define ED_PF_W 600.0f      // pixels; the dialog: the page list, then a label column and the widest row, Difficulty
#define ED_PF_H 230.0f      // pixels; the page's four rows, then Reset on OK's row along the bottom
#define ED_PF_LIST 136.0f   // pixels; the page list's width, "Text Colors" (WESTRING_PREFTAB_TRIGGERS) with room
#define ED_PF_GAP 12.0f     // pixels; around the page list and between it and the page
#define ED_PF_LABEL 150.0f  // pixels; a row's label column, "Kopierte Kartendatei" with room, so Difficulty's three fit in ED_PF_W
#define ED_PF_PILL 88.0f    // pixels; a difficulty's choice
#define ED_PF_FIELD 200.0f  // pixels; the profile's and the file name's fields
#define ED_PF_ROW 26.0f     // pixels; a row of the page
#define ED_PF_RESET 260.0f  // pixels; Reset Test Map Preferences to Defaults, the longest of World Editor's resets
#define ED_PF_NAME 64       // bytes; the profile's and the copy's names, past 1.29.2's 15-character profile names

/* World Editor's strings of the dialog: its title and page, the Test Map page's labels, the game's difficulties. */
typedef enum {
    PF_TITLE, PF_TESTMAP, PF_RESET,
    PF_DIFFICULTY, PF_PROFILE, PF_FIXEDSEED, PF_COPYFILE,
    PF_EASY, PF_NORMAL, PF_HARD, /* by gamedifficulty, WC3_CAMPAIGN_DIFFICULTY_* */
    PF_COUNT
} edPfText_t;

static cstring_t const ed_pf_keys[PF_COUNT] = {
    [PF_TITLE] = "WESTRING_PREFERENCES",
    [PF_TESTMAP] = "WESTRING_PREFTAB_TESTMAP",
    [PF_RESET] = "WESTRING_PREFTAB_TESTMAP_RESET",
    [PF_DIFFICULTY] = "WESTRING_PREFS_TESTMAPDIFFICULTY",
    [PF_PROFILE] = "WESTRING_PREFS_TESTMAPPROFILE",
    [PF_FIXEDSEED] = "WESTRING_PREFS_TESTMAPFIXEDSEED",
    [PF_COPYFILE] = "WESTRING_PREFS_TESTMAPCOPYFILE",
    [PF_EASY] = "WESTRING_GAMEDIFFICULTY_EASY",
    [PF_NORMAL] = "WESTRING_GAMEDIFFICULTY_NORMAL",
    [PF_HARD] = "WESTRING_GAMEDIFFICULTY_HARD",
};

static cstring_t const ed_pf_difficulties[] = { "0", "1", "2" }; /* gamedifficulty's numbers, Easy to Hard */

/* The Test Map preferences as the cvars hold them, their World Editor defaults, and the strings; the arguments point
 * into it. */
static struct {
    char text[PF_COUNT][ED_MAX_STRING];
    uint32_t difficulty;  /* WC3_CAMPAIGN_DIFFICULTY_* */
    nk_bool fixed;        /* Use Fixed Random Seed */
    char profile[ED_PF_NAME], copy[ED_PF_NAME];
} edpf;

/* A preference into its archived cvar, as the theme's toggle keeps its own (ed_workspace.c). The fields' filters keep
 * quotes and semicolons out of the values, so the command cannot be cut short. */
static void Ed_PfStore(cstring_t name, cstring_t value) {
    char cmd[ED_PF_NAME + 64];
    snprintf(cmd, sizeof(cmd), "seta %s \"%s\"\n", name, value);
    ed.ei.InsertText(cmd);
}

static void Ed_PfStoreAll(void) {
    Ed_PfStore("ed_test_difficulty", ed_pf_difficulties[edpf.difficulty]);
    Ed_PfStore("ed_test_fixedseed", edpf.fixed ? "1" : "0");
    Ed_PfStore("ed_test_profile", edpf.profile);
    Ed_PfStore("ed_test_copyfile", edpf.copy);
}

void Ed_LoadPrefs(stbIniCache_t const *strings) {
    FOR_LOOP(i, PF_COUNT) Ed_Resolve(strings, ed_pf_keys[i], edpf.text[i]);
    edpf.difficulty = (uint32_t)atoi(ed.ei.CvarString("ed_test_difficulty", "1"));
    if (edpf.difficulty > WC3_CAMPAIGN_DIFFICULTY_HARD) {
        fprintf(stderr, "editor: ed_test_difficulty %u is no difficulty (0 to 2); Test Map plays Normal\n", edpf.difficulty);
        edpf.difficulty = WC3_CAMPAIGN_DIFFICULTY_NORMAL;
    }
    edpf.fixed = atoi(ed.ei.CvarString("ed_test_fixedseed", "1")) != 0;
    snprintf(edpf.profile, sizeof(edpf.profile), "%s", ed.ei.CvarString("ed_test_profile", ""));
    snprintf(edpf.copy, sizeof(edpf.copy), "%s", ed.ei.CvarString("ed_test_copyfile", ""));
}

void Ed_PrefsOpen(void) { ed.dialog = DLG_PREFS; }

uint32_t Ed_PrefsTestArgs(cstring_t *out) {
    uint32_t n = 0;
    out[n++] = "+set", out[n++] = W3_TEST_DIFFICULTY, out[n++] = ed_pf_difficulties[edpf.difficulty];
    if (!edpf.fixed) out[n++] = "+set", out[n++] = W3_TEST_FIXEDSEED, out[n++] = "0";
    if (edpf.profile[0]) out[n++] = "+set", out[n++] = W3_TEST_PROFILE, out[n++] = edpf.profile;
    return n;
}

bool Ed_PrefsTestName(cstring_t base, char *out, size_t size) {
    cstring_t const ext = strrchr(base, '.');
    int const n = edpf.copy[0] ? snprintf(out, size, "%s%s", edpf.copy, ext ? ext : "") : snprintf(out, size, "%s", base);
    return n >= 0 && (size_t)n < size;
}

/* A profile's character: not a quote or a semicolon, which would end the cvar's command (Ed_PfStore). */
static nk_bool Ed_PfProfileChar(struct nk_text_edit const *box, nk_rune c) {
    (void)box;
    return c >= ' ' && c != '"' && c != ';';
}

/* A file name's character: neither the profile's refusals nor one Windows refuses in a name, a folder's included. */
static nk_bool Ed_PfFileChar(struct nk_text_edit const *box, nk_rune c) {
    return Ed_PfProfileChar(box, c) && !strchr("\\/:*?<>|", (int)c);
}

/* A label and its field on the page's row at y; true when the field changed. */
static bool Ed_PfField(float x, float y, edPfText_t label, char *value, nk_plugin_filter filter) {
    char before[ED_PF_NAME];
    snprintf(before, sizeof(before), "%s", value);
    Ed_Put(x, y + 4.0f, ED_PF_LABEL, ED_PF_ROW - 8.0f), nk_label(ed.nk, edpf.text[label], NK_TEXT_LEFT);
    Ed_Put(x + ED_PF_LABEL, y, ED_PF_FIELD, ED_PF_ROW - 4.0f);
    nk_edit_string_zero_terminated(ed.nk, NK_EDIT_FIELD, value, ED_PF_NAME, filter);
    return strcmp(before, value) != 0;
}

/* The Test Map page right of the list: Difficulty Level's three choices, the profile, the fixed seed, the copy. */
static void Ed_PfTestMap(float x) {
    struct nk_context *nk = ed.nk;
    float y = ED_PF_GAP;
    Ed_Put(x, y + 4.0f, ED_PF_LABEL, ED_PF_ROW - 8.0f), nk_label(nk, edpf.text[PF_DIFFICULTY], NK_TEXT_LEFT);
    FOR_LOOP(d, WC3_CAMPAIGN_DIFFICULTY_HARD + 1) {
        Ed_Put(x + ED_PF_LABEL + (float)d * (ED_PF_PILL + 4.0f), y, ED_PF_PILL, ED_PF_ROW - 4.0f);
        if (Edp_ButtonPill(nk, edpf.text[PF_EASY + d], edpf.difficulty == d) && edpf.difficulty != d)
            edpf.difficulty = d, Ed_PfStore("ed_test_difficulty", ed_pf_difficulties[d]);
    }
    if (Ed_PfField(x, y += ED_PF_ROW + 6.0f, PF_PROFILE, edpf.profile, Ed_PfProfileChar))
        Ed_PfStore("ed_test_profile", edpf.profile);
    Ed_Put(x, y += ED_PF_ROW + 6.0f, ED_PF_LABEL + ED_PF_FIELD, ED_PF_ROW - 4.0f);
    if (nk_checkbox_label(nk, edpf.text[PF_FIXEDSEED], &edpf.fixed)) Ed_PfStore("ed_test_fixedseed", edpf.fixed ? "1" : "0");
    if (Ed_PfField(x, y += ED_PF_ROW + 6.0f, PF_COPYFILE, edpf.copy, Ed_PfFileChar)) Ed_PfStore("ed_test_copyfile", edpf.copy);
    edLayout_t const *b = &ed.lay[LAY_BUTTONS]; /* on OK's row, as Ed_Buttons puts it */
    Ed_Put(x, ED_PF_H - (float)b->right[1], ED_PF_RESET, (float)b->okc[1]);
    if (nk_button_label(nk, edpf.text[PF_RESET])) {
        edpf.difficulty = WC3_CAMPAIGN_DIFFICULTY_NORMAL, edpf.fixed = true, edpf.profile[0] = edpf.copy[0] = '\0';
        Ed_PfStoreAll();
    }
}

void Ed_PrefsFrame(void) {
    bool const shown = Ed_DialogBegin("prefs", edpf.text[PF_TITLE], ED_PF_W, ED_PF_H);
    if (shown) {
        Ed_Put(ED_PF_GAP, ED_PF_GAP, ED_PF_LIST, ED_PF_ROW - 4.0f);
        Edp_ButtonPill(ed.nk, edpf.text[PF_TESTMAP], true); /* the one page: chosen */
        Ed_PfTestMap(ED_PF_LIST + 2 * ED_PF_GAP);
        if (Ed_Buttons(ED_PF_W, ED_PF_H, (edString_t[]){ S_OK }, 1) >= 0) ed.dialog = DLG_NONE;
    }
    Ed_DialogEnd(shown);
}
