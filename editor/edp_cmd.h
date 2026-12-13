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

/* Small line icons drawn inside the palette's kind chips. */
typedef enum {
    EDP_ICON_COMMAND, EDP_ICON_OBJECT, EDP_ICON_POINT, EDP_ICON_TEXT, EDP_ICON_FIELD
} edpPaletteIcon_t;

/* One row of the Command Palette: a command or a provider's hit (jump to an object, a trigger, a placed thing).
 * category is the row's kind chip ("Command", "Unit type"), tinted with tint (alpha 0: the theme's muted text). */
typedef struct {
    char category[EDP_CMD_ID_MAX];
    char label[EDP_CMD_TEXT_MAX];
    char detail[EDP_CMD_ID_MAX];
    int32_t score;
    void (*run)(void *user, uint32_t index);
    void *user;
    uint32_t index;
    struct nk_color tint;
    edpPaletteIcon_t icon;
} edpPaletteHit_t;

/* A search the palette asks at each change of its query: search adds its hits with Edp_PaletteAddHit, which keeps
 * the best max of any number. open, optional, runs as the palette opens: the provider indexes what it searches then,
 * so a keystroke only scores the index. */
typedef struct {
    cstring_t name;
    void (*search)(cstring_t query, edpPaletteHit_t *out, uint32_t *count, uint32_t max, void *user);
    void *user;
    void (*open)(void *user);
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
/* A hit into the list: appended while it has room, else in place of the worst hit when it scores higher. */
void Edp_PaletteAddHit(edpPaletteHit_t *out, uint32_t *count, uint32_t max, edpPaletteHit_t const *hit);
/* The query as if typed (a test's, a script's), the ranked list it gives and how many matched in all. */
void Edp_PaletteSetQuery(cstring_t query);
edpPaletteHit_t const *Edp_PaletteHits(uint32_t *count);
uint32_t Edp_PaletteTotal(void);
void Edp_PaletteOpen(void);
void Edp_PaletteClose(void);
bool Edp_PaletteIsOpen(void);
bool Edp_PaletteEvent(SDL_Event const *e);
void Edp_PaletteDraw(struct nk_context *nk, float win_w, float win_h);
bool Edp_PaletteRow(struct nk_context *nk, edpPaletteHit_t const *hit, bool active, float column);
float Edp_PaletteColumn(struct nk_context *nk, edpPaletteHit_t const *hits, uint32_t count);

#endif
