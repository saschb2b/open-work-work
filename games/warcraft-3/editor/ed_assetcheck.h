/*
 * ed_assetcheck.h - broken asset paths (ed_assetcheck.c, docs/editor/asset-check.md): a model or icon path that
 * neither the open map nor the game data holds, drawn red in the Object Editor, listed by Check Map Assets in the
 * Console, and the InvalidModel stand-in of a placed type reported there with a link to its object. ed_mapcheck.c
 * draws the menu row and registers the command beside Map Check's; ed_object_ui.c tints a value; ed_models.c reports
 * a stand-in; ed_assets.c lets the found paths go when a file of the map changes.
 */
#ifndef ed_assetcheck_h
#define ed_assetcheck_h

#include "ed_local.h"
#include "games/warcraft-3/common/w3_models.h"

#define ED_ASSETCHECK_ROWS 1 // Advanced menu rows: Check Map Assets, after Map Check's

/* Whether a value of a field type names a file nobody has: a path type (icon, model, modelList) whose value, or an
 * element of its comma list, neither the map nor the game data holds. A model's .mdl or a model without an end is
 * looked for as the .mdx the engine reads. "" and "_" name nothing. */
bool Ed_AssetBroken(cstring_t type, cstring_t value);
/* The file n bytes of a path name as the engine reads it: a model's .mdl or a path without an end as the .mdx. */
void Ed_AssetFile(cstring_t path, size_t n, char *out, size_t size);
/* The colour a value draws in: the theme's danger colour when it is broken (with its tip under the pointer), else
 * color; out gets the value with the "(not found)" mark, so the state never rests on colour alone. */
struct nk_color Ed_AssetTint(cstring_t type, cstring_t value, struct nk_color color, char *out, size_t size);
/* The checks on the open map: a Console row per broken path of the map's object data, sounds and loading screen and
 * a note per import nothing names, then the count as a row and a toast; the number of broken paths. */
uint32_t Ed_AssetCheck(void);
/* ed_models.c: a placed type's model does not load and InvalidModel stands in; a warning row that opens the object. */
void Ed_AssetInvalid(uint32_t id, w3ModelTable_t table, cstring_t path);
/* ed_assets.c: the map's files changed, came or went; what was found is looked for again. */
void Ed_AssetCheckForget(void);
/* ed_mapcheck.c: the Advanced menu's row, the command and its Command Palette entry */
void Ed_AssetCheckMenu(void);
void Ed_AssetCheckInit(void);
void Ed_AssetCheckShutdown(void);

#endif
