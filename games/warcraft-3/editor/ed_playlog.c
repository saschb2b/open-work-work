/*
 * ed_playlog.c - the Play tab: the test game's output as rows (ed_playlog.h). A line is sorted by what it holds
 * (ed_play_marks, the first that matches): the game's DisplayText line (W3_TEST_TEXT, g_test_map.c) shows the text
 * alone, a JASS VM error (jdo.c's "JASS runtime error: ", the parser's) is marked JASS, the rest by the words error
 * and warning, else plain log. A line naming a trigger's function (Trig_<name>_..., as World Editor's script names
 * them) links to that trigger.
 */
#include "ed_playlog.h"
#include "ed_local.h"
#include "ed_scripterr.h"
#include "ed_trigger_local.h"
#include "ed_trigrefs.h"
#include "ed_workspace.h"
#include "games/warcraft-3/common/w3_jassgen_local.h" /* W3_VarName: a trigger's Trig_ name as the script writes it */
#include "games/warcraft-3/common/w3_testmap.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define ED_PLAY_TAG 48.0f // pixels; a row's tag column, "JASS" and "TEXT" at the UI font

/* What a row is, its tag and colour: the game's log, a map script's text, a warning, an error, a JASS VM error. */
typedef enum { PL_LOG, PL_TEXT, PL_WARN, PL_ERROR, PL_JASS, PL_COUNT } edPlayKind_t;

static cstring_t const ed_play_tags[PL_COUNT] = { "LOG", "TEXT", "WARN", "ERR", "JASS" };

/* The first match sorts a line; a DisplayText line's mark is its start and goes, the others stay in the text. */
static struct {
    cstring_t needle;
    edPlayKind_t kind;
} const ed_play_marks[] = {
    { W3_TEST_TEXT, PL_TEXT },
    { "JASS runtime error", PL_JASS }, /* jdo.c's jass_default_error */
    { "JASS test FAILED", PL_JASS },
    { "Parser Error", PL_JASS },       /* jparser.c */
    { "error", PL_ERROR },
    { "Error", PL_ERROR },
    { "ERROR", PL_ERROR },
    { "warning", PL_WARN },
    { "Warning", PL_WARN },
    { "WARNING", PL_WARN },
};

/* One row: its kind, its text and the trigger it names (ED_PLACE_NONE for none). */
typedef struct {
    edPlayKind_t kind;
    int32_t trig;
    char text[ED_PLAY_LINE];
} edPlayRow_t;

static struct {
    edPlayRow_t rows[ED_PLAY_MAX];
    uint32_t count;
    char carry[ED_PLAY_LINE]; /* a line read up to the read's end, waiting for its newline */
    uint32_t len;
    bool running;             /* a test's output is still coming */
    bool errors;              /* the tab shows only JASS errors and errors */
    bool follow;              /* a row came: the list scrolls to its end, as a log view follows its newest line */
} edpl;

/* The trigger whose function the line names: the longest Trig_<name> followed by its function's _ or the name's end. */
static int32_t Ed_PlayTrigger(cstring_t line) {
    int32_t best = ED_PLACE_NONE;
    size_t most = 0;
    if (!strstr(line, "Trig_") || !Ed_TrigEnsure()) return ED_PLACE_NONE;
    for (cstring_t at = strstr(line, "Trig_"); at; at = strstr(at + 1, "Trig_")) FOR_LOOP(t, ARRAY_COUNT(edt.t.triggers)) {
        char var[ED_PLAY_LINE];
        W3_VarName("Trig_", edt.t.triggers[t].name, var, sizeof(var));
        size_t const n = strlen(var);
        bool const end = at[n] == '_' || !(isalnum((unsigned char)at[n]) || at[n] == '_');
        if (n > most && !strncmp(at, var, n) && end) best = (int32_t)t, most = n;
    }
    return best;
}

/* One line of the game's output as a row; the oldest row goes when the tab is full. */
static void Ed_PlayLine(cstring_t line) {
    edPlayRow_t row = { .kind = PL_LOG, .trig = ED_PLACE_NONE };
    cstring_t text = line;
    if (!*line) return;
    FOR_LOOP(i, sizeof(ed_play_marks) / sizeof(*ed_play_marks)) {
        if (!strstr(line, ed_play_marks[i].needle)) continue;
        row.kind = ed_play_marks[i].kind;
        if (row.kind == PL_TEXT && !strncmp(line, W3_TEST_TEXT, strlen(W3_TEST_TEXT))) text += strlen(W3_TEST_TEXT);
        break;
    }
    snprintf(row.text, sizeof(row.text), "%s", text);
    row.trig = Ed_PlayTrigger(line);
    if (edpl.count == ED_PLAY_MAX) memmove(edpl.rows, edpl.rows + 1, --edpl.count * sizeof(*edpl.rows));
    edpl.rows[edpl.count++] = row, edpl.follow = true;
}

/* Bytes of the game's output: each newline ends a line; a line longer than a row is cut into rows. */
static void Ed_PlayFeed(char const *buf, int size) {
    FOR_LOOP(i, (uint32_t)size) {
        char const c = buf[i];
        if (c == '\r') continue;
        if (c != '\n' && edpl.len + 1 < sizeof(edpl.carry)) {
            edpl.carry[edpl.len++] = c;
            continue;
        }
        edpl.carry[edpl.len] = '\0', Ed_PlayLine(edpl.carry), edpl.len = 0;
        if (c != '\n') edpl.carry[edpl.len++] = c;
    }
}

void Ed_PlayLogStart(cstring_t map) {
    char line[ED_PLAY_LINE];
    edpDock_t *dock = Ed_WorkspaceDock();
    edpl.count = edpl.len = 0, edpl.running = true;
    snprintf(line, sizeof(line), "%s: %s", Ed_Text(S_MENU_TESTMAP), map);
    Ed_PlayLine(line);
    Edp_DockSetOpen(dock, EDP_SLOT_BOTTOM, true), Edp_PanelActivate(dock, "wc3.play");
}

void Ed_PlayLogPump(void) {
    char buf[ED_PLAY_READ];
    int got = 0;
    for (uint32_t n = 0; edpl.running && n < ED_PLAY_READS && (got = ed.ei.GameLog(buf, sizeof(buf))) > 0; n++)
        Ed_PlayFeed(buf, got);
    if (!edpl.running || got >= 0) return;
    edpl.carry[edpl.len] = '\0', Ed_PlayLine(edpl.carry), edpl.len = 0;
    /* TODO: World Editor's strings have no line for a test game that ended */
    Ed_PlayLine("--- the test game ended ---");
    edpl.running = false;
}

static struct nk_color Ed_PlayColor(edPlayKind_t kind) {
    edpTheme_t const *t = Edp_Theme();
    return kind >= PL_ERROR ? t->danger : kind == PL_WARN ? t->warning : kind == PL_TEXT ? t->accent : t->text_muted;
}

/* One row: the tag in its kind's colour, then the text; a row naming a trigger opens it when clicked. */
static void Ed_PlayRow(edPlayRow_t const *r, float w) {
    struct nk_context *nk = ed.nk;
    nk_layout_row(nk, NK_STATIC, 20.0f, 2, (float[]){ ED_PLAY_TAG, MAX(120.0f, w - ED_PLAY_TAG - 12.0f) });
    nk_label_colored(nk, ed_play_tags[r->kind], NK_TEXT_LEFT, Ed_PlayColor(r->kind));
    if (r->trig == ED_PLACE_NONE) nk_label_colored(nk, r->text, NK_TEXT_LEFT, r->kind >= PL_ERROR ? Edp_Theme()->danger : Edp_Theme()->text);
    else if (nk_select_label(nk, r->text, NK_TEXT_LEFT, nk_false)) Ed_TrigGoto(r->trig, -1);
}

static void Ed_PlayPanelDraw(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds) {
    (void)panel;
    if (nk_begin(nk, "ed_play_panel", bounds, NK_WINDOW_NO_SCROLLBAR | Ed_BarFlags())) {
        nk_layout_row_static(nk, 22.0f, 64, 3);
        if (Edp_ButtonPill(nk, "All", !edpl.errors)) edpl.errors = false;
        if (Edp_ButtonPill(nk, "Errors", edpl.errors)) edpl.errors = true;
        if (nk_button_label(nk, "Clear")) edpl.count = 0;
        nk_layout_row_dynamic(nk, MAX(40.0f, bounds.h - 40.0f), 1);
        if (edpl.follow) nk_group_set_scroll(nk, "ed_play_rows", 0, ED_PLAY_MAX * 32), edpl.follow = false;
        if (nk_group_begin(nk, "ed_play_rows", NK_WINDOW_BORDER)) {
            float const w = nk_window_get_content_region(nk).w;
            if (!edpl.count) nk_layout_row_dynamic(nk, 20.0f, 1);
            if (!edpl.count) nk_label_colored(nk, Ed_Text(S_MENU_TESTMAP), NK_TEXT_LEFT, Edp_Theme()->text_muted);
            FOR_LOOP(i, edpl.count) if (!edpl.errors || edpl.rows[i].kind >= PL_ERROR) Ed_PlayRow(&edpl.rows[i], w);
            nk_group_end(nk);
        }
    }
    nk_end(nk);
}

void Ed_PlayLogRegister(edpDock_t *dock) {
    Edp_PanelRegister(dock, &(edpPanel_t){
        .id = "wc3.play", .title = "Play", .slot = EDP_SLOT_BOTTOM, .order = 2, .open = true, .draw = Ed_PlayPanelDraw,
    });
}
