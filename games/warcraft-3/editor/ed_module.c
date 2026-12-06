/*
 * ed_module.c - the parts the Import Manager's and the Sound Editor's windows share (ed_module.h).
 */
#include "ed_module.h"

void Ed_ModLong(stbIniCache_t const *ini, cstring_t key, char *out, size_t size) {
    cstring_t value = ini ? Stb_IniCacheFind(ini, "WorldEditStrings", key) : NULL;
    if (!value && ini) fprintf(stderr, "editor: World Editor's strings have no %s; the editor shows the key\n", key);
    if (!value) value = key;
    size_t len = strlen(value);
    if (len >= 2 && value[0] == '"' && value[len - 1] == '"') value++, len -= 2;
    snprintf(out, size, "%.*s", (int)len, value);
}

/* The data's text is no printf format: each conversion is read here and written with a format of the editor's own. */
void Ed_ModFormat(char *out, size_t size, cstring_t fmt, edArg_t const *args, uint32_t count) {
    size_t n = 0;
    uint32_t a = 0;
    out[0] = '\0';
    for (cstring_t p = fmt; *p && n + 1 < size;) {
        size_t const len = *p == '%' ? 1 + strspn(p + 1, ".0123456789") : 0;
        int prec = -1;
        if (!len || a == count || args[a].kind != p[len]) {
            out[n++] = *p++, out[n] = '\0';
            continue;
        }
        if (len > 1) sscanf(p + 1, ".%d", &prec);
        if (p[len] == 'f') n += (size_t)snprintf(out + n, size - n, "%.*f", MAX(prec, 0), args[a].n);
        else if (p[len] == 'd') n += (size_t)snprintf(out + n, size - n, "%d", (int)args[a].n);
        else n += (size_t)snprintf(out + n, size - n, "%s", args[a].s);
        a++, p += len + 1;
    }
}

void Ed_ModSay(cstring_t text, cstring_t detail) {
    snprintf(ed.status, sizeof(ed.status), "%s", text);
    fprintf(stderr, "editor: %s: %s\n", text, detail);
}

bool Ed_ModBegin(cstring_t id, cstring_t title, bool *front) {
    float const y = ED_MENU_H + ED_TOOLBAR_H;
    struct nk_rect const r = nk_rect(0, y, (float)ed.window.width, (float)ed.window.height - y - ED_STATUS_H);
    /* before nk_begin, as the script window's: a window that takes the front inside its own nk_begin is read-only
     * for that frame; a window not made yet is in front when it is made */
    if (*front && nk_window_find(ed.nk, id)) nk_window_set_focus(ed.nk, id);
    *front = false;
    return nk_begin_titled(ed.nk, id, title, r, NK_WINDOW_BORDER | NK_WINDOW_TITLE | NK_WINDOW_CLOSABLE | Ed_BarFlags());
}

bool Ed_ModEnd(cstring_t id) {
    nk_end(ed.nk);
    return nk_window_is_closed(ed.nk, id);
}

static cstring_t Ed_ModKeyText(edModItem_t const *it, char *out, size_t size) {
    cstring_t const key = it->key == SDLK_DELETE ? Ed_Text(S_HOTKEY_DELETE) : SDL_GetKeyName(it->key);
    out[0] = '\0';
    if (it->key) snprintf(out, size, "%s%s", it->mods & KMOD_CTRL ? Ed_Text(S_HOTKEY_CTRL) : "", key);
    return out;
}

void Ed_ModMenu(edModMenu_t const *menus, uint32_t count) {
    struct nk_context *nk = ed.nk;
    float const row = (float)ed.lay[LAY_LABEL].height + nk->style.window.spacing.y;
    char keys[2 * ED_MAX_STRING];
    nk_menubar_begin(nk);
    nk_layout_row_begin(nk, NK_STATIC, ED_MENU_H - 2 * nk->style.window.padding.y, (int)count);
    FOR_LOOP(m, count) {
        edModMenu_t const *menu = &menus[m];
        float wide = 0;
        FOR_LOOP(i, menu->count) wide = MAX(wide, Ed_TextWidth(menu->items[i].text));
        struct nk_vec2 const size = nk_vec2(wide / (1 - ED_MOD_KEYS) + 4 * ED_MOD_PAD, menu->count * row + 2 * ED_MOD_PAD);
        nk_layout_row_push(nk, Ed_TextWidth(Ed_Text(menu->title)) + 2 * ED_MOD_PAD);
        if (!nk_menu_begin_label(nk, Ed_Text(menu->title), NK_TEXT_CENTERED, size)) continue;
        Ed_EscapePopup();
        FOR_LOOP(i, menu->count) {
            edModItem_t const *it = &menu->items[i];
            bool const can = it->can();
            nk_layout_row(nk, NK_DYNAMIC, (float)ed.lay[LAY_LABEL].height, 2, (float[]){ 1 - ED_MOD_KEYS, ED_MOD_KEYS });
            if (!can) Ed_Grey(true);
            bool const hit = nk_menu_item_label(nk, it->text, NK_TEXT_LEFT);
            nk_label(nk, Ed_ModKeyText(it, keys, sizeof(keys)), NK_TEXT_RIGHT);
            if (!can) Ed_Grey(false);
            if (hit && can) it->run();
        }
        nk_menu_end(nk);
    }
    nk_layout_row_end(nk);
    nk_menubar_end(nk);
}

bool Ed_ModKeys(cstring_t id, edModMenu_t const *menus, uint32_t count, SDL_Event const *e) {
    bool const ctrl = e->key.keysym.mod & KMOD_CTRL;
    if (ed.dialog != DLG_NONE || !nk_window_is_active(ed.nk, id)) return false;
    FOR_LOOP(m, count) FOR_LOOP(i, menus[m].count) {
        edModItem_t const *it = &menus[m].items[i];
        if (!it->key || it->key != e->key.keysym.sym || !(it->mods & KMOD_CTRL) != !ctrl || !it->can()) continue;
        it->run();
        return true;
    }
    return false;
}

bool Ed_ModTreeRow(uint32_t depth, cstring_t text, int symbol, bool chosen, bool *twice) {
    struct nk_context *nk = ed.nk;
    float const pad = nk->style.selectable.padding.x, h = (float)ed.lay[LAY_LABEL].height;
    float const all = nk_window_get_content_region(nk).w - depth * ED_MOD_INDENT;
    /* a node is as wide as its mark and text: Nuklear puts a right-aligned label's mark at its left */
    float const w = symbol >= 0 ? Ed_TextWidth(text) + h + 4 * pad : MAX(all, ED_MOD_INDENT);
    nk_layout_row_begin(nk, NK_STATIC, h, 2);
    nk_layout_row_push(nk, depth * ED_MOD_INDENT), nk_spacing(nk, 1);
    nk_layout_row_push(nk, w);
    *twice = nk_input_is_mouse_click_in_rect(&nk->input, NK_BUTTON_DOUBLE, nk_widget_bounds(nk));
    bool const now = symbol >= 0 ? nk_select_symbol_label(nk, (enum nk_symbol_type)symbol, text, NK_TEXT_RIGHT, chosen)
                                 : nk_select_label(nk, text, NK_TEXT_LEFT, chosen);
    nk_layout_row_end(nk);
    return now != chosen;
}

/* Not focused in a frame with a mouse press (Nuklear would give the focus to the press) nor with Enter pressed (the
 * Enter that opened the dialog would close it), as the Object Editor's field. */
bool Ed_ModField(struct nk_rect r, char *buf, int size, bool *focus) {
    struct nk_mouse_button const *left = &ed.nk->input.mouse.buttons[NK_BUTTON_LEFT];
    bool const enter = nk_input_is_key_pressed(&ed.nk->input, NK_KEY_ENTER);
    if (*focus && !(left->clicked && left->down) && !enter) nk_edit_focus(ed.nk, NK_EDIT_FIELD), *focus = false;
    Ed_Put(r.x, r.y, r.w, r.h);
    return nk_edit_string_zero_terminated(ed.nk, NK_EDIT_FIELD | NK_EDIT_SIG_ENTER, buf, size, NULL) & NK_EDIT_COMMITED;
}

int Ed_ModAsk(cstring_t id, cstring_t text) {
    edLayout_t const *s = &ed.lay[LAY_STRING];
    cstring_t lines[ED_MOD_LINES];
    int lens[ED_MOD_LINES], hit = -1;
    uint32_t count = 0;
    float w = (float)s->dlg[0];
    for (cstring_t at = text; *at;) {
        cstring_t const br = strstr(at, "|n"), end = br ? br : at + strlen(at);
        if (count == ED_MOD_LINES) {
            fprintf(stderr, "editor: a question has more than %d lines; the rest is not shown: %s\n", ED_MOD_LINES, text);
            break;
        }
        lines[count] = at, lens[count++] = (int)(end - at);
        at = br ? br + 2 : end;
    }
    struct nk_user_font const *font = ed.nk->style.font;
    FOR_LOOP(i, count) w = MAX(w, font->width(font->userdata, font->height, lines[i], lens[i]) + 2 * (float)s->msg_pos[0]);
    float const line = (float)s->msg_size[1], h = (float)s->dlg[1] + (float)(MAX(count, 1) - 1) * line;
    bool const shown = Ed_DialogBegin(id, Ed_Text(S_APPNAME), w, h);
    if (shown) {
        FOR_LOOP(i, count) {
            Ed_Put((float)s->msg_pos[0], (float)s->msg_pos[1] + (float)i * line, w - 2 * (float)s->msg_pos[0], line);
            nk_text(ed.nk, lines[i], lens[i], NK_TEXT_LEFT);
        }
        hit = Ed_Buttons(w, h, (edString_t[]){ S_YES, S_NO }, 2);
        if (hit < 0 && Ed_Escaped()) hit = 1;
    }
    Ed_DialogEnd(shown);
    return hit;
}

int Ed_ModPrompt(cstring_t id, cstring_t title, char *buf, int size, bool *focus) {
    edLayout_t const *s = &ed.lay[LAY_STRING];
    int hit = -1;
    bool const shown = Ed_DialogBegin(id, title, (float)s->dlg[0], (float)s->dlg[1]);
    if (shown) {
        struct nk_rect const r = nk_rect((float)s->edit_pos[0], (float)s->edit_pos[1], (float)s->edit_size[0], (float)s->edit_size[1]);
        bool const enter = Ed_ModField(r, buf, size, focus);
        hit = Ed_Buttons((float)s->dlg[0], (float)s->dlg[1], (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (enter && hit < 0) hit = 0;
    }
    Ed_DialogEnd(shown);
    return hit;
}
