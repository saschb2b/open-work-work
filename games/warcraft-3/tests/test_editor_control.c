/*
 * test_editor_control.c - scripted control (docs/editor/scripted-control.md): the host's input commands
 * (client/cl_editor_input.c), the module's commands in world units (games/warcraft-3/editor/ed_control.c) and the
 * command buffer they run in (common/cmd.c: wait N, Cbuf_InsertText, com_cmdfile, exec). The editor tests drive the
 * pathing maps (test_editor.h) only through command files that com_cmdfile hands the host's real loop, a stage at a
 * time: the step checks what the last stage left, writes the next file, and the file's last line marks it done
 * (te_done). Pixels come from what the last frame drew, as an agent reads them off a screenshot.
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_control.h"
#include "games/warcraft-3/editor/ed_doodad.h"

#define TC_SCRIPT 2048    // bytes; one stage's script, its lines and the te_done line after them
#define TC_RECORD 2048    // bytes; what tc_rec keeps of the arguments it was given, in order
#define TC_MAX_EVENTS 64  // events one frame of the input test keeps
#define TC_BIG_LINES 1000 // lines of the large command file: 9 KB, past Quake 2's 4096-byte read and 8 KB buffer
#define TC_TYPED 992      // bytes one ed_type of the queue test types: 32 events of 31, 7 of them fill 224 of 256
#define TC_BIG_SCRIPT (150 * 1024) // bytes; the war3map.j one ed_paste puts in the Trigger Editor, a large map's size

void test_commands_setup(void);

/* An edition's pathing map, the letter its fixture strings end in, where Save As puts it and its Lgrs texture (each
 * edition's TerrainArt\Terrain.slk names it differently). */
static struct {
    cstring_t expansion, map, saved;
    char letter;
    cstring_t grass;
} const tc_editions[] = {
    { "0", TE_PATHING, "Maps\\Scripted\\Path.w3m", 'R', "Lords_Grass" },
    { "1", TE_PATHING_TFT, "Maps\\Scripted\\Path.w3x", 'X', "Lords_Grass-X" },
};

/* The scripts of two stages: three commands that miss (each logged; nothing moves), then the grass button and a
 * stroke across two vertices; the description field's text replaced by a file's, the caret moved, a character typed,
 * OK. */
static char const tc_paint_script[] = "ed_point 5000 0\ned_camera 0 0 1\ned_move 99999 0\n"
                                      "ed_camera 0 0\ned_click %d %d\ned_stroke %g %g %g %g\ned_state";
static char const tc_paste_script[] = "ed_click %d %d\ned_key ctrl+a\ned_paste \"%s\"\n"
                                      "ed_key Left\ned_type !\ned_click %d %d";
/* The war3map.j pasted into the Trigger Editor: a comment with two-byte characters and an empty function, again and
 * again, main last. */
static char const tc_big_function[] = "// %u: Grüße aus Lordaeron\nfunction f%u takes nothing returns nothing\n"
                                      "endfunction\n";
static char const tc_big_main[] = "function main takes nothing returns nothing\nendfunction\n";

static struct {
    uint32_t edition;
    uint32_t doodads, object; /* the map's doodads before placing; the palette's object placed */
    uint32_t saved;           /* the size of the map Save As wrote */
    PATHSTR cmdfile, paste, script;
    char script_text[TC_BIG_SCRIPT + 256]; /* the war3map.j pasted into the Trigger Editor, script_len bytes */
    uint32_t script_len;
    char record[TC_RECORD];
    SDL_Event events[TC_MAX_EVENTS];
    uint32_t num_events;
} tc;

/* ------------------------------------------------------------------------------------------------ helpers */

/* A fixture string with the edition's letter for each '?'. */
static cstring_t TC_S(cstring_t text) {
    static char buf[4][ED_MAX_STRING];
    static uint32_t n;
    char *s = buf[n++ & 3];
    snprintf(s, sizeof(buf[0]), "%s", text);
    for (char *q = s; (q = strchr(q, '?')) != NULL;) *q = tc_editions[tc.edition].letter;
    return s;
}

static void TC_WriteFile(cstring_t path, cstring_t text, size_t len) {
    FILE *f = fopen(path, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    T_EQ(fwrite(text, 1, len, f), len);
    fclose(f);
}

/* A command file into place as Com_RunCommandFile asks: written under another name and renamed. */
static void TC_CommandFile(cstring_t text) {
    PATHSTR tmp;
    T_ASSERT(snprintf(tmp, sizeof(tmp), "%s.tmp", tc.cmdfile) < (int)sizeof(tmp));
    TC_WriteFile(tmp, text, strlen(text));
    T_EQ(rename(tmp, tc.cmdfile), 0);
}

/* The next stage's script: its lines, then te_done set to the stage it finishes. */
static void TC_Script(cstring_t fmt, ...) {
    char text[TC_SCRIPT];
    va_list args;
    va_start(args, fmt);
    int const n = vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    T_ASSERT(n > 0 && n < (int)sizeof(text) - 32);
    snprintf(text + n, sizeof(text) - (size_t)n, "\nset te_done %u\n", ++te.stage);
    TC_CommandFile(text);
}

/* The window pixel at the middle of the last frame's text. */
static bool TC_At(cstring_t text, int *x, int *y) {
    teText_t const *t = TE_Find(text);
    T_NOT_NULL(t);
    if (!t) return false;
    *x = (int)(t->rect.x + t->rect.w / 2), *y = (int)(t->rect.y + t->rect.h / 2);
    return true;
}

static void TC_ClickScript(cstring_t text) {
    int x, y;
    if (TC_At(text, &x, &y)) TC_Script("ed_click %d %d", x, y);
}

static uint32_t TC_Doodads(void) { return ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs); }

/* The map's description as its field shows it: war3map.wts's entry for a TRIGSTR, line breaks as LF. */
static cstring_t TC_Desc(void) {
    static char out[256];
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, "war3map.wts");
    wtsFile_t const *wts = f ? f->data : NULL;
    cstring_t d = ed.doc.w3i ? ed.doc.w3i->desc : "";
    size_t n = 0;
    if (d && !strncmp(d, "TRIGSTR_", 8)) {
        uint32_t const id = (uint32_t)atoi(d + 8);
        d = "";
        FOR_LOOP(i, wts ? ARRAY_COUNT(wts->strings) : 0) if (wts->strings[i].id == id) d = wts->strings[i].text;
    }
    for (; d && *d && n + 1 < sizeof(out); d++)
        if (*d != '\r') out[n++] = *d;
    out[n] = '\0';
    return out;
}

/* ------------------------------------------------------------------------------------------------ the editor */

/* Each edition, by command files alone: the terrain palette's grass chosen by a click and painted along a stroke in
 * world units (after three commands that miss: off the map, a distance past the zoom, off the window); the Layer menu
 * clicked to the Doodad palette, its first object chosen and placed over a world point; Ctrl+Z takes it back; Ctrl+S
 * asks for a name, Ctrl+A and typing replace it, Return saves; Scenario > Map Description, a file's text pasted over
 * the description with characters of two bytes, the caret one left and a character typed there, OK; F4 shows the
 * Trigger Editor, a click puts the caret in its text, Ctrl+A and one ed_paste put a 150 KB war3map.j in its place;
 * the map has GUI triggers, so World Editor's warning comes, OK; Ctrl+S checks and saves it and Ctrl+Q quits.
 * ed_state's line follows the document all along. */
static void TC_StepEdit(void) {
    char state[1024];
    float fx, fy;
    int x, y, ox, oy;
    if (Cvar_Integer("te_done", 0) != (int)te.stage) return; /* the last stage's script is still running */
    if (ed.doc.open) Ed_StateLine(state, sizeof(state));
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !TE_Icon(tc_editions[tc.edition].grass, &fx, &fy)) break;
        T_ASSERT(Ed_Vertex(6, 2).ground != 1 && Ed_Vertex(7, 2).ground != 1);
        T_ASSERT(strstr(state, " changed=0 dialog=none ") && strstr(state, " brush=none "));
        T_ASSERT(strstr(state, " history=0/0 ") != NULL);
        tc.doodads = TC_Doodads();
        TC_Script(tc_paint_script, (int)fx, (int)fy, TE_V(6), TE_V(2), TE_V(7), TE_V(2));
        break;
    case 1:
        T_ASSERT(Ed_Vertex(6, 2).ground == 1 && Ed_Vertex(7, 2).ground == 1);
        T_ASSERT(ed.cam.pos.x == 0 && ed.cam.pos.y == 0);
        T_EQ(ed.doc.count, 1u);
        T_EQ(ed.drag, DRAG_NONE);
        T_ASSERT(strstr(state, " changed=1 ") && strstr(state, " palette=terrain brush=tile tile=Lgrs "));
        T_ASSERT(strstr(state, " history=1/1 ") != NULL);
        TC_ClickScript(TC_S("Ebene-?"));
        break;
    case 2: TC_ClickScript(TC_S("Doodads-?")); break;
    case 3:
        T_EQ(edd.palette, PALETTE_DOODADS);
        T_ASSERT(!IS_ARRAY_EMPTY(edd.listed) && TE_Find(TC_S("Doodad-Palette-?")));
        tc.object = edd.listed[0];
        FOR_LOOP(i, ARRAY_COUNT(edd.listed)) /* the first the palette shows: its first category's */
            if (TE_Find(edd.objects[edd.listed[i]].name)) {
                tc.object = edd.listed[i];
                break;
            }
        if (TC_At(edd.objects[tc.object].name, &x, &y))
            TC_Script("ed_click %d %d\ned_point %g 0\ned_click\ned_state", x, y, TE_V(1));
        break;
    case 4: {
        T_EQ(TC_Doodads(), tc.doodads + 1);
        dooDoodad_t const *d = &((dooDoodad_t const *)Ed_List(LAYER_DOODADS)->recs)[tc.doodads];
        T_EQ(d->id, edd.objects[tc.object].row->id);
        T_ASSERT(fabsf(d->pos[0] - TE_V(1)) <= 64 && fabsf(d->pos[1]) <= 64); /* on the grid nearest the point */
        T_EQ(ed.doc.count, 2u);
        T_ASSERT(strstr(state, " palette=doodads brush=none ") && strstr(state, " history=2/2 "));
        TC_Script("ed_key ctrl+z");
        break;
    }
    case 5:
        T_EQ(TC_Doodads(), tc.doodads);
        T_ASSERT(ed.doc.done == 1 && ed.doc.count == 2);
        TE_RemoveSaved(tc_editions[tc.edition].saved);
        TC_Script("ed_key ctrl+s\ned_key ctrl+a\ned_type %s\ned_key Return", tc_editions[tc.edition].saved);
        break;
    case 6: {
        uint8_t *saved = TE_ReadSaved(tc_editions[tc.edition].saved, &tc.saved);
        T_STREQ(ed.doc.path, tc_editions[tc.edition].saved);
        T_ASSERT(saved != NULL && ed.dialog == DLG_NONE);
        T_ASSERT(strstr(state, " changed=0 dialog=none ") && strstr(state, " history=1/2 "));
        free(saved);
        TC_ClickScript(TC_S("Szenario-?"));
        break;
    }
    case 7: TC_ClickScript(TC_S("Kartenbeschreibung-? ...")); break;
    case 8:
        T_ASSERT(ed.dialog != DLG_NONE && !strstr(state, " dialog=none "));
        if (TC_At("Codec fixture with every field set", &x, &y) && TC_At(TC_S("OK-?"), &ox, &oy))
            TC_Script(tc_paste_script, x, y, tc.paste, ox, oy);
        break;
    case 9:
        T_EQ(ed.dialog, DLG_NONE);
        T_STREQ(TC_Desc(), "Zeile eins\nGrüß!e"); /* the caret after the paste was on its last glyph, not past it */
        T_ASSERT(strstr(state, " changed=1 ") != NULL);
        TC_Script("ed_key F4");
        break;
    case 10:
        T_ASSERT(Ed_ScriptShown());
        if (TC_At("function main takes nothing returns nothing", &x, &y))
            TC_Script("ed_click %d %d\ned_key ctrl+a\ned_paste \"%s\"\ned_state", x, y, tc.script);
        break;
    case 11: {
        w3MapFile_t const *j = W3Map_Find(&ed.doc.map, "war3map.j");
        blobFile_t const *b = j ? j->data : NULL;
        T_ASSERT(b && ARRAY_COUNT(b->bytes) == tc.script_len && !memcmp(b->bytes, tc.script_text, tc.script_len));
        T_EQ(ed.doc.history[ed.doc.count - 1].kind, CMD_SCRIPT);
        T_ASSERT(strstr(state, " dialog=scriptgui ") != NULL); /* the map has GUI triggers: the first change warns */
        if (TC_At(TC_S("OK-?"), &x, &y)) TC_Script("ed_click %d %d", x, y);
        break;
    }
    case 12:
        T_EQ(ed.dialog, DLG_NONE);
        TC_CommandFile("ed_key ctrl+s\ned_keydown ctrl+q\n"), te.stage++; /* quits: no te_done comes after */
        break;
    }
}

/* A war3map.j past TC_BIG_SCRIPT bytes that the check before a save passes, written where ed_paste reads it. */
static void TC_BigScript(void) {
    size_t n = 0;
    for (uint32_t i = 0; n < TC_BIG_SCRIPT; i++)
        n += (size_t)snprintf(tc.script_text + n, sizeof(tc.script_text) - n, tc_big_function, i, i);
    n += (size_t)snprintf(tc.script_text + n, sizeof(tc.script_text) - n, "%s", tc_big_main);
    T_ASSERT(n < sizeof(tc.script_text));
    tc.script_len = (uint32_t)n;
    TC_WriteFile(tc.script, tc.script_text, n);
}

TEST(editor, scripts_drive_the_editor_through_com_cmdfile) {
    static char const paste[] = "Zeile eins\nGrüße";
    snprintf(tc.cmdfile, sizeof(tc.cmdfile), "%s", Test_TempPath("editor-control.cmd"));
    snprintf(tc.paste, sizeof(tc.paste), "%s", Test_TempPath("editor-paste.txt"));
    snprintf(tc.script, sizeof(tc.script), "%s", Test_TempPath("editor-paste.j"));
    TC_WriteFile(tc.paste, paste, sizeof(paste) - 1);
    TC_BigScript();
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy"); /* the clipboard is the video subsystem's */
    T_ASSERT(!SDL_InitSubSystem(SDL_INIT_VIDEO));
    FOR_LOOP(e, sizeof(tc_editions) / sizeof(*tc_editions)) {
        tc.edition = e;
        TE_Begin(TC_StepEdit);
        Cvar_Set("fs_expansion", tc_editions[e].expansion);
        Cvar_Set("te_done", "0");
        Cvar_Set("com_cmdfile", tc.cmdfile);
        TE_Run(tc_editions[e].map);
        T_EQ(te.stage, 13u);
        uint32_t size = 0;
        uint8_t *saved = TE_ReadSaved(tc_editions[e].saved, &size);
        T_ASSERT(saved != NULL && size != tc.saved); /* Ctrl+S kept the new description */
        free(saved);
        SDL_SetModState(KMOD_NONE); /* the last Ctrl went down and never up: the editor had quit */
    }
    Cvar_Set("com_cmdfile", "");
    Cvar_Set("fs_expansion", "0");
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

/* ------------------------------------------------------------------------------------------------ the host's input */

/* The editor's event handler: counts every event, keeps the first TC_MAX_EVENTS. */
static void TC_Event(SDL_Event const *e) {
    if (tc.num_events < TC_MAX_EVENTS) tc.events[tc.num_events] = *e;
    tc.num_events++;
}

/* One frame of the host's loop: the buffer runs, then the events it queued go to the editor. */
static uint32_t TC_Frame(void) {
    tc.num_events = 0;
    Cbuf_Execute();
    CL_EditorInputFrame(TC_Event);
    return tc.num_events;
}

static bool TC_Key(uint32_t i, uint32_t type, SDL_Keycode sym, uint16_t mod) {
    SDL_KeyboardEvent const *k = &tc.events[i].key;
    return k->type == type && k->keysym.sym == sym && k->keysym.mod == mod;
}

static bool TC_Button(uint32_t i, uint32_t type, uint8_t button, uint8_t clicks, int x, int y) {
    SDL_MouseButtonEvent const *b = &tc.events[i].button;
    return b->type == type && b->button == button && b->clicks == clicks && b->x == x && b->y == y;
}

static bool TC_Motion(uint32_t i, int x, int y, int xrel, uint32_t state) {
    SDL_MouseMotionEvent const *m = &tc.events[i].motion;
    return m->type == SDL_MOUSEMOTION && m->x == x && m->y == y && m->xrel == xrel && m->state == state;
}

/* The host's commands queue what SDL sends for a hand: a move with its distance and the buttons held, a click's press
 * and release a frame apart, a double click's second pair with 2 clicks, keys with the modifiers held at each (and
 * SDL's own modifier state after them), a modifier held across commands, typed text cut at characters, the wheel. A
 * pixel off the window, a bad click count, a key SDL does not know and a file that does not read or holds a NUL queue
 * nothing, and the script goes on in the same frame; a frame takes CL_EDIN_QUEUE events at most. */
TEST(editor, scripted_input_queues_events_as_sdl_sends_them) {
    static char const text[] = "Grüße aus Lordaeron, ein Sat–über 31 Bytes"; /* the dash is bytes 30 to 32 */
    char line[MAX_PATHLEN * 2], got[sizeof(text)] = "", big[TC_TYPED + 9];
    PATHSTR nul;
    TE_Begin(NULL); /* the stand-in renderer's window, TE_WINDOW_W by TE_WINDOW_H */
    CL_EditorInputInit();
    Cbuf_AddText("ed_move 100 200\ned_click 300 400 right\ned_key ctrl+shift+z\n");
    T_EQ(TC_Frame(), 1u);
    T_ASSERT(TC_Motion(0, 100, 200, 100, 0));
    T_EQ(TC_Frame(), 2u);
    T_ASSERT(TC_Motion(0, 300, 400, 200, 0) && TC_Button(1, SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, 1, 300, 400));
    T_EQ(TC_Frame(), 1u);
    T_ASSERT(TC_Button(0, SDL_MOUSEBUTTONUP, SDL_BUTTON_RIGHT, 1, 300, 400));
    T_EQ(TC_Frame(), 3u);
    T_ASSERT(TC_Key(0, SDL_KEYDOWN, SDLK_LCTRL, KMOD_LCTRL));
    T_ASSERT(TC_Key(1, SDL_KEYDOWN, SDLK_LSHIFT, KMOD_LCTRL | KMOD_LSHIFT));
    T_ASSERT(TC_Key(2, SDL_KEYDOWN, SDLK_z, KMOD_LCTRL | KMOD_LSHIFT));
    T_EQ(SDL_GetModState() & (KMOD_CTRL | KMOD_SHIFT), KMOD_LCTRL | KMOD_LSHIFT);
    T_EQ(TC_Frame(), 3u);
    T_ASSERT(TC_Key(0, SDL_KEYUP, SDLK_z, KMOD_LCTRL | KMOD_LSHIFT) && TC_Key(1, SDL_KEYUP, SDLK_LSHIFT, KMOD_LCTRL));
    T_ASSERT(TC_Key(2, SDL_KEYUP, SDLK_LCTRL, KMOD_NONE) && !(SDL_GetModState() & (KMOD_CTRL | KMOD_SHIFT)));

    snprintf(line, sizeof(line), "ed_type \"%s\"\ned_wheel -2\n", text);
    Cbuf_AddText(line);
    uint32_t const parts = TC_Frame();
    T_EQ(parts, 2u);
    T_EQ(strlen(tc.events[0].text.text), 30u); /* cut before the dash, not inside it */
    FOR_LOOP(i, parts) {
        cstring_t const part = tc.events[i].text.text;
        T_ASSERT(tc.events[i].type == SDL_TEXTINPUT && *part && strlen(part) <= 31 && (*part & 0xC0) != 0x80);
        strcat(got, part);
    }
    T_STREQ(got, text);
    T_EQ(TC_Frame(), 1u);
    T_ASSERT(tc.events[0].type == SDL_MOUSEWHEEL && tc.events[0].wheel.y == -2);

    snprintf(nul, sizeof(nul), "%s", Test_TempPath("editor-nul.txt"));
    TC_WriteFile(nul, "a\0b", 3);
    snprintf(line, sizeof(line), "ed_move %d 0\ned_click left 0\ned_key ctrl+nokey\ned_paste /no/such/file\n"
             "ed_paste \"%s\"\ned_press\ned_move 10 10\ned_release\ned_dblclick 20 30\n", TE_WINDOW_W, nul);
    Cbuf_AddText(line);
    T_EQ(TC_Frame(), 1u); /* the five that miss wait for nothing */
    T_ASSERT(TC_Button(0, SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 1, 300, 400));
    T_EQ(TC_Frame(), 1u);
    T_ASSERT(TC_Motion(0, 10, 10, -290, SDL_BUTTON_LMASK)); /* a drag */
    T_EQ(TC_Frame(), 1u);
    T_ASSERT(TC_Button(0, SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 1, 10, 10));
    T_EQ(TC_Frame(), 2u);
    T_ASSERT(TC_Motion(0, 20, 30, 10, 0) && TC_Button(1, SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 1, 20, 30));
    T_EQ(TC_Frame(), 1u);
    T_ASSERT(TC_Button(0, SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 1, 20, 30));
    T_EQ(TC_Frame(), 1u);
    T_ASSERT(TC_Button(0, SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, 2, 20, 30));
    T_EQ(TC_Frame(), 1u);
    T_ASSERT(TC_Button(0, SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, 2, 20, 30));

    Cbuf_AddText("ed_keydown shift\ned_keydown shift\ned_keyup shift\n");
    T_EQ(TC_Frame(), 1u);
    T_ASSERT(TC_Key(0, SDL_KEYDOWN, SDLK_LSHIFT, KMOD_LSHIFT) && (SDL_GetModState() & KMOD_LSHIFT));
    T_EQ(TC_Frame(), 0u); /* held already */
    T_EQ(TC_Frame(), 1u);
    T_ASSERT(TC_Key(0, SDL_KEYUP, SDLK_LSHIFT, KMOD_NONE) && !(SDL_GetModState() & KMOD_SHIFT));
    T_EQ(TC_Frame(), 0u);

    /* Commands run straight after one another, with no wait between: the frame takes the seven that fit (32 events
     * each, room asked for 36), the eighth is refused whole */
    memset(big, 'x', sizeof(big) - 1), big[sizeof(big) - 1] = '\0';
    memcpy(big, "ed_type ", 8);
    FOR_LOOP(i, 8) Cmd_ExecuteString(big);
    tc.num_events = 0, CL_EditorInputFrame(TC_Event);
    T_EQ(tc.num_events, 7u * TC_TYPED / 31);
    FOR_LOOP(i, 8) Cbuf_Execute(); /* the waits the seven inserted */
    T_EQ(TC_Frame(), 0u);
}

/* ---------------------------------------------------------------------------------------------- the command buffer */

static void TC_Rec_f(void) { strncat(tc.record, Cmd_ArgsFrom(1), sizeof(tc.record) - strlen(tc.record) - 1); }
static void TC_Insert_f(void) { Cbuf_InsertText("tc_rec 2\ntc_rec 3"); }

static void TC_Commands(void) {
    test_commands_setup();
    if (!Cmd_Exists("tc_rec")) Cmd_AddCommand("tc_rec", TC_Rec_f), Cmd_AddCommand("tc_insert", TC_Insert_f);
    tc.record[0] = '\0';
}

/* wait N holds the rest of the buffer for N frames (Cbuf_Execute calls), wait alone and a bad N for one; the lines a
 * command inserts run before the line after it; a line past the 1024 bytes a line holds is refused, the next runs. */
TEST(commands, wait_insert_and_long_lines_keep_a_script_in_order) {
    char line[1200];
    TC_Commands();
    Cbuf_AddText("tc_rec 1;tc_insert;tc_rec 4\nwait 3\ntc_rec 5\nwait\ntc_rec 6\nwait 0\ntc_rec 7\n");
    Cbuf_Execute();
    T_STREQ(tc.record, "1234");
    Cbuf_Execute(), Cbuf_Execute();
    T_STREQ(tc.record, "1234");
    Cbuf_Execute();
    T_STREQ(tc.record, "12345");
    Cbuf_Execute();
    T_STREQ(tc.record, "123456");
    Cbuf_Execute();
    T_STREQ(tc.record, "1234567");
    memset(line, 'x', sizeof(line)), memcpy(line, "tc_rec ", 7);
    line[sizeof(line) - 2] = '\n', line[sizeof(line) - 1] = '\0';
    Cbuf_AddText(line);
    Cbuf_AddText("tc_rec 8\n");
    Cbuf_Execute();
    T_STREQ(tc.record, "12345678");
}

/* A command file past Quake 2's 4096-byte read and 8 KB buffer runs whole and in order, its wait holding the rest for
 * the next frame, and is deleted; one larger than the buffer's free room is refused, logged, and deleted too. exec
 * takes a file as large by its absolute path, after the lines already in the buffer. */
TEST(commands, command_files_run_whole_past_4096_bytes) {
    static char text[0x21000]; /* past the buffer's 128 KB */
    PATHSTR cfg;
    char line[MAX_PATHLEN + 16];
    size_t n = 0;
    TC_Commands();
    snprintf(tc.cmdfile, sizeof(tc.cmdfile), "%s", Test_TempPath("big.cmd"));
    FOR_LOOP(i, TC_BIG_LINES) n += (size_t)snprintf(text + n, sizeof(text) - n, "tc_rec %c\n", 'a' + i % 26);
    n += (size_t)snprintf(text + n, sizeof(text) - n, "wait\ntc_rec Z\n");
    T_ASSERT(n > 8192);
    TC_CommandFile(text);
    Cvar_Set("com_cmdfile", tc.cmdfile);
    T_ASSERT(Com_RunCommandFile());
    T_EQ(strlen(tc.record), (size_t)TC_BIG_LINES);
    T_EQ(tc.record[TC_BIG_LINES - 1], 'a' + (TC_BIG_LINES - 1) % 26);
    T_ASSERT(!Com_RunCommandFile()); /* deleted */
    Cbuf_Execute();
    T_EQ(tc.record[TC_BIG_LINES], 'Z');

    snprintf(cfg, sizeof(cfg), "%s", Test_TempPath("big.cfg"));
    TC_WriteFile(cfg, text, n);
    tc.record[0] = '\0';
    T_ASSERT(snprintf(line, sizeof(line), "exec \"%s\"\ntc_rec !\n", cfg) < (int)sizeof(line));
    Cbuf_AddText(line);
    Cbuf_Execute();
    T_ASSERT(strlen(tc.record) == TC_BIG_LINES + 1 && tc.record[0] == '!'); /* exec adds the file at the end */
    Cbuf_Execute();
    T_EQ(tc.record[TC_BIG_LINES + 1], 'Z');

    for (n = 0; n + 10 < sizeof(text); n += 9) memcpy(text + n, "tc_rec Q\n", 9);
    text[n] = '\0';
    tc.record[0] = '\0';
    TC_CommandFile(text);
    T_ASSERT(Com_RunCommandFile());
    Cbuf_Execute();
    T_STREQ(tc.record, "");
    T_ASSERT(!Com_RunCommandFile());
    Cvar_Set("com_cmdfile", "");
}

