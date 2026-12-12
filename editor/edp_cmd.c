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

/* Case-insensitive subsequence matcher with word-boundary and contiguity weighting; returns < 0 on no match. */
int32_t Edp_FuzzyScore(cstring_t query, cstring_t text) {
    if (!query || !*query) return 1;
    if (!text || !*text) return -1;
    int32_t score = 0, prev = -2;
    size_t ti = 0;
    for (size_t qi = 0; query[qi]; qi++) {
        int const qc = tolower((unsigned char)query[qi]);
        if (qc == ' ') continue;
        bool found = false;
        for (; text[ti]; ti++) {
            if (tolower((unsigned char)text[ti]) != qc) continue;
            score += EDP_SCORE_BASE;
            if (ti == 0) score += EDP_SCORE_START;
            else if (strchr(" .-_:/>\\", text[ti - 1])) score += EDP_SCORE_WORD;
            if ((int32_t)ti == prev + 1) score += EDP_SCORE_CONTIG;
            prev = (int32_t)ti++, found = true;
            break;
        }
        if (!found) return -1;
    }
    return score;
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

static void Edp_PaletteRebuild(void) {
    edp_c.num_hits = 0;
    FOR_LOOP(i, edp_c.num_cmds) {
        edpCmd_t const *c = &edp_c.cmds[i];
        if (c->can && !c->can(c->user)) continue;
        char full[2 * EDP_CMD_TEXT_MAX];
        snprintf(full, sizeof(full), "%s %s", c->category, c->label);
        int32_t const s = Edp_FuzzyScore(edp_c.query, full);
        if (s < 0 || edp_c.num_hits >= EDP_PALETTE_MAX_HITS) continue;
        edpPaletteHit_t *h = &edp_c.hits[edp_c.num_hits++];
        snprintf(h->category, sizeof(h->category), "%s", c->category);
        snprintf(h->label, sizeof(h->label), "%s", c->label);
        Edp_CmdFormatKey(c->key, c->mods, h->detail, sizeof(h->detail));
        h->score = s + 2, h->run = Edp_RunCmdHit, h->user = NULL, h->index = i;
    }
    FOR_LOOP(p, edp_c.num_providers) {
        edp_c.providers[p].search(edp_c.query, edp_c.hits, &edp_c.num_hits, EDP_PALETTE_MAX_HITS, edp_c.providers[p].user);
    }
    if (edp_c.num_hits > 1) qsort(edp_c.hits, edp_c.num_hits, sizeof(*edp_c.hits), Edp_CmpHits);
    if (edp_c.sel >= (int32_t)edp_c.num_hits) edp_c.sel = edp_c.num_hits ? (int32_t)edp_c.num_hits - 1 : 0;
    if (edp_c.sel < 0) edp_c.sel = 0;
}

void Edp_PaletteOpen(void) {
    edp_c.open = true, edp_c.focus = true, edp_c.query[0] = '\0', edp_c.sel = 0;
    Edp_PaletteRebuild();
}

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
                nk_label_colored(nk, hit->category, NK_TEXT_LEFT, t->text_muted);
                nk_bool chosen = active;
                if (nk_selectable_label(nk, hit->label, NK_TEXT_LEFT, &chosen)) {
                    edp_c.sel = (int32_t)i;
                    nk_group_end(nk), nk_end(nk), Edp_PalPopStyle(nk);
                    Edp_PaletteCommit();
                    return;
                }
                nk_label_colored(nk, hit->detail, NK_TEXT_RIGHT, t->text_muted);
            }
            nk_group_end(nk);
        }
    }
    nk_end(nk);
    Edp_PalPopStyle(nk);
}
