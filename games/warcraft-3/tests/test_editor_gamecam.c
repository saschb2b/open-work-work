/*
 * test_editor_gamecam.c - the View menu's Snap to Game Camera (games/warcraft-3/editor/ed_gamecam.c,
 * docs/editor/game-camera.md) with test_editor.h's hand, in each edition: the item shows World Editor's text and its
 * key, a click on it and Ctrl+Shift+C give a turned, tilted, zoomed view the camera of the fixture's Scripts\Blizzard.j
 * (1500 away, angle of attack 310, field of view 60, roll 5, rotation 80: none of them retail's) on the target it had,
 * plain C still shows the Camera palette, and a Blizzard.j that lacks a constant gives no camera.
 */
#include <math.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_doodad.h"
#include "games/warcraft-3/editor/ed_gamecam.h"
#include "games/warcraft-3/editor/ed_region.h"

#define TG_SLOP 0.01f // degrees or world units; float error of an angle through the view and back

static struct {
    cstring_t expansion, map;
    char tag;
} const tg_editions[] = {
    { "0", TE_PATHING, 'R' },
    { "1", TE_PATHING_TFT, 'X' },
};

static uint32_t tg_ed;

static cstring_t TG_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tg_editions[tg_ed].tag, out[next++ % 4], ED_MAX_STRING);
}

/* A view no game starts with, on a spot off the map's middle. */
static void TG_Turn(void) {
    static w3cCamera_t const turned = { .target = { 64, -32 }, .rotation = 30, .aoa = 290, .distance = 3000, .fov = 90, .roll = 20 };
    Ed_SetView(&turned);
}

/* Whether the view is the fixture's game camera on the turned view's target. */
static bool TG_Snapped(void) {
    w3cCamera_t v;
    Ed_ViewCamera(&v);
    return v.target[0] == 64 && v.target[1] == -32 && v.distance == 1500 && fabsf(v.aoa - 310) <= TG_SLOP &&
           fabsf(v.fov - 60) <= TG_SLOP && fabsf(v.roll - 5) <= TG_SLOP && fabsf(v.rotation - 80) <= TG_SLOP;
}

static void TG_Step(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !te.renders) break;
        TG_Turn();
        if (TE_Click(TG_T("Ansicht-#"))) te.stage++;
        break;
    case 1:
        if (!TE_Find(TG_T("Zur Spielkamera-#"))) break;
        T_ASSERT(TE_Find(TG_T("STRG-#+UMSCH-#+C")) && !TE_Grey(TG_T("Zur Spielkamera-#")) && !TG_Snapped());
        TE_Click(TG_T("Zur Spielkamera-#")), te.stage++;
        break;
    case 2:
        if (TE_Find(TG_T("Zur Spielkamera-#"))) break; /* the menu closes */
        T_ASSERT(TG_Snapped());
        TG_Turn(), TE_Key(SDLK_c, 0), te.stage++; /* plain C: the Layer menu's Cameras */
        break;
    case 3:
        T_EQ(edd.palette, PALETTE_CAMERAS);
        T_ASSERT(!TG_Snapped());
        TE_Key(SDLK_c, KMOD_LCTRL), te.stage++; /* Ctrl+C alone is not the command either */
        break;
    case 4:
        T_ASSERT(!TG_Snapped());
        TE_Key(SDLK_c, KMOD_LCTRL | KMOD_LSHIFT), te.stage++;
        break;
    case 5:
        T_ASSERT(TG_Snapped());
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, snap_to_game_camera_keeps_the_spot) {
    FOR_LOOP(e, sizeof(tg_editions) / sizeof(*tg_editions)) {
        tg_ed = e;
        TE_Begin(TG_Step);
        Cvar_Set("fs_expansion", tg_editions[e].expansion);
        TE_Run(tg_editions[e].map);
        T_EQ(te.stage, 6u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* The constants are read where the script declares them; one missing gives no camera (logged), not a guess. */
TEST(editor, game_camera_comes_from_blizzard_j) {
    static char const whole[] = "globals\n constant integer bj_CAMERA_DEFAULT_DISTANCE = 1650\n"
                                " constant integer   bj_CAMERA_DEFAULT_AOA=304\n constant integer bj_CAMERA_DEFAULT_FOV = 70\n"
                                " constant integer bj_CAMERA_DEFAULT_ROLL = 0\n constant integer bj_CAMERA_DEFAULT_ROTATION = 90\n"
                                "endglobals\nfunction F takes nothing returns nothing\n call X(bj_CAMERA_DEFAULT_AOA)\nendfunction\n";
    static char const partial[] = "globals\n constant integer bj_CAMERA_DEFAULT_DISTANCE = 1650\nendglobals\n";
    w3cCamera_t cam;
    T_ASSERT(Ed_GameCamParse(whole, &cam));
    T_ASSERT(cam.distance == 1650 && cam.aoa == 304 && cam.fov == 70 && cam.roll == 0 && cam.rotation == 90);
    T_ASSERT(!Ed_GameCamParse(partial, &cam));
    T_ASSERT(!Ed_GameCamParse(NULL, &cam));
}
