/*
 * t_game_error.c - the game module's side of gi.error never returning (issue #479, docs/architecture/runtime.md#errors).
 * G_Spawn at the edict cap is not an error: it returns NULL and its callers skip the effect, missile or marker. The
 * engine-side tests in games/warcraft-3/tests/test_game_error.c arm the frame a drop unwinds to and call the helper here.
 */
#ifdef BZ_TESTS

#include <setjmp.h>
#include <stdarg.h>

#include "test.h"
#include "../g_local.h"

void setup_test_world(void);

static jmp_buf spawn_frame;
static char spawn_error[256];

/* Stands in for the import: records the text and never returns, as PF_error. */
static void __attribute__((noreturn)) spawn_error_import(cstring_t fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vsnprintf(spawn_error, sizeof(spawn_error), fmt, args);
    va_end(args);
    longjmp(spawn_frame, 1);
}

/* For test_game_error.c: a saved destructable whose map placement is gone (the test world places no doodads), restored
 * as LoadGame does. The engine side catches the drop; the next test's reset clears the edict. */
void G_TestRestoreUnplacedDestructable(void) {
    static DestructableData_t const data = { .file = "Doodads\\Test\\Test" };
    edict_t *ent;
    destructable_t *dstr;
    setup_test_world();
    ent = G_Spawn();
    ent->class_id = MAKEFOURCC('L', 'T', 'l', 't');
    ent->data.DestructableData = &data;
    dstr = G_AddDestructable(ent);
    dstr->map_placed = true, dstr->editor_id = 0xdead;
    G_RestoreDestructableData(ent);
}

/* About forty callers skip their effect when G_Spawn has no slot, so a full edict table is not a reason to end the
 * game. G_Spawn used to report it through gi.error, which now drops the session. */
TEST(wc3_game_error, spawn_at_the_edict_cap_returns_null_without_an_error) {
    struct game_import const saved = gi;
    int const cap = globals.max_edicts;
    edict_t *volatile ent = NULL;
    uint32_t volatile made = 0;
    setup_test_world();
    globals.max_edicts = globals.num_edicts + 8;
    spawn_error[0] = '\0';
    gi.error = spawn_error_import;
    if (!setjmp(spawn_frame)) {
        while ((ent = G_Spawn()) && made < 100000) made++;
    }
    gi = saved;
    globals.max_edicts = cap;
    T_STREQ(spawn_error, "");
    T_NULL((edict_t *)ent);
    T_ASSERT(made >= 8);
}

#endif
