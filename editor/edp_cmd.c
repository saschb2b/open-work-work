/*
 * edp_cmd.c - command registry, keybinding dispatch and fuzzy Command Palette UI (editor/edp_cmd.h).
 */
#include "editor/edp_cmd.h"
#include "editor/edp_theme.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EDP_PAL_W 540.0f      // pixels; Command Palette floating overlay width
#define EDP_PAL_TOP 56.0f     // pixels; vertical offset from top of window
#define EDP_PAL_ROW_H 28.0f   // pixels; height of each result row in the Command Palette
#define EDP_PAL_MAX_SHOW 10   // rows; visible results before scrolling
#define EDP_SCORE_WORD 12     // fuzzy match bonus at word boundaries (' ', '.', '-', '_', ':')
#define EDP_SCORE_CONTIG 8    // fuzzy match bonus for consecutive matched characters
#define EDP_SCORE_START 16    // fuzzy match bonus for matching the first character of text
#define EDP_SCORE_BASE 4      // base fuzzy match points per matched character
#define EDP_SCORE_RUN 24      // the whole query as one run of the text ("gold mine" in "Haunted Gold Mine")
#define EDP_SCORE_EXACT 32    // the text is the query, letter case and separators aside: "Footman" for "footman"
#define EDP_SCORE_LEN 8       // characters of text past the query that cost one point: of two equal hits the
                              // shorter name wins ("Footman" before "Footman Gold Cost")
#define EDP_CHIP_INSET 4.0f   // pixels; the kind chip's inset from its row's top and bottom

static struct {
    edpCmd_t cmds[EDP_MAX_COMMANDS];
    uint32_t num_cmds;
    edpPaletteProvider_t providers[EDP_MAX_PROVIDERS];
    uint32_t num_providers;
    bool open;
    bool focus;
    char query[EDP_CMD_QUERY_MAX];
    int32_t sel;
    edpPaletteHit_t hits[EDP_PALETTE_MAX_HITS];
    uint32_t num_hits;
    uint32_t total;                /* hits of the query in all, those the list had no room for too */
    char built[EDP_CMD_QUERY_MAX]; /* the query the list was ranked for */
    bool stale;                    /* the list is ranked again even for the same query: the palette just opened */
} edp_c;

void Edp_CmdInit(void) { memset(&edp_c, 0, sizeof(edp_c)); }
void Edp_CmdShutdown(void) { memset(&edp_c, 0, sizeof(edp_c)); }
uint32_t Edp_CmdCount(void) { return edp_c.num_cmds; }
edpCmd_t const *Edp_CmdAt(uint32_t index) { return index < edp_c.num_cmds ? &edp_c.cmds[index] : NULL; }

edpCmd_t *Edp_CmdFind(cstring_t id) {
    if (!id || !*id) return NULL;
    FOR_LOOP(i, edp_c.num_cmds) if (!strcmp(edp_c.cmds[i].id, id)) return &edp_c.cmds[i];
    return NULL;
}

bool Edp_CmdRegister(edpCmd_t const *cmd) {
    if (!cmd || !cmd->id[0] || !cmd->run) return false;
    edpCmd_t *slot = Edp_CmdFind(cmd->id);
    if (!slot) {
        if (edp_c.num_cmds >= EDP_MAX_COMMANDS) {
            fprintf(stderr, "editor: command registry full (%d); dropping %s\n", EDP_MAX_COMMANDS, cmd->id);
            return false;
        }
        slot = &edp_c.cmds[edp_c.num_cmds++];
    }
    *slot = *cmd;
    return true;
}

bool Edp_CmdBind(cstring_t id, SDL_Keycode key, uint16_t mods) {
    edpCmd_t *c = Edp_CmdFind(id);
    if (!c) return false;
    c->key = key, c->mods = mods;
    return true;
}

bool Edp_CmdRun(cstring_t id) {
    edpCmd_t const *c = Edp_CmdFind(id);
    if (!c || (c->can && !c->can(c->user))) return false;
    c->run(c->user);
    return true;
}

/* Normalize SDL left/right modifier bits into canonical masks so LCTRL and RCTRL match identically. */
static uint16_t Edp_NormMods(uint16_t mod) {
    uint16_t out = 0;
    if (mod & KMOD_CTRL) out |= KMOD_CTRL;
    if (mod & KMOD_SHIFT) out |= KMOD_SHIFT;
    if (mod & KMOD_ALT) out |= KMOD_ALT;
    return out;
}

bool Edp_CmdDispatch(SDL_Event const *e, bool typing) {
    if (!e || e->type != SDL_KEYDOWN) return false;
    uint16_t const mods = Edp_NormMods(e->key.keysym.mod);
    if (mods == KMOD_CTRL && e->key.keysym.sym == SDLK_k) return Edp_PaletteOpen(), true;
    if (mods == (KMOD_CTRL | KMOD_SHIFT) && e->key.keysym.sym == SDLK_p) return Edp_PaletteOpen(), true;
    FOR_LOOP(i, edp_c.num_cmds) {
        edpCmd_t const *c = &edp_c.cmds[i];
        if (!c->key || c->key != e->key.keysym.sym || Edp_NormMods(c->mods) != mods) continue;
        if (typing && c->plain_text_blocked && !(mods & (KMOD_CTRL | KMOD_ALT))) continue;
        if (c->can && !c->can(c->user)) return false;
        c->run(c->user);
        return true;
    }
    return false;
}

void Edp_CmdFormatKey(SDL_Keycode key, uint16_t mods, char *out, size_t size) {
    if (!key) { out[0] = '\0'; return; }
    uint16_t const m = Edp_NormMods(mods);
    cstring_t const name = key == SDLK_DELETE ? "Del" : key == SDLK_ESCAPE ? "Esc" : SDL_GetKeyName(key);
    snprintf(out, size, "%s%s%s%s", (m & KMOD_CTRL) ? "Ctrl+" : "", (m & KMOD_SHIFT) ? "Shift+" : "",
             (m & KMOD_ALT) ? "Alt+" : "", name ? name : "");
}

/* A word starts at text[i]: the text's start, after a separator, or a capital after a small letter (GoldBonus). */
static bool Edp_WordStart(cstring_t text, size_t i) {
    unsigned char const p = i ? (unsigned char)text[i - 1] : 0, c = (unsigned char)text[i];
    return !i || strchr(" .-_:/>\\()[]", p) || (islower(p) && isupper(c));
}

/* One greedy pass of Edp_FuzzyScore: each query letter at its first match past the last one's or, with words, at the
 * first word start past it when that first match neither starts a word nor follows the last match, so "arch" takes
 * the A of "Paladin Archer" and not the a of "Paladin". -1: the query is no subsequence of the text. */
static int32_t Edp_FuzzyPass(cstring_t query, cstring_t text, bool words) {
    int32_t score = 0, prev = -2;
    size_t ti = 0;
    for (size_t qi = 0; query[qi]; qi++) {
        int const qc = tolower((unsigned char)query[qi]);
        if (qc == ' ') continue;
        while (text[ti] && tolower((unsigned char)text[ti]) != qc) ti++;
        if (!text[ti]) return -1;
        if (words && (int32_t)ti != prev + 1 && !Edp_WordStart(text, ti))
            for (size_t w = ti + 1; text[w]; w++)
                if (tolower((unsigned char)text[w]) == qc && Edp_WordStart(text, w)) { ti = w; break; }
        score += EDP_SCORE_BASE + (!ti ? EDP_SCORE_START : Edp_WordStart(text, ti) ? EDP_SCORE_WORD : 0);
        if ((int32_t)ti == prev + 1) score += EDP_SCORE_CONTIG;
        prev = (int32_t)ti++;
    }
    return score;
}

/* Where the query runs in the text as one piece, letter case aside, a space of the query matching any run of
 * separators of the text ("nahkampf init" in "Nahkampf-Initialisierung", "file save" in "File: Save Map"); -1 where
 * it does not. whole: the run is the whole text. */
static int32_t Edp_FuzzyRun(cstring_t query, cstring_t text, bool *whole) {
    for (size_t at = 0; text[at]; at++) {
        size_t q = 0, t = at;
        while (query[q] && text[t]) {
            if (query[q] == ' ' && !isalnum((unsigned char)text[t])) {
                while (query[q] == ' ') q++;
                while (text[t] && !isalnum((unsigned char)text[t])) t++;
            } else if (tolower((unsigned char)query[q]) == tolower((unsigned char)text[t])) q++, t++;
            else break;
        }
        if (!query[q]) return *whole = !at && !text[t], (int32_t)at;
    }
    return -1;
}

/* Case-insensitive subsequence matcher; returns < 0 on no match. Word starts, runs of matched letters, the query as
 * one run of the text and the whole text weigh in, and a longer text costs a little, so "gold mine" ranks Gold Mine
 * before Goblin Land Mine and "footman" Footman before Footman's Barracks. */
int32_t Edp_FuzzyScore(cstring_t query, cstring_t text) {
    if (!query || !*query) return 1;
    if (!text || !*text) return -1;
    int32_t score = MAX(Edp_FuzzyPass(query, text, false), Edp_FuzzyPass(query, text, true));
    if (score < 0) return -1;
    bool whole = false;
    int32_t const run = Edp_FuzzyRun(query, text, &whole);
    if (run >= 0) score += EDP_SCORE_RUN + (Edp_WordStart(text, (size_t)run) ? EDP_SCORE_WORD : 0) + (whole ? EDP_SCORE_EXACT : 0);
    size_t const qn = strlen(query), tn = strlen(text);
    return MAX(1, score - (int32_t)((tn > qn ? tn - qn : 0) / EDP_SCORE_LEN));
}

bool Edp_PaletteRegisterProvider(edpPaletteProvider_t const *provider) {
    if (!provider || !provider->search || edp_c.num_providers >= EDP_MAX_PROVIDERS) return false;
    edp_c.providers[edp_c.num_providers++] = *provider;
    return true;
}

static void Edp_RunCmdHit(void *user, uint32_t index) {
    (void)user;
    if (index < edp_c.num_cmds) edp_c.cmds[index].run(edp_c.cmds[index].user);
}

static int Edp_CmpHits(void const *a, void const *b) {
    edpPaletteHit_t const *ha = a, *hb = b;
    if (hb->score != ha->score) return hb->score - ha->score;
    return strcasecmp(ha->label, hb->label);
}

void Edp_PaletteAddHit(edpPaletteHit_t *out, uint32_t *count, uint32_t max, edpPaletteHit_t const *hit) {
    uint32_t worst = 0;
    edp_c.total++;
    if (*count < max) {
        out[(*count)++] = *hit;
        return;
    }
    FOR_LOOP(i, max) if (Edp_CmpHits(&out[i], &out[worst]) > 0) worst = i;
    if (max && Edp_CmpHits(hit, &out[worst]) < 0) out[worst] = *hit;
}

/* The list ranked for the query: the commands (as "Category: Label", so "file save" finds them as VS Code's do), then
 * every provider's hits. A frame draws twice and the query rarely changes, so the same query is not ranked again. */
static void Edp_PaletteRebuild(void) {
    if (!edp_c.stale && !strcmp(edp_c.built, edp_c.query)) return;
    edp_c.stale = false, edp_c.num_hits = edp_c.total = 0;
    snprintf(edp_c.built, sizeof(edp_c.built), "%s", edp_c.query);
    FOR_LOOP(i, edp_c.num_cmds) {
        edpCmd_t const *c = &edp_c.cmds[i];
        if (c->can && !c->can(c->user)) continue;
        edpPaletteHit_t h = { .category = "Command", .run = Edp_RunCmdHit, .index = i };
        snprintf(h.label, sizeof(h.label), "%.40s: %.80s", c->category, c->label);
        if ((h.score = Edp_FuzzyScore(edp_c.query, h.label)) < 0) continue;
        h.score += 2;
        Edp_CmdFormatKey(c->key, c->mods, h.detail, sizeof(h.detail));
        Edp_PaletteAddHit(edp_c.hits, &edp_c.num_hits, EDP_PALETTE_MAX_HITS, &h);
    }
    FOR_LOOP(p, edp_c.num_providers) {
        edp_c.providers[p].search(edp_c.query, edp_c.hits, &edp_c.num_hits, EDP_PALETTE_MAX_HITS, edp_c.providers[p].user);
    }
    if (edp_c.num_hits > 1) qsort(edp_c.hits, edp_c.num_hits, sizeof(*edp_c.hits), Edp_CmpHits);
    edp_c.sel = 0; /* a new query's best hit is the one Enter takes, as in VS Code's and Unity's search */
}

void Edp_PaletteOpen(void) {
    edp_c.open = true, edp_c.focus = true, edp_c.query[0] = '\0', edp_c.sel = 0, edp_c.stale = true;
    FOR_LOOP(p, edp_c.num_providers) if (edp_c.providers[p].open) edp_c.providers[p].open(edp_c.providers[p].user);
    Edp_PaletteRebuild();
}

void Edp_PaletteSetQuery(cstring_t query) {
    snprintf(edp_c.query, sizeof(edp_c.query), "%s", query ? query : "");
    Edp_PaletteRebuild();
}

edpPaletteHit_t const *Edp_PaletteHits(uint32_t *count) { return *count = edp_c.num_hits, edp_c.hits; }
uint32_t Edp_PaletteTotal(void) { return edp_c.total; }

void Edp_PaletteClose(void) { edp_c.open = false, edp_c.focus = false; }
bool Edp_PaletteIsOpen(void) { return edp_c.open; }

static void Edp_PaletteCommit(void) {
    if (!edp_c.num_hits || edp_c.sel < 0 || (uint32_t)edp_c.sel >= edp_c.num_hits) {
        Edp_PaletteClose();
        return;
    }
    edpPaletteHit_t const hit = edp_c.hits[edp_c.sel];
    Edp_PaletteClose();
    if (hit.run) hit.run(hit.user, hit.index);
}

bool Edp_PaletteEvent(SDL_Event const *e) {
    if (!edp_c.open || !e) return false;
    if (e->type == SDL_KEYDOWN) {
        if (e->key.keysym.sym == SDLK_ESCAPE) return Edp_PaletteClose(), true;
        if (e->key.keysym.sym == SDLK_UP && edp_c.num_hits) {
            edp_c.sel = edp_c.sel > 0 ? edp_c.sel - 1 : (int32_t)edp_c.num_hits - 1;
            return true;
        }
        if (e->key.keysym.sym == SDLK_DOWN && edp_c.num_hits) {
            edp_c.sel = (edp_c.sel + 1) % (int32_t)edp_c.num_hits;
            return true;
        }
        if (e->key.keysym.sym == SDLK_RETURN || e->key.keysym.sym == SDLK_KP_ENTER) return Edp_PaletteCommit(), true;
    }
    return false;
}

/* A row's kind chip, as Unity Search's: the kind in its tint on a wash of it, inset from the row, so a mixed list
 * sorts itself by colour. */
static void Edp_PalChip(struct nk_context *nk, edpPaletteHit_t const *hit, bool active) {
    edpTheme_t const *t = Edp_Theme();
    struct nk_color const tint = hit->tint.a ? hit->tint : t->text_muted;
    struct nk_rect r;
    if (nk_widget(&r, nk) == NK_WIDGET_INVALID) return;
    struct nk_command_buffer *cv = nk_window_get_canvas(nk);
    struct nk_user_font const *f = nk->style.font;
    float const tw = f->width(f->userdata, f->height, hit->category, (int)strlen(hit->category));
    struct nk_rect const chip = nk_rect(r.x, r.y + EDP_CHIP_INSET, MIN(r.w, tw + 12.0f), r.h - 2.0f * EDP_CHIP_INSET);
    nk_fill_rect(cv, chip, EDP_RADIUS_SM, Edp_ColorAlpha(tint, active ? 110 : 44));
    nk_draw_text(cv, nk_rect(chip.x + 6.0f, r.y + (r.h - f->height) * 0.5f, MAX(0.0f, chip.w - 12.0f), f->height),
                 hit->category, (int)strlen(hit->category), f, nk_rgba(0, 0, 0, 0), active ? t->text : tint);
}

/* The palette card's styles, popped on every way out of Edp_PaletteDraw. */
static void Edp_PalPopStyle(struct nk_context *nk) {
    nk_style_pop_float(nk), nk_style_pop_color(nk), nk_style_pop_style_item(nk);
}

void Edp_PaletteDraw(struct nk_context *nk, float win_w, float win_h) {
    if (!edp_c.open) return;
    edpTheme_t const *t = Edp_Theme();
    Edp_PaletteRebuild();
    uint32_t const rows = MIN(edp_c.num_hits, EDP_PAL_MAX_SHOW);
    float const w = MIN(EDP_PAL_W, win_w - 32.0f);
    float const list_h = MAX(1, rows) * (EDP_PAL_ROW_H + 3.0f) + 8.0f;
    float const h = MIN(win_h - EDP_PAL_TOP - 24.0f, 52.0f + list_h);
    struct nk_rect const box = nk_rect((win_w - w) * 0.5f, EDP_PAL_TOP, w, h);
    /* Clicking outside the palette closes it cleanly. */
    struct nk_mouse_button const *left = &nk->input.mouse.buttons[NK_BUTTON_LEFT];
    if (left->clicked && left->down && !nk_input_is_mouse_hovering_rect(&nk->input, box)) {
        Edp_PaletteClose();
        return;
    }
    /* A scrim dims the workspace behind the palette, as Unreal's and VS Code's quick-open do, so the eye lands on it. */
    nk_style_push_style_item(nk, &nk->style.window.fixed_background, nk_style_item_color(t->scrim));
    if (nk_begin(nk, "edp_cmd_scrim", nk_rect(0, 0, win_w, win_h), NK_WINDOW_NO_SCROLLBAR | NK_WINDOW_NO_INPUT)) {}
    nk_end(nk);
    nk_style_pop_style_item(nk);
    nk_style_push_style_item(nk, &nk->style.window.fixed_background, nk_style_item_color(t->surface));
    nk_style_push_color(nk, &nk->style.window.border_color, t->accent);
    nk_style_push_float(nk, &nk->style.window.rounding, EDP_RADIUS_MD);
    if (nk_begin(nk, "edp_cmd_palette", box, NK_WINDOW_BORDER | NK_WINDOW_NO_SCROLLBAR)) {
        nk_window_set_focus(nk, "edp_cmd_palette");
        if (edp_c.focus) nk_edit_focus(nk, NK_EDIT_FIELD), edp_c.focus = false;
        nk_layout_row_dynamic(nk, 28.0f, 1);
        nk_flags const fl = nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD | NK_EDIT_SIG_ENTER, edp_c.query, sizeof(edp_c.query), NULL);
        /* Rebuild immediately after edit so typed characters filter hits on the very same frame before Enter commits. */
        Edp_PaletteRebuild();
        if (fl & NK_EDIT_COMMITED) {
            nk_end(nk), Edp_PalPopStyle(nk);
            Edp_PaletteCommit();
            return;
        }
        nk_layout_row_dynamic(nk, h - 46.0f, 1);
        if (nk_group_begin(nk, "edp_pal_list", 0)) {
            if (!edp_c.num_hits) {
                nk_layout_row_dynamic(nk, EDP_PAL_ROW_H, 1);
                nk_label_colored(nk, "No matching commands or assets", NK_TEXT_CENTERED, t->text_muted);
            }
            FOR_LOOP(i, edp_c.num_hits) {
                edpPaletteHit_t const *hit = &edp_c.hits[i];
                bool const active = (int32_t)i == edp_c.sel;
                nk_layout_row(nk, NK_DYNAMIC, EDP_PAL_ROW_H, 3, (float[]){ 0.20f, 0.58f, 0.22f });
                Edp_PalChip(nk, hit, active);
                nk_bool chosen = active;
                if (nk_selectable_label(nk, hit->label, NK_TEXT_LEFT, &chosen)) {
                    edp_c.sel = (int32_t)i;
                    nk_group_end(nk), nk_end(nk), Edp_PalPopStyle(nk);
                    Edp_PaletteCommit();
                    return;
                }
                nk_label_colored(nk, hit->detail, NK_TEXT_RIGHT, t->text_muted);
            }
            if (edp_c.total > edp_c.num_hits) { /* the list keeps the best; say what it left, as Unity Search counts */
                char more[EDP_CMD_TEXT_MAX];
                snprintf(more, sizeof(more), "%u more matches: type more to narrow", edp_c.total - edp_c.num_hits);
                nk_layout_row_dynamic(nk, EDP_PAL_ROW_H, 1);
                nk_label_colored(nk, more, NK_TEXT_CENTERED, t->text_muted);
            }
            nk_group_end(nk);
        }
    }
    nk_end(nk);
    Edp_PalPopStyle(nk);
}
