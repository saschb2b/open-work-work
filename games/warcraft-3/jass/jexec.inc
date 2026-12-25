/* What a script has open. Included by jdo.c to share its value and native operations.
 *
 * Every call, statement and expression under way is a frame here, so a script's calls take no C stack. A thread's frames
 * stay open while it sleeps, down to the middle of an expression, and a save keeps them (jthread.inc). */

#define JASS_EVAL_PAGE_SIZE 32u // frames; a page of them, so a frame keeps its place while others open above it
#define JASS_EVAL_LIMIT (1u << 20) // frames; ends a recursion that never does, and leaves a script that calls itself
                                   // again after every sleep some hours, which had no limit in a thread's own frames

/* Saves write a frame's kind and phase, so a new order here takes a new BZ_JASS_SNAPSHOT_VERSION. */
typedef enum {
    EXEC_BLOCK,      /* the statements from `token` on. The one that runs is behind it already */
    EXEC_LOOP,       /* `count`: rounds begun */
    EXEC_CALL,       /* `func`: what it calls, NULL for an operator. `count`: arguments read. `writes`: a statement */
    EXEC_FUNCTION,   /* `base`: its value and environment. `func`, `operand`: its caller and the caller's environment.
                      * `writes`: nobody takes what it returns */
    EXEC_IF,         /* `next`: the branch asked or taken. The rest is jass_steplaneif's */
    EXEC_LOGIC,      /* `mask`: for whom the left side holds */
    EXEC_RETURN,
    EXEC_EXITWHEN,
    EXEC_ASSIGN,     /* `count`: the element. `mask`: 1 with an index per player, at `base`. `decl`: what it declares */
    EXEC_ARRAY_READ, /* `next`: the dimension asked. `item`, `type`: what the ones before it gave */
} jassEvalKind_t;

/* What a frame does next. It waits for a value everywhere but in its setup and where it runs statements. */
enum { EVAL_SETUP, EVAL_VALUE }; /* EXEC_RETURN, EXEC_EXITWHEN, EXEC_ARRAY_READ */
enum { CALL_SETUP, CALL_ARGUMENT, CALL_RETURN };
enum { LOGIC_SETUP, LOGIC_LEFT, LOGIC_RIGHT };
enum { ASSIGN_SETUP, ASSIGN_INDEX, ASSIGN_VALUE };
enum { IF_SETUP, IF_CONDITION, IF_BODY, IF_LANES, IF_LANE_CONDITION, IF_LANE_BODY, IF_LANE_REST };

typedef struct {
    jassEvalKind_t kind;
    uint32_t phase;
    token_t const *token, *next;
    uint32_t base;    /* values on the stack when it opened */
    uint32_t operand; /* and when it asked for the value it waits for */
    uint32_t count, mask, order_mask;
    uint32_t left;    /* EXEC_IF: players (bit k = lane k) whose branch returned */
    jassFunc_t const *func;
    jassdict_t *decl;
    jassVar_t const *item;
    jassVar_t *result; /* the players' answers so far */
    jassType_t const *type;
    player_t *previous_player;
    bool writes;
    bool lane_context; /* it runs one player's context after another (jass_openlanes) */
} jassEvalFrame_t;

struct jass_eval_page {
    struct jass_eval_page *prev;
    jassEvalFrame_t frames[JASS_EVAL_PAGE_SIZE];
};

static jassEvalFrame_t *jass_evaltop(jass_t const *j) {
    return j->eval_page->frames + (j->eval_depth - 1) % JASS_EVAL_PAGE_SIZE;
}

/* The frame with `index` others below it. */
static jassEvalFrame_t *jass_evalframe(jass_t const *j, uint32_t index) {
    struct jass_eval_page *page = j->eval_page;
    uint32_t above = (j->eval_depth - 1) / JASS_EVAL_PAGE_SIZE - index / JASS_EVAL_PAGE_SIZE;
    while (above--) page = page->prev;
    return page->frames + index % JASS_EVAL_PAGE_SIZE;
}

static jassEvalFrame_t *jass_pusheval(jass_t *j, jassEvalKind_t kind, token_t const *token) {
    if (j->eval_depth >= JASS_EVAL_LIMIT) jass_rterror(j, "script continuation limit reached");
    if (!j->eval_page || (j->eval_depth && j->eval_depth % JASS_EVAL_PAGE_SIZE == 0)) {
        struct jass_eval_page *page = jass_alloc(sizeof(*page));
        page->prev = j->eval_page;
        j->eval_page = page;
    }
    j->eval_depth++;
    jassEvalFrame_t *frame = jass_evaltop(j);
    *frame = (jassEvalFrame_t){ .kind = kind, .token = token, .base = j->num_stack };
    return frame;
}

static void jass_popeval(jass_t *j) {
    jassEvalFrame_t *frame = jass_evaltop(j);
    if (frame->lane_context) {
        currentplayer = frame->previous_player;
        j->lane_frames--;
    }
    if (frame->decl) jass_deletedict(frame->decl);
    if (frame->result) {
        jass_setnull(frame->result);
        jass_free(frame->result);
    }
    j->eval_depth--;
    if (j->eval_depth && j->eval_depth % JASS_EVAL_PAGE_SIZE == 0) {
        struct jass_eval_page *page = j->eval_page;
        j->eval_page = page->prev;
        jass_free(page);
    }
}

static void jass_unwindeval(jass_t *j, uint32_t depth) {
    while (j->eval_depth > depth) jass_popeval(j);
}

static void jass_freeeval(jass_t *j) {
    jass_unwindeval(j, 0);
    SAFE_DELETE(j->eval_page, jass_free);
}

/* From here to its end the frame runs one player's context after another. */
static void jass_openlanes(jass_t *j, jassEvalFrame_t *frame) {
    frame->lane_context = true;
    frame->previous_player = currentplayer;
    j->lane_frames++;
}

static void jass_startexpr(jass_t *j, token_t const *token) {
    if (!token) return;
    if (token->type != TT_CALL) jass_charge(j, token->type == TT_LOGIC ? 2 : 1);
    switch (token->type) {
        case TT_INTEGER: VM_EvalInteger(j, token); break;
        case TT_REAL: VM_EvalReal(j, token); break;
        case TT_STRING: VM_EvalString(j, token); break;
        case TT_BOOLEAN: VM_EvalBoolean(j, token); break;
        case TT_IDENTIFIER: VM_EvalIdentifier(j, token); break;
        case TT_FOURCC: VM_EvalFourCC(j, token); break;
        case TT_CALL: jass_pusheval(j, EXEC_CALL, token); break;
        case TT_LOGIC: jass_pusheval(j, EXEC_LOGIC, token); break;
        case TT_ARRAYACCESS: jass_pusheval(j, EXEC_ARRAY_READ, token); break;
        default: fprintf(stderr, "Can't evaluate expression token of type %d\n", token->type); break;
    }
}

static void jass_requestexpr(jass_t *j, jassEvalFrame_t *frame, token_t const *token) {
    frame->operand = j->num_stack;
    jass_startexpr(j, token);
}

static void jass_startblock(jass_t *j, token_t const *token) {
    if (token) jass_pusheval(j, EXEC_BLOCK, token);
}

#ifdef WC3_TRACE_AI
/* The functions of common.ai an attack goes through, for the host's trace of a computer's script. */
static void jass_tracecall(jass_t *j, jassFunc_t const *func, cstring_t phase) {
    static cstring_t const traced[] = {
        "main", "CampaignAI", "WaitForSignal", "CommonSuicideOnPlayer", "SuicideOnPlayer", "SuicideUnits",
        "InitAssaultGroup", "FormGroup", "PrepSuicideOnPlayer",
    };
    FOR_LOOP(i, func && jass_host.FunctionTrace ? sizeof(traced) / sizeof(*traced) : 0)
        if (!strcmp(func->name, traced[i]))
            jass_host.FunctionTrace(j, jass_root(j)->current_coroutine, func->name, phase);
}
#endif

/* Open the function whose value lies below `args` values on the stack. That value holds its environment. */
static jassEvalFrame_t *jass_openfunction(jass_t *j, uint32_t args, jassFunc_t const *func) {
    jass_t *root = jass_root(j);
    jassEvalFrame_t *frame = jass_pusheval(j, EXEC_FUNCTION, NULL);
    frame->base = j->num_stack - args - 1;
    frame->operand = j->stack_base;
    frame->func = root->calling_function;
    jassVar_t *slot = jass_slot(j, frame->base);
    slot->env.done = false;
    slot->env.break_pending = false;
    slot->env.returnstack = UINT32_MAX;
    slot->env.lane_frame = currentplayer != NULL;
    j->stack_base = frame->base;
    root->calling_function = func;
    return frame;
}

/* Its arguments become its first locals, which let go of a handle's number when it ends, unlike the ones it declares.
 * The stack drops them right away. It kept them to the end in a function an expression called, so `set t = null` did
 * not free the number there. */
static jassEvalFrame_t *jass_startfunction(jass_t *j, uint32_t args, jassFunc_t const *func) {
#ifdef WC3_TRACE_AI
    jass_tracecall(j, func, "call");
#endif
    jassEvalFrame_t *frame = jass_openfunction(j, args, func);
    jassdict_t **tail = &jass_slot(j, frame->base)->env.locals;
    uint32_t bound = 0;
    FOR_EACH_LIST(jassarg_t const, arg, func->args) {
        jassdict_t *local = JASSALLOC(jassdict_t);
        *local = (jassdict_t){ .key = arg->name, .value.type = arg->type, .argument = true };
        *tail = local;
        tail = &local->next;
        if (bound == args) continue;
        jassVar_t *passed = jass_slot(j, frame->base + ++bound);
        jass_copy(j, &local->value, passed);
        jass_setnull(passed);
    }
    jass_startblock(j, func->code);
    return frame;
}

static void jass_stepfunction(jass_t *j, jassEvalFrame_t const *frame) {
    uint32_t const returned = jass_slot(j, frame->base)->env.returnstack;
    uint32_t const count = returned == UINT32_MAX ? 0 : j->num_stack - returned;
#ifdef WC3_TRACE_AI
    jass_tracecall(j, jass_root(j)->calling_function,
                   !count ? "return" : jass_toboolean(j, -1) ? "return_true" : "return_false");
#endif
    jass_root(j)->calling_function = frame->func;
    jass_finishcall(j, frame->base, frame->operand, frame->writes ? 0 : count);
    jass_popeval(j);
}

/* Put what a call names on the stack. Its arguments go above it. Fix (#3397): an operator, the most frequent call of all,
 * was looked for among the script's functions first and then among the 168 natives that take or return rawcodes. That was
 * a quarter of what twelve computers' scripts cost. */
static void jass_pushcallee(jass_t *j, jassEvalFrame_t *frame) {
    cstring_t const name = frame->token->primary;
    jassCFunction_t native = find_operator(name);
    if (native) {
        jass_pushcfunction(j, native);
        return;
    }
    if ((frame->func = find_function(j, name))) {
        if (frame->func->native && !frame->func->nativefunc) jass_missingcall(j, name, true);
        jass_pushfunction(j, frame->func);
        return;
    }
    native = find_cfunction(j, name);
    if (!native) jass_missingcall(j, name, false);
    jass_pushcfunction(j, native);
    jass_rawcode_lookup(name, &frame->mask, &frame->order_mask);
}

/* World Editor's comments in a script that comes without Blizzard.j, which declares the function to do nothing. */
static bool jass_printcomment(jass_t *j, token_t const *token) {
    if (strcmp(token->primary, "CommentString") || !token->args || find_function(j, token->primary)) return false;
    fprintf(stdout, "%s\n", token->args->primary);
    return true;
}

static void jass_endcall(jass_t *j, jassEvalFrame_t const *frame) {
    if (frame->writes) jass_discard(j, j->num_stack - frame->base);
    jass_popeval(j);
}

static void jass_stepcall(jass_t *j, jassEvalFrame_t *frame) {
    token_t const *token = frame->token;
    if (frame->phase == CALL_RETURN) {
        jass_endcall(j, frame);
        return;
    }
    if (frame->phase == CALL_SETUP) {
        if (jass_printcomment(j, token)) {
            jass_popeval(j);
            return;
        }
        jass_pushcallee(j, frame);
        frame->next = token->args;
    } else {
        if (j->num_stack == frame->operand) jass_pushnull(j);
        frame->count++;
    }
    if (frame->next) {
        token_t const *arg = frame->next;
        frame->next = arg->next;
        frame->phase = CALL_ARGUMENT;
        jass_requestexpr(j, frame, arg);
        return;
    }
    if (frame->func && !frame->func->nativefunc) {
        jass_script_cost(j, frame->count);
        frame->phase = CALL_RETURN;
        jass_startfunction(j, frame->count, frame->func);
        return;
    }
    /* Binary operators save and restore the first operand. A unary operator only executes. */
    bool const unary = frame->count == 1 && (!strcmp(token->primary, "__unm") || !strcmp(token->primary, "__not"));
    jass_charge(j, unary ? 1 : 1 + frame->count);
    jass_rawcode_swap_args(j, j->num_stack - frame->count, frame->mask, frame->order_mask);
    if (jass_hasperplayerargs(j, frame->count)) jass_callperplayer(j, frame->count, token->primary);
    else jass_native_call(j, frame->count);
    if (((frame->mask | frame->order_mask) & JASS_RAWCODE_RESULT) && j->num_stack > frame->base)
        jass_rawcode_swap_var(jass_topvalue(j), !(frame->mask & JASS_RAWCODE_RESULT));
    jass_endcall(j, frame);
}

/* `and`/`or` short-circuit: the right operand runs only when the left one leaves the result open, so
 * `u != null and GetUnitTypeId(u) == 'hfoo'` never calls the native with null. They were __and/__or operator calls
 * before, which evaluated both operands first. A missing value reads as false, as a null argument did there.
 * Per-player operands combine per player; the right one runs once when any player's result is still open. */
static void jass_steplogic(jass_t *j, jassEvalFrame_t *frame) {
    bool const is_or = !strcmp(frame->token->primary, "__or");
    if (frame->phase == LOGIC_SETUP) {
        frame->phase = LOGIC_LEFT;
        jass_requestexpr(j, frame, frame->token->args);
        return;
    }
    if (j->num_stack == frame->operand) jass_pushnull(j);
    uint32_t const mask = jass_popmask(j);
    if (frame->phase == LOGIC_RIGHT) jass_pushmask(j, is_or ? frame->mask | mask : frame->mask & mask);
    else if (mask == (is_or ? BZ_JASS_ALL_LANES : 0)) {
        jass_charge(j, 1); /* Short circuit supplies the result without evaluating the right operand. */
        jass_pushboolean(j, is_or);
    } else {
        frame->mask = mask;
        frame->phase = LOGIC_RIGHT;
        jass_requestexpr(j, frame, frame->token->args->next);
        return;
    }
    jass_popeval(j);
}

/* Whether a script's array has this element; a negative index is past the end as well. Without it a read gives the
 * type's default and a write is dropped, as in 1.29.2 (tools/parity/probes/jass-array-limit.j). Fix: every index from 0
 * on had an element here, so AMAI found a Hero again that it had put under its rawcode (#2139). */
static bool jass_haselement(uint32_t index) { return index < BZ_JASS_ARRAY_MOST; }

/* Element `index` of the array read, its type's default when that was never set. */
static void jass_pushelement(jass_t *j, jassEvalFrame_t const *frame, uint32_t index) {
    jassVar_t const *item = frame->item && jass_haselement(index) ? find_array_value(frame->item, index) : NULL;
    if (item) jass_pushvalue(j, item);
    else jass_push_array_default(j, frame->type);
}

/* The element that each player's own index on the stack names. The index holds every player's already. It was read a
 * second time in each one's context, where a sleep in it ended with nothing. */
static void jass_readlanes(jass_t *j, jassEvalFrame_t *frame) {
    jass_openlanes(j, frame);
    frame->result = JASSALLOC(jassVar_t);
    FOR_LOOP(k, BZ_JASS_LANES) {
        if (!jass_enterlane(k)) continue;
        jass_pushvalue(j, jass_slot(j, frame->operand));
        jass_pushelement(j, frame, jass_popinteger(j));
        jass_poplane(j, frame->result, k);
    }
    jass_discard(j, 1);
    jass_pushlanes(j, frame->result);
}

static void jass_step_array_read(jass_t *j, jassEvalFrame_t *frame) {
    if (frame->phase == EVAL_SETUP) {
        frame->phase = EVAL_VALUE;
        frame->next = frame->token;
        jass_requestexpr(j, frame, frame->next->index);
        return;
    }
    if (j->num_stack - frame->operand != 1) jass_pushnull(j);
    if (frame->next == frame->token) {
        cstring_t const name = frame->token->primary;
        frame->item = find_dict(jass_stackvalue(j, 0)->env.locals, name);
        if (!frame->item) frame->item = find_global(j, name);
        frame->type = frame->item ? frame->item->type : &jass_types[jasstype_handle]; /* a null for an unknown name */
    }
    if ((frame->next = frame->next->body)) {
        uint32_t const index = (uint32_t)jass_popinteger(j);
        frame->item = frame->item && jass_haselement(index) ? find_array_value(frame->item, index) : NULL;
        jass_requestexpr(j, frame, frame->next->index);
        return;
    }
    if (jass_topvalue(j)->lanes) jass_readlanes(j, frame);
    else jass_pushelement(j, frame, jass_popinteger(j));
    jass_popeval(j);
}

/* Where a finished `set` or declaration puts its value: with an index per player (jass_writelanes), the array. The
 * variable is looked up only now: its address, taken before the right side, could not wait there through a sleep and a
 * save. */
static jassAssign_t jass_findtarget(jass_t *j, jassEvalFrame_t const *frame) {
    if (frame->decl) return (jassAssign_t){ .dest = &frame->decl->value };
    cstring_t const name = frame->token->secondary;
    jassVar_t const *slot = jass_stackvalue(j, 0);
    jassAssign_t target = { .dest = find_dict(slot->env.locals, name) };
    target.lanewrite = !target.dest || !slot->env.lane_frame;
    if (!target.dest) {
        target.dest = find_global(j, name);
        target.name = name;
    }
    if (!target.dest) fprintf(stderr, "Can't find variable %s\n", name);
    else if (frame->token->index && !frame->mask)
        target.dest = jass_haselement(frame->count) ? ensure_array_value(j, target.dest, frame->count) : NULL;
    return target;
}

/* Each player sets the element that their own index names, and changes only their copy of it. */
static void jass_writelanes(jass_t *j, jassEvalFrame_t *frame, jassVar_t *array) {
    jass_openlanes(j, frame);
    FOR_LOOP(k, BZ_JASS_LANES) {
        if (!jass_enterlane(k)) continue;
        jass_pushvalue(j, jass_slot(j, frame->base));
        uint32_t const index = (uint32_t)jass_popinteger(j);
        if (jass_haselement(index)) jass_assign(j, ensure_array_value(j, array, index), jass_topvalue(j), true);
    }
}

static void jass_finishassign(jass_t *j, jassEvalFrame_t *frame) {
    token_t const *token = frame->token;
    /* Array stores preserve the index across the right hand side. Locals also declare a slot. */
    jass_charge(j, 1 + 2 * (token->index != NULL) + (token->type == TT_VARDECL));
    if (token->index && j->num_stack - frame->operand != 1) jass_pushnull(j);
    jassAssign_t const target = jass_findtarget(j, frame);
    if (target.dest && frame->mask) jass_writelanes(j, frame, target.dest);
    else if (target.dest && j->num_stack > frame->operand) {
        float const before = jass_numbervalue(target.dest);
        jass_assign(j, target.dest, jass_topvalue(j), target.lanewrite);
        jass_discard(j, j->num_stack - frame->operand);
        /* 1.29.2 does not count what a globals block sets, but takes one off when the script first sets that global to
         * something else. So `timer t = CreateTimer()` gives its living timer's number to the next object right then,
         * and Random Farm TD, which reads the version from such a number, blacked the screen without it (#2897). */
        if (token->type == TT_GLOBAL) jass_countvar(target.dest, false);
        if (!token->index && target.name && jass_host.VariableChanged &&
            jass_getvarbasetype(target.dest) == jasstype_real)
            jass_host.VariableChanged(target.name, before, jass_numbervalue(target.dest));
    }
    jass_discard(j, j->num_stack - frame->base);
    if (frame->decl) {
        if (token->type == TT_GLOBAL) jass_addglobal(j, frame->decl);
        else {
            ADD_TO_LIST(frame->decl, jass_stackvalue(j, 0)->env.locals);
        }
        frame->decl = NULL;
    }
    jass_popeval(j);
}

static void jass_stepassign(jass_t *j, jassEvalFrame_t *frame) {
    token_t const *token = frame->token;
    if (frame->phase == ASSIGN_VALUE) {
        jass_finishassign(j, frame);
        return;
    }
    if (frame->phase == ASSIGN_SETUP) {
        if (token->type != TT_SET) frame->decl = jass_declare(j, token);
        if (token->index) {
            frame->phase = ASSIGN_INDEX;
            jass_requestexpr(j, frame, token->index);
            return;
        }
    } else {
        if (j->num_stack - frame->operand != 1) jass_pushnull(j);
        if (jass_topvalue(j)->lanes) frame->mask = 1; /* the index stays on the stack, at the frame's base */
        else frame->count = (uint32_t)jass_popinteger(j);
    }
    frame->phase = ASSIGN_VALUE;
    jass_requestexpr(j, frame, token->init);
}

/* Ask or take the branches of one player's chain, from `branch` on. */
static void jass_startbranch(jass_t *j, jassEvalFrame_t *frame, token_t const *branch, bool taken) {
    frame->next = branch;
    frame->phase = IF_LANE_BODY;
    if (!branch) return;
    if (taken || !branch->condition) {
        jass_startblock(j, branch->body);
        return;
    }
    frame->phase = IF_LANE_CONDITION;
    jass_requestexpr(j, frame, branch->condition);
}

/* Players (bit k = lane k) at a machine, each of which ran the script in 1.29.2. All the map's players when there is
 * none, as in a game of computers alone. */
static uint32_t jass_machines(void) {
    uint32_t machines = 0, live = 0;
    FOR_LOOP(k, BZ_JASS_LANES) {
        if (!jass_lanelive(k)) continue;
        live |= 1u << k;
        if (jass_host.PlayerHasMachine && jass_host.PlayerHasMachine(k)) machines |= 1u << k;
    }
    return machines ? machines : live;
}

/* The player whose branch just ended returned from the function in it. */
static void jass_takereturn(jass_t *j, jassEvalFrame_t *frame) {
    jassVar_t *slot = jass_stackvalue(j, 0);
    uint32_t const lane = frame->count - 1;
    if (j->num_stack > slot->env.returnstack) {
        if (!frame->result) frame->result = JASSALLOC(jassVar_t);
        jass_poplane(j, frame->result, lane);
    }
    slot->env.done = false;
    slot->env.returnstack = UINT32_MAX;
    frame->left |= 1u << lane;
}

/* Run what is left of the function for the player whose context this is: copies of the blocks and loops around the if go
 * on behind it, and end where the function does. */
static void jass_startrest(jass_t *j) {
    uint32_t const top = j->eval_depth - 1;
    uint32_t first = top;
    while (jass_evalframe(j, first - 1)->kind != EXEC_FUNCTION) first--;
    for (; first < top; first++) {
        jassEvalFrame_t const open = *jass_evalframe(j, first);
        *jass_pusheval(j, open.kind, open.token) = open;
    }
}

/* End the function for every player. A player who gave no value takes the first machine's, so that one all machines agree
 * on is shared again and what follows runs once. */
static void jass_leavelanes(jass_t *j, jassEvalFrame_t *frame) {
    jassVar_t *const lanes = frame->result ? frame->result->lanes : NULL;
    if (lanes) {
        uint32_t const machines = jass_machines();
        jassVar_t const *first = NULL;
        FOR_LOOP(k, BZ_JASS_LANES) if (!first && lanes[k].type && machines >> k & 1u) first = lanes + k;
        FOR_LOOP(k, first ? BZ_JASS_LANES : 0) {
            if (lanes[k].type) continue;
            lanes[k].type = first->type;
            jass_copy(j, lanes + k, first);
        }
    }
    jass_setreturn(j);
    if (lanes) jass_pushlanes(j, frame->result);
    jass_popeval(j);
}

/* An if whose condition differs per player runs its chain once per player, in that player's context: each takes the
 * branch their own machine would. `mask` holds the first condition's answers. An elseif is asked per player.
 *
 * Where a branch returns, 1.29.2's machines go on for themselves, so the players at a machine decide here. When all of
 * them returned, so does the function, with a value per player. When none did, it goes on for everyone, and when some
 * did, the others run the rest of it each in their own context: `if GetLocalPlayer() != p then return endif` before
 * what p alone shall see. A return ended the function for every player in a function an expression called, and for none
 * at a thread's own level.
 *
 * A wait ends the player's branch, and the players after them skip it. 1.29.2's machines would lose each other there. */
static void jass_steplaneif(jass_t *j, jassEvalFrame_t *frame) {
    if (frame->phase == IF_LANE_CONDITION) {
        bool const taken = j->num_stack > frame->operand && jass_popboolean(j);
        jass_startbranch(j, frame, taken ? frame->next : frame->next->elseblock, taken);
        return;
    }
    if (jass_mustreturn(j)) jass_takereturn(j, frame);
    if (frame->phase != IF_LANE_REST) {
        while (frame->count < BZ_JASS_LANES && !jass_yielded(j)) {
            uint32_t const lane = frame->count++;
            if (!jass_enterlane(lane)) continue;
            bool const taken = frame->mask >> lane & 1u;
            jass_startbranch(j, frame, taken ? frame->token : frame->token->elseblock, taken);
            return;
        }
        uint32_t const machines = frame->left ? jass_machines() : 0;
        if (!(frame->left & machines)) {
            jass_popeval(j);
            return;
        }
        frame->phase = IF_LANE_REST;
        frame->count = 0;
        frame->mask = machines & ~frame->left;
    }
    while (frame->count < BZ_JASS_LANES && !jass_yielded(j)) {
        uint32_t const lane = frame->count++;
        if (!(frame->mask >> lane & 1u) || !jass_enterlane(lane)) continue;
        jass_startrest(j);
        return;
    }
    jass_leavelanes(j, frame);
}

static void jass_stepif(jass_t *j, jassEvalFrame_t *frame) {
    if (frame->phase == IF_BODY) {
        /* A branch that returns or leaves its loop skips the join at endif. */
        if (frame->next->body && !jass_mustreturn(j) && !jass_stackvalue(j, 0)->env.break_pending) jass_charge(j, 1);
        jass_popeval(j);
        return;
    }
    if (frame->phase == IF_SETUP) frame->next = frame->token;
    else {
        if (j->num_stack == frame->operand) jass_pushnull(j);
        frame->mask = jass_popmask(j);
        if (frame->mask && frame->mask != BZ_JASS_ALL_LANES) {
            frame->token = frame->next;
            frame->phase = IF_LANES;
            jass_openlanes(j, frame);
            return;
        }
        if (frame->mask) {
            frame->phase = IF_BODY;
            jass_startblock(j, frame->next->body);
            return;
        }
        if (frame->next->body) jass_charge(j, 1);
        frame->next = frame->next->elseblock;
    }
    if (!frame->next) {
        jass_popeval(j);
        return;
    }
    if (!frame->next->condition) {
        frame->phase = IF_BODY;
        jass_startblock(j, frame->next->body);
        return;
    }
    frame->phase = IF_CONDITION;
    if (frame->next->body || frame->next->elseblock) jass_charge(j, 1);
    jass_requestexpr(j, frame, frame->next->condition);
}

static void jass_startstatement(jass_t *j, token_t const *token) {
    switch (token->type) {
        case TT_TYPEDEF: eval_TYPEDEF(j, token); break;
        case TT_FUNCTION: eval_FUNCTION(j, token); break;
        case TT_IF: jass_pusheval(j, EXEC_IF, token); break;
        case TT_LOOP: jass_pusheval(j, EXEC_LOOP, token); break;
        case TT_SET: case TT_VARDECL: case TT_GLOBAL: jass_pusheval(j, EXEC_ASSIGN, token); break;
        case TT_RETURN: jass_pusheval(j, EXEC_RETURN, token); break;
        case TT_EXITWHEN: jass_pusheval(j, EXEC_EXITWHEN, token); break;
        case TT_CALL: jass_pusheval(j, EXEC_CALL, token)->writes = true; break;
        default: fprintf(stderr, "Can't evaluate token of type %d\n", token->type); break;
    }
}

static void jass_step_control(jass_t *j, jassEvalFrame_t *frame) {
    jassVar_t *env = jass_stackvalue(j, 0);
    switch (frame->kind) {
        case EXEC_BLOCK:
            /* Only a player's context goes on after a sleep, to drop what is left of it. */
            if (!frame->token || env->env.done || env->env.break_pending || jass_yielded(j)) jass_popeval(j);
            else {
                token_t const *token = frame->token;
                frame->token = token->next;
                if (!(token->flags & TF_DEBUG)) jass_startstatement(j, token);
            }
            break;
        case EXEC_LOOP:
            if (env->env.done || env->env.break_pending || jass_yielded(j)) {
                if (!env->env.done && !jass_yielded(j)) env->env.break_pending = false;
                jass_popeval(j);
            } else {
                /* Retail ends a thread that runs past its op limit and the map plays on. Footmen Frenzy's name parser
                 * never leaves its loop otherwise. */
                if (frame->count++ > INF_LOOP_PROTECTION) jass_looplimit(j);
                if (frame->count > 1) jass_charge(j, 1);
                jass_startblock(j, frame->token->body);
            }
            break;
        case EXEC_RETURN:
            if (frame->phase == EVAL_SETUP) {
                jass_setreturn(j);
                frame->phase = EVAL_VALUE;
                jass_requestexpr(j, frame, frame->token->body);
            } else {
                jass_finishreturn(j, j->num_stack - frame->operand, jass_root(j)->calling_function);
                jass_popeval(j);
            }
            break;
        case EXEC_EXITWHEN:
            if (frame->phase == EVAL_SETUP) {
                frame->phase = EVAL_VALUE;
                jass_requestexpr(j, frame, frame->token->condition);
            } else {
                jass_charge(j, 1);
                if (jass_popboolean(j)) env->env.break_pending = true;
                jass_popeval(j);
            }
            break;
        default: assert(false); break;
    }
}

/* One step of what the state has open last. */
static void jass_stepeval(jass_t *j) {
    jassEvalFrame_t *frame = jass_evaltop(j);
    switch (frame->kind) {
        case EXEC_CALL: jass_stepcall(j, frame); break;
        case EXEC_FUNCTION: jass_stepfunction(j, frame); break;
        case EXEC_LOGIC: jass_steplogic(j, frame); break;
        case EXEC_IF:
            if (frame->phase < IF_LANES) jass_stepif(j, frame);
            else jass_steplaneif(j, frame);
            break;
        case EXEC_ARRAY_READ: jass_step_array_read(j, frame); break;
        case EXEC_ASSIGN: jass_stepassign(j, frame); break;
        default: jass_step_control(j, frame); break;
    }
}

/* Run a function that a native calls back: for a group's unit, as a condition or a filter. A sleep ends it there, and
 * neither the native nor the thread behind it waits, as 1.29.2 does (sleep-in-expression.j). */
static uint32_t jass_execute_function(jass_t *j, uint32_t args, jassFunc_t const *func) {
    jass_t *root = jass_root(j);
    uint32_t const depth = j->eval_depth, base = j->num_stack - args - 1, previous = j->stack_base;
    jassFunc_t const *caller = root->calling_function;
    root->cut = false;
    jass_startfunction(j, args, func);
    while (j->eval_depth > depth && !root->cut) jass_stepeval(j);
    if (root->cut) {
        root->cut = false;
        jass_unwindeval(j, depth);
        jass_discard(j, j->num_stack - base);
        j->stack_base = previous;
        root->calling_function = caller;
    }
    return j->num_stack - base;
}

static void eval_SINGLETOKEN(jass_t *j, token_t const *token) {
    uint32_t const depth = j->eval_depth;
    jass_startstatement(j, token);
    while (j->eval_depth > depth) jass_stepeval(j);
}

static void eval_TOKENS(jass_t *j, token_t const *token) {
    uint32_t const depth = j->eval_depth;
    jass_startblock(j, token);
    while (j->eval_depth > depth) jass_stepeval(j);
}
