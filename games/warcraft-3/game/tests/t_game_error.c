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
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

static jmp_buf spawn_frame;
static char spawn_error[256];
static slkTestData_t *dest_rows, *dest_saved;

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

/* For save tests that put a destructable record on a class the fixture data has no DestructableData row for (a
 * Peasant, the B00X tree): LoadGame refuses such a record (G_RestoreDestructableData), which now ends the load. Gives
 * id a row until G_TestPopDestructableRow; one at a time. */
void G_TestPushDestructableRow(uint32_t id) {
    static char slk[128]; /* parse_slk_string keeps the text, not a copy */
    snprintf(slk, sizeof(slk), "ID;PWXL;N;E\nC;Y1;X1;K\"ID\"\nC;Y1;X2;K\"file\"\nC;Y2;X1;K\"%.4s\"\nC;Y2;X2;K\"Tree\"\nE\n",
             (char const *)&id);
    dest_rows = parse_slk_string(slk);
    dest_saved = G_SetSLKRows("DestructableData", dest_rows);
}

/* Edicts bound (or rebound by the load) while the row was in place outlive the test, so they are bound again to the
 * restored table before the rows are freed: a Peasant left pointing at them read as a destructable in later tests. */
void G_TestPopDestructableRow(void) {
    free_slk_rows(G_SetSLKRows("DestructableData", dest_saved)); /* hands back the pushed row */
    FILTER_EDICTS(ent, ent->inuse) ent->data.DestructableData = G_DestructableData(ent->class_id);
    free_slk_rows(dest_rows), free_slk_rows(dest_saved);
    dest_rows = dest_saved = NULL;
}

/* A ring built lazily (Waypoint_add with none yet) after edicts were freed took the freed slots from G_Spawn, so it
 * was not base + index; G_InitWaypoints reported that through gi.error 1024 times and went on with the broken ring. */
TEST(wc3_game_error, a_waypoint_ring_built_after_frees_is_contiguous) {
    struct game_import const saved = gi;
    edict_t *spare[4], *volatile waypoint = NULL;
    reset_entities();
    FOR_LOOP(i, 4) spare[i] = G_Spawn();
    FOR_LOOP(i, 4) G_FreeEdict(spare[i]);
    level.time += 2000; /* past the one-second reuse delay, so G_Spawn would hand the freed slots out again */
    spawn_error[0] = '\0';
    gi.error = spawn_error_import;
    if (!setjmp(spawn_frame)) waypoint = Waypoint_add(&(vec2_t){ 64.0f, 0.0f });
    gi = saved;
    T_STREQ(spawn_error, "");
    T_EQ(level.waypoints.count, MAX_WAYPOINTS);
    T_ASSERT(g_edicts + level.waypoints.base == spare[3] + 1); /* past the freed slots, none of them reused */
    T_ASSERT(waypoint == g_edicts + level.waypoints.base);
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
