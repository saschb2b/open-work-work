/*
 * ed_overwrite.c - the question before Save As replaces a file (docs/editor/escape.md). World Editor saves through
 * Windows' file dialog, which asks before it hands back the name of a file that exists; the editor's Save As is a
 * [StringDialog], so it asks itself, with World Editor's own text for it, WESTRING_WARNING_OVERWRITEFILE ("The file
 * '%s' already exists.|n|nReplace this file?"), under its name with Yes and No. Yes saves; No, or Escape as in
 * Windows' dialog, is back in Save As with the name as typed, and nothing is written. Save (Ctrl+S) writes the map's
 * own file and never asks, as World Editor's (owner decision, 2026-12-06).
 */
#include "ed_overwrite.h"
#include "ed_escape.h"

#define ED_OW_LINES 4 // lines of the question the dialog shows: 1.29.2's text has 3, the middle one empty; more logged

/* The question's lines: the text cut at each |n, the first %s of a line the path. */
typedef struct {
    char text[ED_OW_LINES][ED_MAX_STRING + MAX_PATHLEN];
    uint32_t count;
} edOwLines_t;

bool Ed_OverwriteAsk(cstring_t path) {
    PATHSTR disk;
    FILE *f = ed.ei.FS_UserMapPath(path, disk, sizeof(disk)) ? fopen(disk, "rb") : NULL;
    if (!f) return false; /* no file there, or no map path, which the save answers with World Editor's error */
    fclose(f);
    ed.dialog = DLG_OVERWRITE;
    return true;
}

static void Ed_OverwriteLines(edOwLines_t *out) {
    cstring_t text = Ed_Text(S_WARNING_OVERWRITEFILE);
    for (out->count = 0; *text; out->count++) {
        cstring_t const br = strstr(text, "|n"), end = br ? br : text + strlen(text);
        cstring_t const arg = strstr(text, "%s"), at = arg && arg < end ? arg : end;
        if (out->count == ED_OW_LINES) {
            fprintf(stderr, "editor: WESTRING_WARNING_OVERWRITEFILE has more than %d lines; the rest is not shown\n", ED_OW_LINES);
            return;
        }
        snprintf(out->text[out->count], sizeof(*out->text), "%.*s%s%.*s", (int)(at - text), text, at < end ? ed.name : "", (int)(at < end ? end - at - 2 : 0), at < end ? at + 2 : "");
        text = br ? br + 2 : end;
    }
}

/* As wide as [StringDialog], or as its longest line needs, and a message line higher for each line after the first. */
void Ed_OverwriteFrame(void) {
    edLayout_t const *s = &ed.lay[LAY_STRING];
    edOwLines_t lines;
    float w = (float)s->dlg[0];
    Ed_OverwriteLines(&lines);
    FOR_LOOP(i, lines.count) w = MAX(w, Ed_TextWidth(lines.text[i]) + 2 * (float)s->msg_pos[0]);
    float const line = (float)s->msg_size[1], h = (float)s->dlg[1] + (float)(MAX(lines.count, 1) - 1) * line;
    bool const shown = Ed_DialogBegin("overwrite", Ed_Text(S_APPNAME), w, h);
    if (shown) {
        FOR_LOOP(i, lines.count) {
            Ed_Put((float)s->msg_pos[0], (float)s->msg_pos[1] + (float)i * line, w - 2 * (float)s->msg_pos[0], line);
            nk_label(ed.nk, lines.text[i], NK_TEXT_LEFT);
        }
        int const hit = Ed_Buttons(w, h, (edString_t[]){ S_YES, S_NO }, 2);
        if (hit >= 0 || Ed_Escaped()) ed.dialog = DLG_SAVE_AS, ed.focus = true;
        if (hit == 0) Ed_SaveAsNow();
    }
    Ed_DialogEnd(shown);
}
