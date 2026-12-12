/*
 * ed_tools.c - the rest of World Editor's toolbar as far as the editor has what the buttons do
 * (docs/editor/toolbar.md). After Undo and Redo, [WorldEditArt] of UI\WorldEditData.txt lists ToolBarIcon_Select and
 * the ToolBarIcon_Module_ run before ToolBarIcon_TestMap; the toolbar had none of them, so the Trigger Editor, the
 * Sound Editor, the Object Editor and the Import Manager were reached through the Module menu or a function key
 * only, and nothing showed that a brush was up. The Selection Brush puts down the brush or the object a click would
 * place, and is marked (SelectedButtonOverlay) while none is up; the Terrain Editor's button is marked while the map
 * is the main window, the Trigger Editor's while the script is.
 * TODO: World Editor 1.29.2 also has buttons for its Campaign Editor, AI Editor and Object Manager, which the editor
 * does not have. Its toolbar's order is its code's; this is [WorldEditArt]'s, not compared. P for the pathing view is
 * from memory of World Editor, whose keys are in its program, not in its data.
 */
#include "ed_tools.h"
#include "ed_chrome.h"
#include "ed_doodad.h"
#include "ed_import.h"
#include "ed_object.h"
#include "ed_region.h"
#include "ed_script.h"
#include "ed_sound.h"
#include "ed_unit.h"

#define ED_TOOLS_PATHING_KEY SDLK_p // the View menu's Pathing; World Editor's, from memory

static bool Ed_ToolsSelecting(void) { return ed.brush.tool < 0 && edd.object < 0 && edu.object < 0 && !edr.add; }
/* The brush, or the object or region a click would make, goes down; what is selected stays. */
static void Ed_ToolsSelect(void) { ed.brush.tool = -1, edd.object = edu.object = -1, edr.add = false; }
static bool Ed_ToolsTerrain(void) { return ed.doc.open && !Ed_ScriptShown(); }

/* A toolbar slot: its icon's key in [WorldEditArt] (NULL: a gap), its tooltip's string, what a click runs, whether it
 * can (NULL: always), and whether it is the marked one (NULL: never). */
static struct {
    cstring_t art, tip;
    void (*run)(void);
    bool (*can)(void), (*on)(void);
} const ed_more[ED_TOOLS_MORE] = {
    { NULL },
    { "ToolBarIcon_Select", "WESTRING_TOOLBAR_SELECT", Ed_ToolsSelect, Ed_HasMap, Ed_ToolsSelecting },
    { NULL },
    { "ToolBarIcon_Module_Terrain", "WESTRING_MODULE_TERRAIN", Ed_CmdCloseModule, Ed_ScriptShown, Ed_ToolsTerrain },
    { "ToolBarIcon_Module_Script", "WESTRING_MODULE_SCRIPTS", Ed_CmdScriptsToggle, Ed_HasMap, Ed_ScriptShown },
    { "ToolBarIcon_Module_Sound", "WESTRING_MODULE_SOUND", Ed_SoundOpen, Ed_HasMap },
    { "ToolBarIcon_Module_ObjectEditor", "WESTRING_MODULE_OBJEDIT", Ed_ObjOpen, Ed_ObjCan },
    { "ToolBarIcon_Module_ImportManager", "WESTRING_MODULE_IMPORT", Ed_ImportOpen, Ed_HasMap },
};

/* Each slot's tooltip and GL texture (0: a gap, or a key the data lacks). */
static struct {
    char tip[ED_TOOLS_MORE][ED_MAX_STRING];
    uint32_t gl[ED_TOOLS_MORE];
} edt;

void Ed_LoadTools(stbIniCache_t const *strings) {
    FOR_LOOP(i, ED_TOOLS_MORE) if (ed_more[i].art) Ed_Resolve(strings, ed_more[i].tip, edt.tip[i]);
}

void Ed_ToolsInit(stbIniCache_t const *data) {
    FOR_LOOP(i, ED_TOOLS_MORE) {
        cstring_t const icon = data && ed_more[i].art ? Stb_IniCacheFind(data, "WorldEditArt", ed_more[i].art) : NULL;
        if (data && ed_more[i].art && !icon)
            fprintf(stderr, "editor: UI\\WorldEditData.txt has no %s in [WorldEditArt]\n", ed_more[i].art);
        edt.gl[i] = icon ? ed.re->GetTextureGLName(ed.re->LoadTexture(icon)) : 0;
    }
}

void Ed_ToolsMore(bool modal) {
    FOR_LOOP(i, ED_TOOLS_MORE) {
        nk_layout_row_push(ed.nk, ed_more[i].art ? ED_TOOL_W : ED_TOOL_GAP);
        if (!ed_more[i].art) {
            Edp_ToolbarSeparator(ed.nk); /* a rule between groups, as Unity's and Unreal's toolbars have */
            continue;
        }
        struct nk_rect const r = nk_widget_bounds(ed.nk);
        bool const on = ed_more[i].on && ed_more[i].on();
        /* the marked one can be what it is already (the Terrain Editor while the map is up): it shows whole */
        bool const can = !modal && (on || !ed_more[i].can || ed_more[i].can());
        if (Ed_ToolButton(edt.gl[i], edt.tip[i], can) && (!ed_more[i].can || ed_more[i].can())) ed_more[i].run();
        if (on) Ed_ChromeMark(r);
    }
}

void Ed_ToolsViewKey(uint32_t layer) {
    nk_label(ed.nk, layer == LAYER_PATHING ? SDL_GetKeyName(ED_TOOLS_PATHING_KEY) : "", NK_TEXT_RIGHT);
}

bool Ed_ToolsKey(SDL_Event const *e) {
    if (e->key.keysym.sym != ED_TOOLS_PATHING_KEY || (e->key.keysym.mod & (KMOD_CTRL | KMOD_ALT)) || !ed.doc.open ||
        Ed_ScriptTyping())
        return false;
    ed.layers[LAYER_PATHING] = !ed.layers[LAYER_PATHING];
    return true;
}
