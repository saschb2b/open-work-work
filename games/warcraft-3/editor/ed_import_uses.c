/*
 * ed_import_uses.c - Find Uses (docs/editor/import-uses.md): World Editor 1.29.2's Import Manager counts how often the
 * map uses a file ([ImportDialog]'s Used, the question before Delete) but does not say where. Here the uses
 * (w3_imports.c's W3_ImportUsers: sounds, the loading screen, the object data's text fields, the script's strings)
 * go to the Console, one row each, so a file is deleted or moved knowing what still names it. A row of an object
 * opens its field in the Object Editor, a sound's row the Sound Editor on it. The texts are the editor's own
 * (UI\OpenWorkWorkEditStrings.txt), as World Editor has none.
 */
#include "ed_import_uses.h"
#include "ed_console.h"
#include "ed_module.h"
#include "ed_object.h"
#include "ed_ownstr.h"
#include "ed_search.h"
#include "ed_sound.h"
#include "ed_workspace.h"

#define ED_IMU_FIELD 0xFFFFu // a row's field index when the kind's metadata lacks the modification: the object alone
#define ED_IMU_LEVELS 0xFFFu // levels a row's jump carries; a higher one opens the object alone

/* The texts, keys of UI\OpenWorkWorkEditStrings.txt. */
typedef enum { IU_MENU, IU_HEAD, IU_NONE, IU_OBJECT, IU_SOUND, IU_LOAD, IU_SCRIPT, IU_COUNT } edImuString_t;

static cstring_t const ed_imu_keys[IU_COUNT] = {
    [IU_MENU] = "OWWSTRING_IMPORTUSES",
    [IU_HEAD] = "OWWSTRING_IMPORTUSES_HEAD",
    [IU_NONE] = "OWWSTRING_IMPORTUSES_NONE",
    [IU_OBJECT] = "OWWSTRING_IMPORTUSES_OBJECT",
    [IU_SOUND] = "OWWSTRING_IMPORTUSES_SOUND",
    [IU_LOAD] = "OWWSTRING_IMPORTUSES_LOAD",
    [IU_SCRIPT] = "OWWSTRING_IMPORTUSES_SCRIPT",
};

static char ed_imu_text[IU_COUNT][ED_MAX_STRING];
char ed_imu_menu[ED_MAX_STRING];

void Ed_ImportUsesLoad(void) {
    Ed_OwnStrings(ed_imu_keys, IU_COUNT, ed_imu_text);
    snprintf(ed_imu_menu, sizeof(ed_imu_menu), "%s", ed_imu_text[IU_MENU]);
}

/* An object's row: the Object Editor on the object (id a), the kind, level and field index packed in b, the field's
 * value dialog open as a double click on its row opens it; the object alone when its field is not listed. */
static bool Ed_ImuObject(int32_t a, int32_t b) {
    uint32_t const kind = (uint32_t)b >> 28, level = ((uint32_t)b >> 16) & ED_IMU_LEVELS, field = (uint32_t)b & ED_IMU_FIELD;
    if (!Ed_SearchPickObject((w3ObjKind_t)kind, (uint32_t)a)) return false;
    if (field != ED_IMU_FIELD && !Ed_ObjEditField(edoe.data[kind].fields[field].id, level))
        fprintf(stderr, "editor: %.4s no longer shows field %.4s at level %u\n", (char const *)&a, (char const *)&edoe.data[kind].fields[field].id, level);
    return true;
}

/* A sound's row: the Sound Editor up with the sound chosen, if the map still has it. */
static bool Ed_ImuSound(int32_t index, int32_t unused) {
    w3sFile_t const *w3s = Ed_SoundFile();
    (void)unused;
    if (!w3s || (uint32_t)index >= ARRAY_COUNT(w3s->sounds)) return false;
    edsn.sel = index, Ed_SoundOpen();
    return true;
}

/* An object use's field: its index in the kind's metadata, ED_IMU_FIELD when the metadata lacks it. */
static uint32_t Ed_ImuField(w3ImportUse_t const *use) {
    w3ObjField_t const *f = edoe.loaded ? W3_ObjField(&edoe.data[use->at], use->field) : NULL;
    return f ? (uint32_t)(f - edoe.data[use->at].fields) : ED_IMU_FIELD;
}

void Ed_ImportUseText(w3ImportUse_t const *use, char *out, size_t size) {
    char name[2 * ED_MAX_STRING], raw[5] = "";
    w3sFile_t const *w3s = Ed_SoundFile();
    if (use->kind == W3_USE_SOUND) {
        cstring_t const sound = w3s && use->at < ARRAY_COUNT(w3s->sounds) ? w3s->sounds[use->at].name : "";
        return Ed_ModFormat(out, size, ed_imu_text[IU_SOUND], (edArg_t[]){ { 's', 0, sound } }, 1);
    }
    if (use->kind != W3_USE_OBJECT)
        return Ed_ModFormat(out, size, ed_imu_text[use->kind == W3_USE_LOADSCREEN ? IU_LOAD : IU_SCRIPT], (edArg_t[]){ { 'd', use->at, NULL } }, 1);
    uint32_t const index = Ed_ImuField(use);
    memcpy(raw, &use->field, 4);
    Ed_ObjName((w3ObjKind_t)use->at, use->obj, use->base, name, sizeof(name));
    Ed_ModFormat(out, size, ed_imu_text[IU_OBJECT], (edArg_t[]){ { 's', 0, name }, { 's', 0, index != ED_IMU_FIELD ? edoe.labels[use->at][index] : raw } }, 2);
}

void Ed_ImportUseRow(edpToastKind_t kind, cstring_t text, w3ImportUse_t const *use) {
    if (use->kind == W3_USE_SOUND) return Ed_ConsoleLogAt(kind, text, Ed_ImuSound, (int32_t)use->at, 0);
    if (use->kind != W3_USE_OBJECT || !edoe.loaded) return Ed_ConsoleLog(kind, text);
    int32_t const b = (int32_t)(use->at << 28 | MIN(use->level, ED_IMU_LEVELS) << 16 | Ed_ImuField(use));
    Ed_ConsoleLogAt(kind, text, Ed_ImuObject, (int32_t)use->obj, b);
}

static void Ed_ImuRow(w3ImportUse_t const *use, void *user) {
    char row[ED_CONSOLE_LINE];
    (void)user;
    Ed_ImportUseText(use, row, sizeof(row));
    Ed_ImportUseRow(EDP_TOAST_INFO, row, use);
}

uint32_t Ed_ImportFindUses(cstring_t name) {
    char head[ED_CONSOLE_LINE];
    uint32_t const uses = ed.doc.open ? W3_ImportUses(&ed.doc.map, name) : 0;
    Ed_ModFormat(head, sizeof(head), ed_imu_text[uses ? IU_HEAD : IU_NONE], (edArg_t[]){ { 's', 0, name }, { 'd', uses, NULL } }, 2);
    /* the head last: the Console shows the newest row first, so it stands above its rows, as Map Check's count does */
    if (uses) W3_ImportUsers(&ed.doc.map, name, Ed_ImuRow, NULL);
    Ed_ConsoleLog(EDP_TOAST_INFO, head);
    Ed_WorkspaceActivatePanel("wc3.console");
    return uses;
}
