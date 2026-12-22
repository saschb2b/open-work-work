#ifdef BZ_TESTS
/*
 * t_hashtable_flush_order.c - in which order a flushed hashtable lets go of its entries (jass/jtable.c,
 * docs/games/warcraft-3/hashtables.md). An entry can be the last one to hold a removed object's number, and the number
 * freed last goes to the next object, so the order decides what GetHandleId gives from then on (#2897). The rows are
 * 1.29.2's, from hashtable-flush-order.j in tools/parity/probes/.
 */
#include "t_utils.h"
#include "../g_save.h"

/* Put saves a location that only its entry holds and notes its place in the order of the saves. Back makes locations
 * until one gets a new number and tells whose the others were. */
static char const hf_helpers[] =
    "globals\n"
    "  hashtable ht = null\n  location array keep\n  integer keeps = 0\n"
    "  integer array place\n  integer saved = 0\n  integer first = 0\n  integer top = 0\n"
    "endglobals\n"
    "function Next takes nothing returns integer\n"
    "  set keep[keeps] = Location(0.0, 0.0)\n  set keeps = keeps + 1\n  return GetHandleId(keep[keeps - 1])\n"
    "endfunction\n"
    "function Put takes integer parent, integer child returns nothing\n"
    "  local location l = Location(0.0, 0.0)\n"
    "  if GetHandleId(l) > top then\n    set top = GetHandleId(l)\n  endif\n"
    "  set saved = saved + 1\n  set place[GetHandleId(l) - first] = saved\n"
    "  call SaveLocationHandle(ht, parent, child, l)\n  call RemoveLocation(l)\n  set l = null\n"
    "endfunction\n"
    "function Back takes nothing returns string\n"
    "  local string s = \"\"\n  local integer n\n"
    "  loop\n    set n = Next()\n    exitwhen n > top\n    set s = s + \" \" + I2S(place[n - first])\n  endloop\n"
    "  return s\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set ht = InitHashtable()\n  set first = Next()\n  set top = first\n"
    "endfunction\n";

typedef struct {
    cstring_t name;
    cstring_t before; /* what the table gets first */
    uint32_t count;   /* locations saved, by `i` from 1 on */
    cstring_t keys;   /* the i-th one's parent and child */
    cstring_t again;  /* what happens to the table later */
    cstring_t flush, want;
} hfCase_t;

static bool hf_call(cstring_t name, cstring_t function) {
    jass_callbyname(level.vm, function, false);
    if (!jass_rterror_pending(level.vm)) return true;
    fprintf(stderr, "t_hashtable_flush_order %s: %s\n", name, jass_rterror_message(level.vm));
    jass_rterror_clear(level.vm);
    return false;
}

/* A removed location gives up its own count at the next 5 ms step. */
static void hf_frame(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* Over a save when there is a `path` for it. */
static bool hf_case(hfCase_t const *c, cstring_t path) {
    static char script[8192];
    int const size = snprintf(script, sizeof(script),
        "%s"
        "function Fill takes nothing returns nothing\n"
        "  local integer i = 1\n%s"
        "  set i = 1\n  loop\n    exitwhen i > %u\n    call Put(%s)\n    set i = i + 1\n  endloop\n"
        "endfunction\n"
        "function Again takes nothing returns nothing\n%sendfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  local string s\n  call %s\n  set s = Back()\n"
        "  call BJassAssert(s == \" %s\", \"%s:\" + s)\n"
        "endfunction\n",
        hf_helpers, c->before ? c->before : "", (unsigned)c->count, c->keys, c->again ? c->again : "", c->flush, c->want,
        c->name);
    T_ASSERT(size > 0 && (size_t)size < sizeof(script));
    reset_entities();
    setup_test_world();
    if (!run_test_jass(script) || !hf_call(c->name, "Fill")) return false;
    hf_frame();
    if (!hf_call(c->name, "Again")) return false;
    hf_frame();
    if (path && (!WriteGame(path) || !ReadGame(path))) return false;
    return hf_call(c->name, "Verify");
}

#define HF_CHILD "FlushChildHashtable(ht, 1)"
#define HF_WHOLE "FlushParentHashtable(ht)"
static hfCase_t const hf_cases[] = {
    { "child, 8 keys up", NULL, 8, "1, i", NULL, HF_CHILD, "3 7 2 6 1 5 4 8" },
    { "whole, 8 keys up", NULL, 8, "1, i", NULL, HF_WHOLE, "3 7 2 6 1 5 4 8" },
    { "child, 8 keys down", NULL, 8, "1, 9 - i", NULL, HF_CHILD, "2 6 3 7 4 8 1 5" },
    { "child, 8 keys below zero", NULL, 8, "1, 0 - i", NULL, HF_CHILD, "1 5 2 6 3 7 4 8" },
    { "whole, two parents in turn", NULL, 8, "1 + i - i / 2 * 2, i", NULL, HF_WHOLE, "3 7 1 5 2 6 4 8" },
    { "whole, 8 parents down", NULL, 8, "9 - i, 0", NULL, HF_WHOLE, "2 6 3 7 4 8 1 5" },
    { "whole, 8 far keys", NULL, 8, "1048576 + i * i * 37, 1000 - i * i * 91", NULL, HF_WHOLE, "1 3 5 7 2 4 6 8" },
    { "whole, three parents of one slot in turn", NULL, 12, "4 * (i - (i - 1) / 3 * 3), i", NULL, HF_WHOLE,
      "7 10 1 4 11 2 5 8 3 6 9 12" },
    { "child, 40 keys", NULL, 40, "7, i * i", NULL, "FlushChildHashtable(ht, 7)",
      "11 21 7 25 39 13 19 6 10 22 26 38 15 17 5 27 37 9 23 4 12 20 28 36 3 29 35 2 14 18 30 34 1 31 33 8 16 24 32 40" },
    { "whole, 40 parents", NULL, 40, "i * 5, i", NULL, HF_WHOLE,
      "3 11 19 27 35 6 14 22 30 38 1 9 17 25 33 4 12 20 28 36 7 15 23 31 39 2 10 18 26 34 5 13 21 29 37 8 16 24 32 40" },
    /* An entry saved again is a new one, but one saved over keeps its place. */
    { "child, removed and saved again", NULL, 8, "1, i",
      "  call RemoveSavedHandle(ht, 1, 2)\n  call RemoveSavedHandle(ht, 1, 5)\n"
      "  call Put(1, 5)\n  call Put(1, 2)\n  call Put(1, 7)\n", HF_CHILD, "3 11 6 10 1 9 4 8 7" },
    /* So does a parent without any entry left, until it is flushed itself. */
    { "whole, a parent emptied and filled again", NULL, 4, "i * 4, 0",
      "  call RemoveSavedHandle(ht, 4, 0)\n  call Put(4, 0)\n", HF_WHOLE, "5 2 3 4" },
    { "whole, a parent flushed and filled again", NULL, 4, "i * 4, 0",
      "  call FlushChildHashtable(ht, 4)\n  call Put(4, 0)\n", HF_WHOLE, "2 3 4 5" },
    /* Every kind of value has the parents in common, and entries of its own. */
    { "whole, after integers of 40 parents",
      "  loop\n    exitwhen i > 40\n    call SaveInteger(ht, 100 + i, 0, i)\n    set i = i + 1\n  endloop\n"
      "  call SaveInteger(ht, 8, 0, 1)\n", 8, "i, 0", NULL, HF_WHOLE, "8 7 6 5 4 3 2 1" },
    { "child, after 40 integers",
      "  loop\n    exitwhen i > 40\n    call SaveInteger(ht, 1, 100 + i, i)\n    set i = i + 1\n  endloop\n"
      "  call SaveInteger(ht, 1, 8, 1)\n", 8, "1, i", NULL, HF_CHILD, "3 7 2 6 1 5 4 8" },
};

TEST(wc3_hashtable_flush_order, the_last_number_freed_is_the_first_one_given) {
    FOR_LOOP(i, sizeof(hf_cases) / sizeof(*hf_cases)) T_ASSERT(hf_case(hf_cases + i, NULL));
}

TEST(wc3_hashtable_flush_order, a_save_keeps_the_order) {
    cstring_t const path = Test_TempPath("wc3-hashtable-flush-order.sav");
    FOR_LOOP(i, sizeof(hf_cases) / sizeof(*hf_cases)) T_ASSERT(hf_case(hf_cases + i, path));
    remove(path);
}

/* 34000 entries of one parent are in 8192 chains and no more. The save has to find each location by its id. */
TEST(wc3_hashtable_flush_order, no_table_gets_more_than_8192_chains) {
    static cstring_t const functions =
        "function Many takes nothing returns nothing\n"
        "  local integer i = 0\n  local location l\n"
        "  loop\n    exitwhen i == 2000\n    set l = Location(0.0, 0.0)\n    set saved = saved + 1\n"
        "    if saved == 1 then\n      set first = GetHandleId(l)\n    endif\n"
        "    call SaveLocationHandle(ht, 1, saved, l)\n    call RemoveLocation(l)\n    set i = i + 1\n  endloop\n"
        "  set l = null\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  local string s = \"\"\n  local integer i = 0\n"
        "  call FlushParentHashtable(ht)\n"
        "  loop\n    exitwhen i == 5\n    set s = s + \" \" + I2S(Next() - first + 1)\n    set i = i + 1\n  endloop\n"
        "  call BJassAssert(s == \" 8191 16383 24575 32767 8190\", \"the first five of \" + I2S(saved) + \":\" + s)\n"
        "endfunction\n";
    static char script[8192];
    cstring_t const path = Test_TempPath("wc3-hashtable-many.sav");
    int const size = snprintf(script, sizeof(script), "%s%s", hf_helpers, functions);
    T_ASSERT(size > 0 && (size_t)size < sizeof(script));
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(script));
    FOR_LOOP(i, 17) if (!hf_call("many", "Many")) T_ASSERT(false);
    hf_frame();
    T_ASSERT(WriteGame(path));
    T_ASSERT(hf_call("many", "Verify"));
    T_ASSERT(ReadGame(path));
    T_ASSERT(hf_call("many over a save", "Verify"));
    remove(path);
}
#endif
