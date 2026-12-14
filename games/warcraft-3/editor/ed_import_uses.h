/*
 * ed_import_uses.h - the Import Manager's Find Uses (ed_import_uses.c, docs/editor/import-uses.md): what in the map
 * names an imported file (W3_ImportUsers), a Console row each that opens its place: an object's field in the Object
 * Editor, a sound in the Sound Editor. ed_import.c's Edit menu and [ImportDialog]'s Used count run it.
 */
#ifndef ed_import_uses_h
#define ed_import_uses_h

#include "ed_local.h"
#include "games/warcraft-3/common/w3_imports.h"

/* The menu item's text, the editor's own (OWWSTRING_IMPORTUSES); read with the module's strings. */
extern char ed_imu_menu[ED_MAX_STRING];

void Ed_ImportUsesLoad(void);
/* The uses of an archive path as Console rows, then a head row with the count, the Console to the front; the count. */
uint32_t Ed_ImportFindUses(cstring_t name);

#endif
