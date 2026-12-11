/*
 * ed_main.c - the editor module's entry point (GetEditorAPI, client/editor.h) and its frame: window events become
 * Nuklear input, then the map, its overlays and the editor's own window parts are drawn, Nuklear last.
 */
#include "ed_local.h"
#include "ed_control.h"
#include "ed_escape.h"
#include "ed_height.h"
#include "ed_keypan.h"
#include "ed_recent.h"
#include "ed_minimap.h"
#include "ed_scale.h"
#include "ed_newmap.h"
#include <stdarg.h>

#define ED_EDIT_PAD 1.0f // pixels; a field's padding above and below its text: WorldEditLayout.txt's 18-pixel fields hold
                         // the 13-pixel font with it and Nuklear's border, not with Nuklear's own 4

edState_t ed;

/* SDL keys Nuklear's fields and lists know; with Ctrl, the editing keys of the second table come first. */
typedef struct {
    SDL_Keycode sym;
    enum nk_keys key;
} edKey_t;

static edKey_t const ed_keys[] = {
    { SDLK_LSHIFT, NK_KEY_SHIFT },
    { SDLK_RSHIFT, NK_KEY_SHIFT },
    { SDLK_LCTRL, NK_KEY_CTRL },
    { SDLK_RCTRL, NK_KEY_CTRL },
    { SDLK_DELETE, NK_KEY_DEL },
    { SDLK_RETURN, NK_KEY_ENTER },
    { SDLK_KP_ENTER, NK_KEY_ENTER },
    { SDLK_TAB, NK_KEY_TAB },
    { SDLK_BACKSPACE, NK_KEY_BACKSPACE },
    { SDLK_LEFT, NK_KEY_LEFT },
    { SDLK_RIGHT, NK_KEY_RIGHT },
    { SDLK_UP, NK_KEY_UP },
    { SDLK_DOWN, NK_KEY_DOWN },
    { SDLK_HOME, NK_KEY_TEXT_START },
    { SDLK_END, NK_KEY_TEXT_END },
    { SDLK_PAGEUP, NK_KEY_SCROLL_UP },
    { SDLK_PAGEDOWN, NK_KEY_SCROLL_DOWN },
};

static edKey_t const ed_ctrl_keys[] = {
    { SDLK_a, NK_KEY_TEXT_SELECT_ALL },
    { SDLK_c, NK_KEY_COPY },
    { SDLK_v, NK_KEY_PASTE },
    { SDLK_x, NK_KEY_CUT },
    { SDLK_LEFT, NK_KEY_TEXT_WORD_LEFT },
    { SDLK_RIGHT, NK_KEY_TEXT_WORD_RIGHT },
};

static struct {
    uint8_t sdl;
    enum nk_buttons nk;
} const ed_buttons[] = {
    { SDL_BUTTON_LEFT, NK_BUTTON_LEFT },
    { SDL_BUTTON_MIDDLE, NK_BUTTON_MIDDLE },
    { SDL_BUTTON_RIGHT, NK_BUTTON_RIGHT },
};

/* The characters the European editions' World Editor strings use, all in NotoSans: Latin with its accents (Polish,
 * Czech), Greek, Cyrillic (Russian) and general punctuation. And the carriage return, NotoSans' empty glyph: the
 * script window shows war3map.j as its bytes are, and World Editor ends many of its lines with CR LF; without it the
 * font's fallback drew a '?' at the end of each. */
static nk_rune const ed_glyphs[] = { 0x000D, 0x000D, 0x0020, 0x024F, 0x0370, 0x03FF, 0x0400, 0x052F, 0x2000, 0x206F,
                                     0 };

/* Nuklear in the colours of the Windows dialogs World Editor is made of: Windows 10's system colours for the button
 * face, window, text, frame and selection, and its push button's normal, hot and pressed faces. */
static struct nk_color const ed_colors[NK_COLOR_COUNT] = {
    [NK_COLOR_TEXT] = { 0, 0, 0, 255 },
    [NK_COLOR_WINDOW] = { 240, 240, 240, 255 },
    [NK_COLOR_HEADER] = { 153, 180, 209, 255 },
    [NK_COLOR_BORDER] = { 160, 160, 160, 255 },
    [NK_COLOR_BUTTON] = { 225, 225, 225, 255 },
    [NK_COLOR_BUTTON_HOVER] = { 229, 241, 251, 255 },
    [NK_COLOR_BUTTON_ACTIVE] = { 204, 228, 247, 255 },
    [NK_COLOR_TOGGLE] = { 255, 255, 255, 255 },
    [NK_COLOR_TOGGLE_HOVER] = { 229, 241, 251, 255 },
    [NK_COLOR_TOGGLE_CURSOR] = { 0, 0, 0, 255 },
    [NK_COLOR_SELECT] = { 255, 255, 255, 255 },
    [NK_COLOR_SELECT_ACTIVE] = { 204, 232, 255, 255 },
    [NK_COLOR_SLIDER] = { 231, 234, 234, 255 },
    [NK_COLOR_SLIDER_CURSOR] = { 0, 120, 215, 255 },
    [NK_COLOR_SLIDER_CURSOR_HOVER] = { 23, 23, 23, 255 },
    [NK_COLOR_SLIDER_CURSOR_ACTIVE] = { 204, 204, 204, 255 },
    [NK_COLOR_PROPERTY] = { 255, 255, 255, 255 },
    [NK_COLOR_EDIT] = { 255, 255, 255, 255 },
    [NK_COLOR_EDIT_CURSOR] = { 0, 0, 0, 255 },
    [NK_COLOR_COMBO] = { 255, 255, 255, 255 },
    [NK_COLOR_CHART] = { 255, 255, 255, 255 },
    [NK_COLOR_CHART_COLOR] = { 0, 120, 215, 255 },
    [NK_COLOR_CHART_COLOR_HIGHLIGHT] = { 255, 0, 0, 255 },
    [NK_COLOR_SCROLLBAR] = { 240, 240, 240, 255 },
    [NK_COLOR_SCROLLBAR_CURSOR] = { 205, 205, 205, 255 },
    [NK_COLOR_SCROLLBAR_CURSOR_HOVER] = { 166, 166, 166, 255 },
    [NK_COLOR_SCROLLBAR_CURSOR_ACTIVE] = { 96, 96, 96, 255 },
    [NK_COLOR_TAB_HEADER] = { 240, 240, 240, 255 },
    [NK_COLOR_KNOB] = { 231, 234, 234, 255 },
    [NK_COLOR_KNOB_CURSOR] = { 0, 120, 215, 255 },
    [NK_COLOR_KNOB_CURSOR_HOVER] = { 23, 23, 23, 255 },
    [NK_COLOR_KNOB_CURSOR_ACTIVE] = { 204, 204, 204, 255 },
};

/* The status bar shows World Editor's own error and the path; the log has the detail. */
void Ed_Fail(edString_t error, cstring_t path, cstring_t fmt, ...) {
    char detail[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(detail, sizeof(detail), fmt, args);
    va_end(args);
    snprintf(ed.status, sizeof(ed.status), *path ? "%s (%s)" : "%s", Ed_Text(error), path);
    fprintf(stderr, "editor: %s: %s\n", ed.status, detail);
}

static bool Ed_FindKey(edKey_t const *table, size_t count, SDL_Keycode sym, enum nk_keys *key) {
    FOR_LOOP(i, count) if (table[i].sym == sym) return *key = table[i].key, true;
    return false;
}

/* One SDL event as Nuklear input, as the backend's nk_sdl_handle_event does; the modifiers come with the event. */
static void Ed_NuklearInput(SDL_Event const *e) {
    enum nk_keys key;
    switch (e->type) {
    case SDL_KEYDOWN:
    case SDL_KEYUP:
        if (((e->key.keysym.mod & KMOD_CTRL) &&
             Ed_FindKey(ed_ctrl_keys, sizeof(ed_ctrl_keys) / sizeof(*ed_ctrl_keys), e->key.keysym.sym, &key)) ||
            Ed_FindKey(ed_keys, sizeof(ed_keys) / sizeof(*ed_keys), e->key.keysym.sym, &key))
            nk_input_key(ed.nk, key, e->type == SDL_KEYDOWN);
        break;
    case SDL_TEXTINPUT: {
        int const had = ed.nk->input.keyboard.text_len, n = (int)strlen(e->text.text);
        for (cstring_t p = e->text.text; *p;) {
            nk_rune rune;
            int const len = nk_utf_decode(p, &rune, (int)strlen(p));
            if (!len) break;
            nk_input_unicode(ed.nk, rune), p += len;
        }
        if (ed.nk->input.keyboard.text_len - had < n)
            fprintf(stderr, "editor: typed text past %d bytes in one frame is lost\n", NK_INPUT_MAX - 1);
        break;
    }
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
        FOR_LOOP(i, sizeof(ed_buttons) / sizeof(*ed_buttons)) {
            if (ed_buttons[i].sdl != e->button.button) continue;
            bool const down = e->type == SDL_MOUSEBUTTONDOWN;
            if (ed_buttons[i].nk == NK_BUTTON_LEFT && e->button.clicks > 1)
                nk_input_button(ed.nk, NK_BUTTON_DOUBLE, e->button.x, e->button.y, down);
            nk_input_button(ed.nk, ed_buttons[i].nk, e->button.x, e->button.y, down);
        }
        break;
    case SDL_MOUSEMOTION:
        nk_input_motion(ed.nk, e->motion.x, e->motion.y);
        break;
    case SDL_MOUSEWHEEL:
        nk_input_scroll(ed.nk, nk_vec2((float)e->wheel.x, (float)e->wheel.y));
        break;
    }
}

/* The pointer is over a menu, dialog or bar of the last frame, not over the map; the overlay canvas, a background
 * window, does not count. */
static bool Ed_OverUI(void) {
    struct nk_input const *in = &ed.nk->input;
    for (struct nk_window const *w = ed.nk->begin; w; w = w->next) {
        if (w->flags & (NK_WINDOW_HIDDEN | NK_WINDOW_BACKGROUND)) continue;
        if (nk_input_is_mouse_hovering_rect(in, w->bounds)) return true;
        if (w->popup.active && w->popup.win && nk_input_is_mouse_hovering_rect(in, w->popup.win->bounds)) return true;
    }
    return false;
}

static void Ed_Event(SDL_Event const *in) {
    SDL_Event const scaled = Ed_Scaled(in), *e = &scaled;
    if (!ed.input) nk_input_begin(ed.nk), ed.input = true;
    Ed_NuklearInput(e);
    Ed_KeyPanEvent(e);
    if (e->type == SDL_QUIT) {
        Ed_Ask(AFTER_QUIT);
        return;
    }
    if (e->type == SDL_KEYDOWN && e->key.keysym.sym == SDLK_ESCAPE && Ed_EscapeKey()) return;
    if (ed.dialog != DLG_NONE) return;
    if (e->type == SDL_KEYDOWN && !Ed_HeightShortcut(e)) Ed_Shortcut(e);
    else if (ed.drag != DRAG_NONE || !(Ed_OverUI() || Ed_DropDownTakes(e))) Ed_ViewEvent(e);
    else if (e->type == SDL_MOUSEMOTION) ed.over_map = false; /* no brush drawn under a window part */
}

static bool Ed_Frame(uint32_t msec) {
    ed.time += msec;
    if (!ed.input) nk_input_begin(ed.nk);
    nk_input_end(ed.nk);
    ed.input = false;
    size2_t const px = ed.re->GetWindowSize();
    ed.window = (size2_t){ (uint32_t)(px.width / ed.scale), (uint32_t)(px.height / ed.scale) };
    Ed_KeyPanFrame(msec);
    Ed_ViewFrame(msec);
    Ed_UIFrame();
    EdGL_Render();
    return !ed.quit;
}

/* Nuklear's clipboard through SDL's, as its SDL backend wires it, but the module's own, so the test build's device
 * has it too: Ctrl+V in a field pastes the system's text (ed_paste puts a file's there), each CR LF as the LF the
 * fields keep (Windows' clipboard has CR LF). A paste the field cannot take, full or read-only, is logged: Nuklear
 * drops it without a word. */
static void Ed_ClipPaste(nk_handle user, struct nk_text_edit *edit) {
    char *text = SDL_GetClipboardText(), *out = text;
    for (char const *p = text ? text : ""; *p; p++)
        if (p[0] != '\r' || p[1] != '\n') *out++ = *p;
    if (out) *out = '\0';
    int const len = text ? (int)(out - text) : 0, glyphs = len ? nk_utf_len(text, len) : 0;
    int const sel = edit->select_end - edit->select_start, had = edit->string.len - (sel < 0 ? -sel : sel);
    /* HACK: nk_textedit_paste (4.13.4) hands its length to nk_str_insert_text_utf8, which counts glyphs, and moves the
     * caret by it: given the bytes, as its SDL backend gives them, text with a character of more than one byte came in
     * with bytes from past its end, the caret past it. Given the glyphs both are right, and only its own undo record,
     * which the editor binds to no key, comes out short. The fix belongs upstream; vendor/nuklear stays verbatim. */
    if (glyphs) nk_textedit_paste(edit, text, glyphs);
    if (len && edit->string.len != had + glyphs) {
        edit->cursor = MIN(edit->cursor, edit->string.len);
        fprintf(stderr, "editor: %d bytes from the clipboard not pasted: the field is full or read-only\n", len);
    }
    SDL_free(text);
    (void)user;
}

static void Ed_ClipCopy(nk_handle user, char const *text, int len) {
    char *copy = len > 0 ? malloc((size_t)len + 1) : NULL;
    if (copy) memcpy(copy, text, (size_t)len), copy[len] = '\0';
    if (copy && SDL_SetClipboardText(copy)) fprintf(stderr, "editor: the clipboard took nothing: %s\n", SDL_GetError());
    free(copy);
    (void)user;
}

/* NotoSans from the engine's share/fonts, as the launcher uses; Nuklear's own font, logged, when it is missing. Its
 * glyphs are baked at the window's pixels and laid out at ED_FONT_SIZE editor pixels, so text stays sharp at 200%. */
static struct nk_font *Ed_Font(struct nk_font_atlas *atlas) {
    void *ttf;
    float const px = ED_FONT_SIZE * ed.scale;
    struct nk_font_config cfg = nk_font_config(px);
    int const size = ed.ei.FS_ReadFile("fonts/NotoSans-Regular.ttf", &ttf);
    cfg.range = ed_glyphs;
    struct nk_font *font = size > 0 ? nk_font_atlas_add_from_memory(atlas, ttf, (nk_size)size, px, &cfg) : NULL;
    if (size > 0) ed.ei.FS_FreeFile(ttf);
    if (!font) fprintf(stderr, "editor: fonts/NotoSans-Regular.ttf does not load; Nuklear's own font instead\n");
    return font ? font : nk_font_atlas_add_default(atlas, px, NULL);
}

static bool Ed_Init(cstring_t map) {
    struct nk_font_atlas *atlas;
    ed.scale = Ed_Scale();
    ed.nk = EdGL_Init(&atlas);
    struct nk_font *font = Ed_Font(atlas);
    EdGL_FontDone();
    font->handle.height = ED_FONT_SIZE; /* after the bake, which sets the baked height; glyphs scale by the ratio */
    nk_style_from_table(ed.nk, ed_colors);
    nk_style_set_font(ed.nk, &font->handle);
    ed.nk->clip = (struct nk_clipboard){ .paste = Ed_ClipPaste, .copy = Ed_ClipCopy };
    ed.nk->style.edit.padding.y = ED_EDIT_PAD;
    ed.nk->style.button.rounding = 0; /* Windows' push buttons are square */
    ed.layers[LAYER_DOODADS] = ed.layers[LAYER_UNITS] = ed.layers[LAYER_REGIONS] = ed.layers[LAYER_CAMERAS] = true;
    ed.sel.index = -1, ed.brush.tool = -1;
    Ed_LoadPathing(); /* first: the Doodad palette's tables are read through its reader as the strings load */
    Ed_LoadWorldEdit();
    Ed_UIInit();
    Ed_ControlInit();
    Ed_RecentLoad();
    if (map) Ed_Open(map);
    else Ed_NewMapStart();
    return true;
}

static void Ed_Shutdown(void) {
    Ed_ControlShutdown();
    Ed_Close();
    Ed_FreeWorldEdit();
    Ed_FreeMinimap();
    Ed_FreePathing();
    free(ed.maps);
    EdGL_Shutdown();
    editorImport_t const ei = ed.ei;
    memset(&ed, 0, sizeof(ed));
    ed.ei = ei, ed.re = ei.re;
}

editorExport_t GetEditorAPI(editorImport_t const *import) {
    ed.ei = *import, ed.re = import->re;
    return (editorExport_t){
        .version = EDITOR_API_VERSION,
        .Init = Ed_Init,
        .Shutdown = Ed_Shutdown,
        .Event = Ed_Event,
        .Frame = Ed_Frame,
    };
}
