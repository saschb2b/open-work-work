/*
 * ed_console.c - diagnostics console panel in the bottom dock drawer (ed_console.h).
 */
#include "ed_console.h"
#include "ed_local.h"
#include <stdio.h>
#include <string.h>

/* One row: its kind, its text and, for a row that names a place, what a click on it opens (jump with a and b). */
typedef struct {
    edpToastKind_t kind;
    char text[ED_CONSOLE_LINE];
    edConsoleJump_t jump;
    int32_t a, b;
} edConsoleEntry_t;

static struct {
    edConsoleEntry_t entries[ED_CONSOLE_MAX];
    uint32_t count;
    int32_t filter; /* 0: all, 1: warnings+, 2: errors only */
} edc;

void Ed_ConsoleInit(void) { memset(&edc, 0, sizeof(edc)); }
void Ed_ConsoleClear(void) { edc.count = 0; }
uint32_t Ed_ConsoleCount(void) { return edc.count; }
cstring_t Ed_ConsoleText(uint32_t i) { return i < edc.count ? edc.entries[i].text : NULL; }

void Ed_ConsoleLogAt(edpToastKind_t kind, cstring_t msg, edConsoleJump_t jump, int32_t a, int32_t b) {
    if (!msg || !*msg) return;
    if (edc.count == ED_CONSOLE_MAX) {
        memmove(&edc.entries[0], &edc.entries[1], (ED_CONSOLE_MAX - 1) * sizeof(*edc.entries));
        edc.count--;
    }
    edc.entries[edc.count] = (edConsoleEntry_t){ .kind = kind, .jump = jump, .a = a, .b = b };
    snprintf(edc.entries[edc.count].text, sizeof(edc.entries[edc.count].text), "%s", msg);
    edc.count++;
}

void Ed_ConsoleLog(edpToastKind_t kind, cstring_t msg) { Ed_ConsoleLogAt(kind, msg, NULL, 0, 0); }

static struct nk_color Ed_ConsoleColor(edpToastKind_t kind) {
    edpTheme_t const *t = Edp_Theme();
    if (kind == EDP_TOAST_ERROR) return t->danger;
    if (kind == EDP_TOAST_WARNING) return t->warning;
    if (kind == EDP_TOAST_SUCCESS) return t->success;
    return t->text_muted;
}

static cstring_t Ed_ConsoleTag(edpToastKind_t kind) {
    if (kind == EDP_TOAST_ERROR) return "ERR";
    if (kind == EDP_TOAST_WARNING) return "WARN";
    if (kind == EDP_TOAST_SUCCESS) return "OK";
    return "INFO";
}

void Ed_ConsolePanelDraw(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds) {
    (void)panel;
    edpTheme_t const *t = Edp_Theme();
    nk_flags const fl = NK_WINDOW_NO_SCROLLBAR | Ed_BarFlags(); /* flush in its dock, as every docked panel */
    if (nk_begin(nk, "ed_console_panel", bounds, fl)) {
        nk_layout_row_begin(nk, NK_STATIC, 22.0f, 6);
        nk_layout_row_push(nk, 48.0f);
        if (Edp_ButtonPill(nk, "All", edc.filter == 0)) edc.filter = 0;
        nk_layout_row_push(nk, 64.0f);
        if (Edp_ButtonPill(nk, "Warn+", edc.filter == 1)) edc.filter = 1;
        nk_layout_row_push(nk, 64.0f);
        if (Edp_ButtonPill(nk, "Errors", edc.filter == 2)) edc.filter = 2;
        nk_layout_row_push(nk, 16.0f), nk_spacing(nk, 1);
        nk_layout_row_push(nk, 60.0f);
        if (nk_button_label(nk, "Clear")) Ed_ConsoleClear();
        nk_layout_row_push(nk, 118.0f);
        if (ed.doc.open && Ed_HasScript() && nk_button_label(nk, "Validate JASS")) Ed_CmdValidate();
        nk_layout_row_end(nk);
        float const list_h = MAX(40.0f, bounds.h - 40.0f);
        nk_layout_row_dynamic(nk, list_h, 1);
        if (nk_group_begin(nk, "ed_console_rows", NK_WINDOW_BORDER)) {
            if (!edc.count) {
                nk_layout_row_dynamic(nk, 20.0f, 1);
                nk_label_colored(nk, "Ready. Editor messages and validation diagnostics appear here.", NK_TEXT_LEFT, t->text_muted);
            }
            for (uint32_t i = edc.count; i-- > 0;) {
                edConsoleEntry_t const *e = &edc.entries[i];
                if (edc.filter == 1 && e->kind < EDP_TOAST_WARNING) continue;
                if (edc.filter == 2 && e->kind != EDP_TOAST_ERROR) continue;
                nk_layout_row(nk, NK_STATIC, 20.0f, 2, (float[]){ 44.0f, MAX(120.0f, bounds.w - 76.0f) });
                nk_label_colored(nk, Ed_ConsoleTag(e->kind), NK_TEXT_LEFT, Ed_ConsoleColor(e->kind));
                if (!e->jump) nk_label_colored(nk, e->text, NK_TEXT_LEFT, e->kind == EDP_TOAST_ERROR ? t->danger : t->text);
                else if (nk_select_label(nk, e->text, NK_TEXT_LEFT, nk_false)) e->jump(e->a, e->b); /* opens its place */
            }
            nk_group_end(nk);
        }
    }
    nk_end(nk);
}
