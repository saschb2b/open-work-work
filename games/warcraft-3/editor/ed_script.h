/*
 * ed_script.h - the map script (ed_script.c, docs/editor/script.md): war3map.j as text in the Trigger Editor's
 * window, a run of typing as one edit, the check World Editor runs before it saves (jass_check, jcheck.c) and its
 * ScriptErrorDialog. ed_local.h includes it; ed_we.c hands it the strings and the layout, ed_doc.c an edit and a save,
 * ed_ui.c the menu items, the window and the dialogs.
 */
#ifndef ed_script_h
#define ed_script_h

#include "common/stb_slk.h"
#include "ed_nuklear.h"
#include "ed_tileset.h"

/* CMD_SCRIPT: one run of typing as the bytes it replaced in war3map.j, from at on, before (old) and after (now). The
 * command owns both. */
typedef struct {
    uint32_t at;
    ARRAY(uint8_t, old);
    ARRAY(uint8_t, now);
} edScriptCmd_t;

/* ed_we.c: a text file of the data as one string; NULL, logged, when the data has no such file. */
char *Ed_ReadText(cstring_t name);

/* ed_script.c */
void Ed_ScriptStrings(stbIniCache_t const *ini);
void Ed_ScriptLayout(stbIniCache_t const *ini);
void Ed_ScriptReset(void);
/* Whatever else changes the document's war3map.j (its bytes, as one edit of its own) calls this after the change and
 * after its Undo and Redo: the window shows the document's script again and the check runs again. */
void Ed_ScriptReload(void);
bool Ed_HasScript(void);
bool Ed_ScriptMissing(void);
bool Ed_ScriptShown(void);
bool Ed_ScriptTyping(void);
void Ed_CmdScripts(void);
void Ed_CmdCloseModule(void);
void Ed_CmdScriptsToggle(void);
bool Ed_ScriptEscape(void);
void Ed_CmdValidate(void);
uint32_t Ed_ScriptValidate(uint32_t *line, char *msg, size_t msgsz);
bool Ed_ScriptReady(bool test);
void Ed_ScriptApply(edScriptCmd_t const *cmd, bool forward);
void Ed_ScriptFree(edScriptCmd_t *cmd);
void Ed_ScriptFrame(void);
void Ed_ScriptDialog(void);
/* A script as text with its line numbers, h pixels high across the row: this window's and the Trigger Editor's. */
void Ed_ScriptBox(struct nk_text_edit *e, float h);

#include "ed_trigger.h"

#endif
