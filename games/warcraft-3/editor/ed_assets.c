/*
 * ed_assets.c - the open map's files read before the game data (ed_assets.h, docs/editor/imported-assets.md). The game
 * mounts a map's archive in front of its data, so a model or texture of war3mapImported\ (or one imported under a path
 * the data has) is what it draws. The editor holds the map in memory, imports not yet saved among them, so it hands
 * the engine an overlay (editorImport_t.FS_SetOverlay) that answers a name with the open map's file: the renderer and
 * the mixer read through it as the editor's own reads do. What they cached under a name is let go whenever the file
 * behind it changes, and when a map comes or goes.
 */
#include "ed_assets.h"
#include "ed_models.h"
#include "ed_assetcheck.h"
#include "ed_import_preview.h"
#include "ed_model_view.h"
#include "ed_scen.h"
#include "ed_unit.h"

static struct {
    PATHSTR scope; /* the game path the renderer registered the map under: its loads try "<scope>\<file>" first */
} eda;

/* A file the map holds as bytes: an import, or any file no codec decodes. A decoded file's bytes are those it was
 * read as, which an edit makes stale, so those stay the renderer's own business (UpdateMapFile). An empty file is a
 * protector's placeholder, which the game passes over too. */
static bool Ed_AssetRead(cstring_t name, void const **data, uint32_t *size, void *user) {
    size_t const n = strlen(eda.scope);
    (void)user; /* no map: no files (Ed_Close and a tab's stash zero the document) */
    if (n && !strncasecmp(name, eda.scope, n) && (name[n] == '\\' || name[n] == '/')) name += n + 1;
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, name);
    if (!f || f->data || IS_ARRAY_EMPTY(f->bytes)) return false;
    *data = f->bytes, *size = ARRAY_COUNT(f->bytes);
    return true;
}

void Ed_AssetsInit(void) { ed.ei.FS_SetOverlay(Ed_AssetRead, NULL); }
void Ed_AssetsShutdown(void) { ed.ei.FS_SetOverlay(NULL, NULL), eda.scope[0] = '\0'; }

/* Every file the overlay answers for (or would, after an undo) is let go by name. */
static void Ed_AssetsForget(void) {
    FOR_EACH_ARRAY(w3MapFile_t, f, ed.doc.map.files) if (!f->data) ed.ei.FS_Changed(f->name);
}

void Ed_AssetsOpen(void) {
    snprintf(eda.scope, sizeof(eda.scope), "%s", ed.doc.path);
    Ed_AssetsForget(), Ed_AssetCheckForget();
}

void Ed_AssetsClose(void) {
    Ed_AssetsForget(), Ed_AssetCheckForget(), Ed_ModelViewForget();
    eda.scope[0] = '\0';
}

/* A button whose icon is the file (its extension, left to the renderer, may be missing) loads it again when next
 * drawn: the renderer keeps the old picture under no name for whoever still holds it (R_ForgetTexture), which was
 * the button, so an icon imported over a path the data has showed the data's until the editor started again. */
static void Ed_AssetIcon(edButton_t *b, cstring_t name) {
    size_t const n = strlen(b->icon);
    if (n && !strncasecmp(b->icon, name, n) && (!name[n] || (name[n] == '.' && !strpbrk(name + n, "\\/")))) b->gl = 0;
}

void Ed_AssetChanged(cstring_t name) {
    if (W3_FileKind(name) != W3F_RAW) return; /* war3map.imp, war3map.w3s and the like: nothing draws them */
    ed.ei.FS_Changed(name), Ed_AssetCheckForget(); /* found or not found, the path is looked for again */
    Ed_ModelsClose(), Ed_ImportPreviewForget(), Ed_ModelViewForget();
    FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) Ed_AssetIcon(&o->b, name);
    FOR_EACH_ARRAY(edTechRow_t, r, eds.abilities) Ed_AssetIcon(&r->b, name);
    FOR_EACH_ARRAY(edTechRow_t, r, eds.upgrades) Ed_AssetIcon(&r->b, name);
}
