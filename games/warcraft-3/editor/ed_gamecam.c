/*
 * ed_gamecam.c - World Editor's View > Snap to Game Camera (docs/editor/game-camera.md): the view takes the angle of
 * attack, rotation, roll, distance and field of view a game starts with and keeps its target, so a view that a camera
 * turned (View Selected Camera, Camera Properties' preview) or that was zoomed is the game's again on the same spot.
 * The item is WESTRING_MENU_GAMECAMERASNAP; the values are the bj_CAMERA_DEFAULT_* constants of the edition's
 * Scripts\Blizzard.j, the script's own name for the game's camera. TODO: World Editor 1.29.2's key for the command is
 * in World Editor.exe, not in its data; Ctrl+Shift+C is not compared.
 */
#include "ed_gamecam.h"
#include "ed_region.h"

#define ED_GAMECAM_KEY SDLK_c // with Ctrl and Shift; plain C is the Layer menu's Cameras

/* The camera fields the view takes (ed_view.c's Ed_SetView) and the Blizzard.j constant each comes from. */
static struct {
    cstring_t name;
    size_t at;
} const ed_gamecam_schema[] = {
    { "bj_CAMERA_DEFAULT_DISTANCE", offsetof(w3cCamera_t, distance) },
    { "bj_CAMERA_DEFAULT_AOA", offsetof(w3cCamera_t, aoa) },
    { "bj_CAMERA_DEFAULT_FOV", offsetof(w3cCamera_t, fov) },
    { "bj_CAMERA_DEFAULT_ROLL", offsetof(w3cCamera_t, roll) },
    { "bj_CAMERA_DEFAULT_ROTATION", offsetof(w3cCamera_t, rotation) },
};

/* The command as loaded: its View menu text, World Editor's word for Shift in a key, the game's camera, and whether
 * Blizzard.j gave every value (without them the item is greyed). */
static struct {
    char item[ED_MAX_STRING], shift[ED_MAX_STRING];
    w3cCamera_t cam;
    bool ok;
} ed_gamecam;

/* The game's default camera out of a Blizzard.j: each constant's value where the script declares it ("constant integer
 * bj_CAMERA_DEFAULT_AOA = 304"). False, each missing one logged, when the script lacks any. */
bool Ed_GameCamParse(cstring_t script, w3cCamera_t *out) {
    bool ok = true;
    *out = (w3cCamera_t){ 0 };
    FOR_LOOP(i, sizeof(ed_gamecam_schema) / sizeof(*ed_gamecam_schema)) {
        cstring_t const name = ed_gamecam_schema[i].name, at = script ? strstr(script, name) : NULL;
        float *value = (float *)((uint8_t *)out + ed_gamecam_schema[i].at);
        if (at && sscanf(at + strlen(name), " = %f", value) == 1) continue;
        fprintf(stderr, "editor: Scripts\\Blizzard.j declares no %s; Snap to Game Camera cannot run\n", name);
        ok = false;
    }
    return ok;
}

void Ed_LoadGameCam(stbIniCache_t const *ini) {
    char *script = Ed_ReadText("Scripts\\Blizzard.j");
    Ed_Resolve(ini, "WESTRING_MENU_GAMECAMERASNAP", ed_gamecam.item);
    Ed_Resolve(ini, "WESTRING_HOTKEY_MOD_SHIFT", ed_gamecam.shift);
    ed_gamecam.ok = Ed_GameCamParse(script, &ed_gamecam.cam);
    free(script);
}

static bool Ed_GameCamCan(void) { return ed.doc.open && ed_gamecam.ok; }

/* The game's camera on the view's own target. */
void Ed_GameCamSnap(void) {
    w3cCamera_t cam = ed_gamecam.cam;
    cam.target[0] = ed.cam.pos.x, cam.target[1] = ed.cam.pos.y;
    Ed_SetView(&cam);
}

/* The item's row in the View menu, as ed_ui.c's Ed_Menu lays out an item: its text, then its key, which gets half the
 * row: the German "STRG+Umschalttaste+C" is wider than the 28 in 100 a Ctrl key takes there. */
void Ed_GameCamMenu(void) {
    char keys[3 * ED_MAX_STRING];
    bool const can = Ed_GameCamCan();
    snprintf(keys, sizeof(keys), "%s%s%s", Ed_Text(S_HOTKEY_CTRL), ed_gamecam.shift, SDL_GetKeyName(ED_GAMECAM_KEY));
    nk_layout_row(ed.nk, NK_DYNAMIC, nk_widget_height(ed.nk), 2, (float[]){ 0.5f, 0.5f });
    if (!can) Ed_Grey(true);
    bool const hit = nk_menu_item_label(ed.nk, ed_gamecam.item, NK_TEXT_LEFT);
    nk_label(ed.nk, keys, NK_TEXT_RIGHT);
    if (!can) Ed_Grey(false);
    if (hit) Ed_GameCamSnap();
}

/* Ctrl+Shift+C on the map runs the command; true when the key was its. */
bool Ed_GameCamKey(SDL_Event const *e) {
    uint16_t const mod = e->key.keysym.mod;
    if (e->key.keysym.sym != ED_GAMECAM_KEY || !(mod & KMOD_CTRL) || !(mod & KMOD_SHIFT) || !Ed_GameCamCan()) return false;
    Ed_GameCamSnap();
    return true;
}
