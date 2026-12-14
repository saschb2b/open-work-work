#ifndef jstate_h
#define jstate_h

/* jstate.h — Internal VM state definitions.
 * Mirrors Lua's lstate.h: full struct layouts for the opaque types in jass.h,
 * plus the two global broadcast variables used during coroutine dispatch.
 * Only jdo.c and jcode.c need this header. */

#include <setjmp.h>

#include "jass.h"
#include "jparser.h"

KNOWN_AS(jass_array, jassArray_t);
KNOWN_AS(jass_dict, jassdict_t);
KNOWN_AS(jass_arg, jassarg_t);
KNOWN_AS(jass_coroutine_frame, jassCoroutineframe_t);
KNOWN_AS(jass_program, jassprogram_t);
KNOWN_AS(jass_ref, jassref_t);
KNOWN_AS(jass_missing, jassmissing_t);
KNOWN_AS(jass_filterframe, jassfilterframe_t);

struct jass_missing { jassmissing_t *next; char name[]; };

#define BZ_JASS_HASH_SIZE 4096 // buckets; keeps lookup chains near one entry; used for root globals/functions

struct jass_var {
    jassType_t const *type;
    handle_t value;
    jassref_t *ref;
    bool constant;
    bool array;
    struct {
        jassdict_t *locals;
        uint32_t returnstack;
        bool done;
        bool break_pending;  /* set by an exitwhen inside a nested block; cleared by eval_LOOP */
        bool lane_frame;     /* function slot: called in one player's context, so its locals are that player's alone */
    } env;
    jassArray_t *_array;
    /* Per-player value (JASS_LANES entries, lane k for player number k) when the value differs per local player, as
     * GetLocalPlayer() and what is computed from it do; value is then NULL. NULL for a shared value. Owned. */
    jassVar_t *lanes;
};

/* Shared handle metadata distinguishes VM-owned payloads from native light handles. */
struct jass_ref {
    uint32_t refs, size, id;
    bool invalid; /* explicit removed-VM-handle state; size/id still track lifetime */
    /* The host object's lifetime when the host pushed it (jassHost_t.HandleSerial): a unit's edict serial. Once the
     * object's storage holds another lifetime the handle names a removed object (jass_handleended). 0: no lifetime. */
    uint32_t serial;
    jassType_t const *type; /* the type the handle was pushed with; a copy into a `handle` variable keeps it here */
};

struct jass_type {
    jassType_t const *inherit;
    jassType_t *next;
    cstring_t name;
};

struct jass_arg {
    jassarg_t *next;
    jassType_t const *type;
    cstring_t name;
};

struct jass_function {
    jassarg_t *args;
    jassType_t const *returns;
    jassFunc_t *next;
    jassFunc_t *hash_next;
    cstring_t name;
    token_t const *code;
    uint32_t (*nativefunc)(jass_t *j);
    uint32_t rawcode_mask, rawcode_order_mask; /* JASS_RAWCODE_* bits of the host table */
    bool constant, native;
};

struct jass_array {
    jassArray_t *next;
    uint32_t index;
    jassVar_t value;
};

struct jass_dict {
    jassdict_t *next;
    jassdict_t *hash_next;
    cstring_t key;
    jassVar_t value;
};

typedef enum {
    JASS_FRAME_FUNCTION,
    JASS_FRAME_BLOCK,
    JASS_FRAME_LOOP,
    JASS_FRAME_IF_CONDITION,
} JASSFRAMETYPE;

struct jass_coroutine_frame {
    jassCoroutineframe_t *next;
    JASSFRAMETYPE type;
    jassFunc_t const *func;
    token_t const *body;
    token_t const *pc;
    jassdict_t *locals;
    uint32_t loop_count;
    bool return_boolean;
    bool negate_condition;
    uint32_t condition_mask; /* JASS_FRAME_IF_CONDITION: players (bit k = lane k) whose condition was true */
};

struct jass_coroutine {
    jasscoroutine_t *next;
    jass_t *state;
    jassCoroutineframe_t *frames;
    uint32_t wake_time;
    uint32_t wake_run; /* the root's jass_runevents count it may resume at: a sleep never wakes in the call it began in */
    bool yielded;
    bool done;
    int32_t loop_a_index;
    bool loop_a_index_valid;
    /* Runtime error abort: set by jass_rterror(), caught in jass_resumecoroutine(). */
    jmp_buf rterror_jmp;
    bool rterror_jmp_set;
};

struct jass_program {
    jassprogram_t *next;
    token_t *tokens;
};

#define MAX_JASS_STACK 256
#define BZ_JASS_HANDLE_ID_BUCKETS 256 // buckets; keeps each return-bug id lookup to a short list; used by handle_ids

/* A code function the engine evaluates on its caller's state (jass_evaluatecode: a trigger condition, a unit or force
 * filter, an AI callback) and what it puts back there: when the function returns, and from jass_rterror when a
 * runtime error unwinds past it. Lives on the evaluation's C stack; the root chains the live ones, innermost first. */
struct jass_filterframe {
    jassfilterframe_t *prev;
    jass_t *state;
    jmp_buf *boundary;        /* where an error raised inside it unwinds to; NULL when its own jass_call is that */
    jassContext_t context;    /* the caller's */
    jassVar_t *stack_pointer; /* the caller's frame */
    uint32_t num_stack;
    edict_t *unit;            /* currentunit */
};

struct jass_s {
    jassdict_t *globals;
    jassdict_t *global_hash[BZ_JASS_HASH_SIZE];
    jassType_t *types;
    jassFunc_t *functions;
    jassFunc_t *function_hash[BZ_JASS_HASH_SIZE];
    jassprogram_t *programs;
    jassVar_t stack[MAX_JASS_STACK];
    uint32_t num_stack;
    jassVar_t *stack_pointer;
    jassContext_t context;
    jass_t *root;
    jasscoroutine_t *coroutines;
    /* Root only: last of `coroutines`, so a trigger action is queued without walking every sleeping thread. */
    jasscoroutine_t *coroutine_tail;
    jasscoroutine_t *current_coroutine;
    bool halt_events;
    uint32_t runs; /* jass_runevents calls completed on this root; see jass_coroutine.wake_run */
    /* Runtime error state — owned by root, written by jass_rterror(). */
    jassmissing_t *missing;
    bool rterror_pending;
    char rterror_message[512];
    cstring_t calling_native; /* native running now, for argument errors; NULL between calls, never saved */
    jassFunc_t const *calling_function; /* innermost synchronous JASS call, for the same messages */
    jmp_buf *sync_rterror_jmp; /* active synchronous error boundary on C stack; NULL outside synchronous calls */
    jassfilterframe_t *filters; /* root only: the evaluations running now, innermost first; never saved */
    uint32_t next_handle_id;
    /* Return-bug table (jass_doreturn): BZ_JASS_HANDLE_ID_BUCKETS sparse arrays of handles indexed by handle id.
     * Root-owned, allocated on the first H2I, saved in the snapshot after the globals. */
    jassVar_t *handle_ids;
};

/* Primitive type table — indexed by JASSTYPEID. Defined in jdo.c. */
extern jassType_t jass_types[];

/* Current local-player selector/unit set during coroutine dispatch. Defined in jdo.c. */
extern player_t *currentplayer;
extern edict_t *currentunit;
extern edict_t *currentenumunit;

#endif /* jstate_h */
