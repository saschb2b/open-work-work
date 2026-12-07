/*
 * ed_clickhelp.c - World Editor 1.29.2's click helpers (docs/editor/click-helpers.md). A doodad, destructable or unit
 * whose row says useClickHelper (a flock of birds high above its spot, a fire, a circle of power: 46 types of 1.29.2)
 * gets World Editor's helper model on its position, so a click finds it: [WorldEditArt] ClickHelper at [WorldEditMisc]
 * ClickHelperScale in [WorldEditColors] ClickHelperColor, all of UI\WorldEditData.txt. A click on the helper picks
 * its placement (ed_models.c gives both one pick). The View menu's switch for them is this editor's own: its text is
 * OWWSTRING_MENU_CLICKHELPERS of UI\OpenWorkWorkEditStrings.txt, World Editor's data having none.
 */
#include "ed_clickhelp.h"
#include "ed_script.h"
#include <stdlib.h>

/* The editor's own text: its section and key in UI\OpenWorkWorkEditStrings.txt (games/warcraft-3/share). */
static cstring_t const ed_help_string[2] = { "OpenWorkWorkEditStrings", "OWWSTRING_MENU_CLICKHELPERS" };

static struct {
    PATHSTR path;               /* [WorldEditArt] ClickHelper; empty where the file lacks it (logged) */
    float scale;                /* [WorldEditMisc] ClickHelperScale; 0 where the file lacks it (logged): none drawn */
    color32_t color;            /* [WorldEditColors] ClickHelperColor, its alpha the helper's opacity */
    model_t *model;             /* loaded when the open map first shows a helper, released when it closes */
    bool tried;                 /* the load was tried for this map: a failure is logged once */
    nk_bool hidden;             /* the View menu's switch; shown when the editor starts, as World Editor shows them */
    char text[ED_MAX_STRING];   /* the switch's text */
} edh;

/* A key of UI\WorldEditData.txt; NULL, logged, when the file loaded without it. */
static cstring_t Ed_HelpKey(stbIniCache_t const *data, cstring_t section, cstring_t key) {
    cstring_t const v = data ? Stb_IniCacheFind(data, section, key) : NULL;
    if (data && !v) fprintf(stderr, "editor: UI\\WorldEditData.txt has no %s in [%s]\n", key, section);
    return v;
}

/* The helper's model, scale and colour ("A,R,G,B"), and the switch's text; data is NULL when UI\WorldEditData.txt
 * did not load. Without a model, a scale or a colour no helper is drawn. */
void Ed_LoadClickHelp(stbIniCache_t const *data) {
    cstring_t const model = Ed_HelpKey(data, "WorldEditArt", "ClickHelper");
    cstring_t const scale = Ed_HelpKey(data, "WorldEditMisc", "ClickHelperScale");
    cstring_t const color = Ed_HelpKey(data, "WorldEditColors", "ClickHelperColor");
    int c[4] = { 0 };
    char *own = Ed_ReadText("UI\\OpenWorkWorkEditStrings.txt");
    stbIniCache_t mine = { 0 };
    snprintf(edh.path, sizeof(edh.path), "%s", model ? model : "");
    edh.scale = scale && color && sscanf(color, "%d,%d,%d,%d", &c[0], &c[1], &c[2], &c[3]) == 4 ? (float)atof(scale) : 0;
    if (color && !edh.scale) fprintf(stderr, "editor: ClickHelperColor \"%s\" is not A,R,G,B\n", color);
    edh.color = MAKE(color32_t, BZ_CLAMP_U8(c[1]), BZ_CLAMP_U8(c[2]), BZ_CLAMP_U8(c[3]), BZ_CLAMP_U8(c[0]));
    cstring_t const text = own && Stb_IniCacheLoadBuffer(&mine, own) ? Stb_IniCacheFind(&mine, ed_help_string[0], ed_help_string[1]) : NULL;
    if (!text) fprintf(stderr, "editor: UI\\OpenWorkWorkEditStrings.txt has no %s\n", ed_help_string[1]);
    snprintf(edh.text, sizeof(edh.text), "%s", text ? text : ed_help_string[1]);
    Stb_IniCacheFree(&mine);
    free(own);
}

/* The open map's helper model let go with its other models. */
void Ed_ClickHelpClose(void) {
    if (edh.model) ed.re->ReleaseModel(edh.model);
    edh.model = NULL, edh.tried = false;
}

/* The click helper of a placement's entity, into out: the helper's model on the placement's position at the helper's
 * own scale and colour. False while the switch hides them, and where the data gives no helper or its model does not
 * load (logged once a map). */
bool Ed_ClickHelper(renderEntity_t const *of, renderEntity_t *out) {
    modelInfo_t info;
    if (edh.hidden || !edh.path[0] || edh.scale <= 0) return false;
    if (!edh.tried) {
        edh.tried = true, edh.model = ed.re->LoadModel(edh.path);
        if (edh.model && !ed.re->GetModelInfo(edh.model, &info)) ed.re->ReleaseModel(edh.model), edh.model = NULL;
        if (!edh.model) fprintf(stderr, "editor: World Editor's ClickHelper %s does not load; none are drawn\n", edh.path);
    }
    if (!edh.model) return false;
    *out = (renderEntity_t){ .origin = of->origin, .model = edh.model, .angle = of->angle, .scale = edh.scale,
                             .owner = of->owner, .team = of->team, .tint = edh.color, .tint_valid = true };
    ed.re->SetEntityAnimFrame(edh.model, "stand", out);
    return true;
}

/* The View menu's row: ticked while the helpers show. */
void Ed_ClickHelpMenu(void) {
    nk_bool shown = !edh.hidden;
    nk_checkbox_label(ed.nk, edh.text, &shown);
    edh.hidden = !shown;
}
