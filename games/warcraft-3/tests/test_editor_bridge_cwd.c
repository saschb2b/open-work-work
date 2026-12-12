/*
 * test_editor_bridge_cwd.c - the live AI bridge's session.json names the editor's working folder
 * (client/cl_editor_bridge.c, docs/editor/ai-bridge.md). The `screenshot` command writes `screenshots/shotNNNN.jpg`
 * relative to that folder, and `tools/oww.py editor --shot` looked in the user folder instead, so it never found
 * the picture. The test runs the host's real loop with ed_bridge set, as a launched editor does.
 */
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define TB_GETCWD _getcwd
#else
#include <unistd.h>
#define TB_GETCWD getcwd
#endif

#include "test_editor.h"

#define TB_TEXT 2048 // bytes; session.json and the working folder in JSON fit well inside

static char tb_bridge[TB_TEXT];

static void TB_Step(void) {
    char path[TB_TEXT + 32], text[TB_TEXT], cwd[TB_TEXT], want[TB_TEXT + 16];
    if (!ed.doc.open || te.stage) return;
    snprintf(path, sizeof(path), "%s/session.json", tb_bridge);
    FILE *f = fopen(path, "rb");
    T_NOT_NULL(f);
    size_t const n = f ? fread(text, 1, sizeof(text) - 1, f) : 0;
    if (f) fclose(f);
    text[n] = '\0';
    T_NOT_NULL(TB_GETCWD(cwd, sizeof(cwd)));
    for (char *p = cwd; *p; p++) if (*p == '\\') *p = '/';
    snprintf(want, sizeof(want), "\"cwd\":\"%s\"", cwd);
    T_NOT_NULL(strstr(text, want));
    TE_Close(), te.stage++;
}

TEST(editor_bridge_cwd, session_json_names_the_folder_screenshots_are_written_under) {
    TE_Begin(TB_Step);
    snprintf(tb_bridge, sizeof(tb_bridge), "%s/bridge-cwd", te.home);
    Cvar_Set("ed_bridge", tb_bridge);
    TE_Run(TE_PATHING);
    T_EQ(te.stage, 1u);
    Cvar_Set("ed_bridge", "");
}
