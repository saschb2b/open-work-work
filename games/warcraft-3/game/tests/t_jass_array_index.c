#ifdef BZ_TESTS
/* JASS arrays find an element by its index in one step (jarray.c, #1268). What must not change with the lookup:
 * every index of a full 8,192-element array reads back what was written, an overwrite keeps one element, a negative
 * index and one past 32767 are no elements, as in 1.29.2 (t_jass_array_keys.c), and a saved array loads with every
 * element. DotA 6.83c's terrain scan (VP2) appends to eight arrays by a counter, the shape the first test builds. */
#include "test.h"
#include "t_utils.h"
#include "jass/jass_api.h"

typedef struct {
    uint8_t data[1 << 20];
    uint32_t size, offset;
} jaiSnapshot_t;

static jaiSnapshot_t jai_snapshot;

static bool jai_write(void *context, void *data, uint32_t size) {
    jaiSnapshot_t *m = context;
    if (m->size + size > sizeof(m->data)) return false;
    memcpy(m->data + m->size, data, size);
    m->size += size;
    return true;
}

static bool jai_read(void *context, void *data, uint32_t size) {
    jaiSnapshot_t *m = context;
    if (m->offset + size > m->size) return false;
    memcpy(data, m->data + m->offset, size);
    m->offset += size;
    return true;
}

TEST(wc3_jass_array_index, every_index_of_a_full_array_reads_back_its_own_value) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer array squares\n"
        "  real array halves\n"
        "  string array names\n"
        "  integer count = 0\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  local integer bad = 0\n"
        "  loop\n"
        "    exitwhen i > 8191\n"
        "    set count = count + 1\n"
        "    set squares[count - 1] = i * i\n"
        "    set halves[i] = i * 0.5\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  set names[3] = \"three\"\n"
        "  set names[3] = \"drei\"\n"
        "  set squares[-1] = 7\n"
        "  set squares[2147483647] = 11\n"
        "  set i = 0\n"
        "  loop\n"
        "    exitwhen i > 8191\n"
        "    if squares[i] != i * i or halves[i] != i * 0.5 then\n"
        "      set bad = bad + 1\n"
        "    endif\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call BJassAssert(bad == 0, \"every element of a full array reads back its own value\")\n"
        "  call BJassAssert(names[3] == \"drei\", \"an overwrite replaces the element\")\n"
        "  call BJassAssert(names[4] == null and names[2] == null, \"neighbours of a written string stay null\")\n"
        "  call BJassAssert(squares[-1] == 0, \"a negative key still reads its default after a write\")\n"
        "  call BJassAssert(squares[2147483647] == 0, \"a key past the last element still reads its default too\")\n"
        "  call BJassAssert(squares[0] == 0 and squares[8191] == 8191 * 8191, \"the ends of the range hold\")\n"
        "  call BJassAssert(squares[8192] == 0, \"an unwritten index past the range reads 0\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_array_index, a_saved_array_loads_every_element) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer array cells\n"
        "endglobals\n"
        "function check takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  local integer bad = 0\n"
        "  loop\n"
        "    exitwhen i >= 3000\n"
        "    if cells[i * 3] != i then\n"
        "      set bad = bad + 1\n"
        "    endif\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call BJassAssert(bad == 0, \"every saved element loads\")\n"
        "endfunction\n"
        "function mutate takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i >= 3000\n"
        "    set cells[i * 3] = -1\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i >= 3000\n"
        "    set cells[i * 3] = i\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "endfunction\n"));
    jai_snapshot.size = jai_snapshot.offset = 0;
    T_ASSERT(jass_writesnapshot(level.vm, &(jassSnapshot_t){ &jai_snapshot, jai_write }));
    jass_callbyname(level.vm, "mutate", false);
    T_ASSERT(jass_readsnapshot(level.vm, &(jassSnapshot_t){ &jai_snapshot, jai_read }));
    jass_callbyname(level.vm, "check", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
