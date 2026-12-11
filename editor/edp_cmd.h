/*
 * edp_cmd.h - game-neutral command registry, customizable keybindings and fuzzy Command Palette (Ctrl+K) for the
 * editor platform (editor/). Domain modules register actions once at startup; menus, key dispatch and the Command
 * Palette all consume the same single source of truth.
 */
#ifndef edp_cmd_h
#define edp_cmd_h

#include <SDL2/SDL.h>
#include "editor/edp_nk.h"
#include "common/shared.h"

#define EDP_MAX_COMMANDS 256     // registered actions across platform and domain modules
#define EDP_MAX_PROVIDERS 8      // pluggable asset/object search providers shown inside the Command Palette
#define EDP_PALETTE_MAX_HITS 64  // maximum visible ranked results inside the Command Palette list
#define EDP_CMD_ID_MAX 64        // bytes; stable command identifier ("file.save", "view.theme")
#define EDP_CMD_TEXT_MAX 128     // bytes; localized command label or category
#define EDP_CMD_QUERY_MAX 128    // bytes; live search filter string in Command Palette

/* One registered command. Shortcut uses SDLK_* and SDL KMOD_CTRL/KMOD_SHIFT/KMOD_ALT masks. */
typedef struct {
    char id[EDP_CMD_ID_MAX];
    char category[EDP_CMD_ID_MAX];
    char label[EDP_CMD_TEXT_MAX];
    SDL_Keycode key;
    uint16_t mods;
    bool plain_text_blocked;     /* true for plain letter/Delete keys that should not fire while typing in a text box */
    void (*run)(void *user);
    bool (*can)(void *user);     /* optional: NULL means always enabled */
    bool (*checked)(void *user); /* optional: NULL means stateless action, else toggle */
    void *user;
} edpCmd_t;

/* One search result emitted by an external Command Palette search provider (e.g. jump to unit/object/map). */
typedef struct {
    char category[EDP_CMD_ID_MAX];
    char label[EDP_CMD_TEXT_MAX];
    char detail[EDP_CMD_ID_MAX];
    int32_t score;
    void (*run)(void *user, uint32_t index);
    void *user;
    uint32_t index;
} edpPaletteHit_t;

typedef struct {
    cstring_t name;
    void (*search)(cstring_t query, edpPaletteHit_t *out, uint32_t *count, uint32_t max, void *user);
    void *user;
} edpPaletteProvider_t;

void Edp_CmdInit(void);
void Edp_CmdShutdown(void);
bool Edp_CmdRegister(edpCmd_t const *cmd);
edpCmd_t *Edp_CmdFind(cstring_t id);
uint32_t Edp_CmdCount(void);
edpCmd_t const *Edp_CmdAt(uint32_t index);
bool Edp_CmdBind(cstring_t id, SDL_Keycode key, uint16_t mods);
bool Edp_CmdRun(cstring_t id);
bool Edp_CmdDispatch(SDL_Event const *e, bool typing);
void Edp_CmdFormatKey(SDL_Keycode key, uint16_t mods, char *out, size_t size);
int32_t Edp_FuzzyScore(cstring_t query, cstring_t text);
bool Edp_PaletteRegisterProvider(edpPaletteProvider_t const *provider);
void Edp_PaletteOpen(void);
void Edp_PaletteClose(void);
bool Edp_PaletteIsOpen(void);
bool Edp_PaletteEvent(SDL_Event const *e);
void Edp_PaletteDraw(struct nk_context *nk, float win_w, float win_h);

#endif
