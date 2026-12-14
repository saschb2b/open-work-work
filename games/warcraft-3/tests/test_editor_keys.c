/*
 * test_editor_keys.c - test_editor.h's keyboard: a key pressed and text typed as the user does, for every editor test.
 * Moved out of test_editor.c, which is at the file size limit; found by name as every test_editor*.c.
 */
#include <stdio.h>

#include "test_editor.h"

/* A key pressed through SDL's own queue, as the window's keyboard sends it: the user's, not the host's scripted
 * input (editorImport_t.EventScripted is false for it). */
void TE_Key(SDL_Keycode sym, uint16_t mod) {
    SDL_PushEvent(&(SDL_Event){ .key = { .type = SDL_KEYDOWN, .state = SDL_PRESSED, .keysym = { .sym = sym, .mod = mod } } });
    te.wait = 1;
}

/* Typed text, handed to the editor's event handler as SDL_PollEvent hands it one; one event holds 31 bytes, so
 * longer text is typed over several steps (ed_type cuts it itself). Not through SDL's queue: sdl2-compat
 * (MSYS2's SDL2) crashed on an SDL_TEXTINPUT that SDL_PushEvent queued, as on test_launcher.c's dropped folders;
 * text the system types is not affected. */
void TE_Type(cstring_t text) {
    SDL_Event e = { .text = { .type = SDL_TEXTINPUT } };
    snprintf(e.text.text, sizeof(e.text.text), "%s", text);
    te.ex.Event(&e);
    te.wait = 1;
}
