/*
 * ed_import_preview.h - the Import Manager's preview of the chosen file (ed_import_preview.c,
 * docs/editor/import-preview.md): an image as a thumbnail with its size, a sound with Play and Stop, its format and
 * its length, any other file a line that it has no preview. World Editor 1.29.2's Import Manager has none; the editor
 * shows what a file is before a field or a trigger names it. ed_import.c draws it under its list.
 */
#ifndef ed_import_preview_h
#define ed_import_preview_h

#include "ed_local.h"

/* What the preview shows of a file, by the type the list gives it (ed_import.c's ed_imp_types). */
typedef enum { IMPV_NONE, IMPV_IMAGE, IMPV_SOUND, IMPV_MODEL } edImpView_t;

void Ed_ImportPreviewLoad(void);
/* The strip under the list, h pixels high; name: the chosen file's path in the archive, NULL: none chosen. */
void Ed_ImportPreview(cstring_t name, edImpView_t view, float h);
/* A file of the map has new bytes (ed_assets.c): a sound's format and length are read again. */
void Ed_ImportPreviewForget(void);

#endif
