/* A script thread's life in the evaluator's frames (jexec.inc), and both in a save. Included by jdo.c.
 *
 * A thread used to have frames of its own for the statements of the functions it called, while every expression ran to
 * its end on the evaluator's. A sleep below an expression had nowhere to wait, so the rest of that function and of its
 * callers never ran (#3393). Now the frames and values of its state are all a thread has, and a sleep only stops
 * stepping them. */

/* The function a thread is in, for the host's trace. */
static cstring_t jass_threadfunction(jasscoroutine_t const *co) {
    jass_t const *j = co->state;
    return jass_functionname(j->num_stack ? jass_slot(j, j->stack_base)->value : j->context.func);
}

/* A thread that slept until a later turn may go around its loops as often as a new one. */
static void jass_freshloops(jass_t *j) {
    uint32_t i = j->eval_depth;
    for (struct jass_eval_page *page = j->eval_page; i; page = page->prev)
        do {
            jassEvalFrame_t *frame = page->frames + --i % JASS_EVAL_PAGE_SIZE;
            if (frame->kind == EXEC_LOOP) frame->count = 1;
        } while (i % JASS_EVAL_PAGE_SIZE);
}

/* Whether the last frame only closes a function that has returned. A wait in one player's context leaves such a function
 * open when others had returned from it (jass_leavelanes). It ends before the thread sleeps, so that a thread always
 * rests between two statements or where a frame waits for a value, which is what a save can say. */
static bool jass_closing(jass_t *j) {
    jassEvalFrame_t const *top = jass_evaltop(j);
    switch (top->kind) {
        case EXEC_BLOCK: case EXEC_LOOP: case EXEC_IF: case EXEC_FUNCTION: return jass_mustreturn(j);
        case EXEC_CALL: return top->phase == CALL_RETURN;
        default: return false;
    }
}

/* Run a thread from where it stands until it sleeps or ends. */
static void jass_resumecoroutine(jasscoroutine_t *co) {
    jass_t *j = co->state, *root = jass_root(j);
    co->native_depth = root->native_depth;
    /* Establish the runtime-error abort boundary for this resume. */
    co->rterror_jmp_set = true;
    if (setjmp(co->rterror_jmp) != 0) {
        /* jass_rterror() jumped here: the thread is over. */
        co->rterror_jmp_set = false;
        jass_endthread(co);
        root->native_depth = co->native_depth;
        jass_freeeval(j);
        jass_discard(j, j->num_stack);
        j->stack_base = 0;
        return;
    }
    co->yielded = false;
    if (j->num_stack) root->calling_function = jass_slot(j, j->stack_base)->value;
    else if (j->context.func) {
        root->calling_function = NULL;
        jass_pushfunction(j, j->context.func);
        jass_startfunction(j, 0, j->context.func)->writes = true;
    }
    /* A sleep in one player's context cannot last: it only drops what is left there (jass_steplaneif). */
    while (j->eval_depth && (!co->yielded || j->lane_frames || jass_closing(j))) jass_stepeval(j);
    co->rterror_jmp_set = false;
    if (!j->eval_depth) jass_endthread(co);
}

/* The last action first, so that each one stands open on the one that runs after it. */
static void jass_openactions(jass_t *j, gTriggerAction_t const *action) {
    if (!action) return;
    jass_openactions(j, action->next);
    if (!action->func) return;
    jass_pushfunction(j, action->func);
    jass_startfunction(j, 0, action->func)->writes = true;
}

/* TriggerExecuteWait's thread runs the trigger's actions from `action` on, one after the other. */
static void jass_stackactions(jasscoroutine_t *co, gTriggerAction_t const *action) {
    jass_t *root = jass_root(co->state);
    jassFunc_t const *caller = root->calling_function;
    root->calling_function = NULL;
    jass_openactions(co->state, action);
    root->calling_function = caller;
}

/* The caller of the last function below `*depth` frames, NULL at a thread's own level: below that lies at most the next
 * of a trigger's actions, which called nothing yet. */
static cstring_t jass_nextcaller(jass_t const *j, uint32_t *depth) {
    while (*depth) {
        jassEvalFrame_t const *frame = jass_evalframe(j, --*depth);
        if (frame->kind == EXEC_FUNCTION) return frame->writes ? NULL : jass_functionname(frame->func);
    }
    return NULL;
}

/* "inner <- caller <- its caller" of the script functions running now, as many as fit. */
uint32_t jass_formatcallchain(jass_t *j, string_t buffer, uint32_t size) {
    if (!buffer || !size) return 0;
    buffer[0] = '\0';
    if (!j) return 0;
    jasscoroutine_t const *co = jass_root(j)->current_coroutine;
    jass_t const *state = co ? co->state : j;
    uint32_t used = 0, depth = state->eval_depth;
    for (cstring_t name = jass_currentfunctionname(j); name && used < size; name = jass_nextcaller(state, &depth))
        used += (uint32_t)snprintf(buffer + used, size - used, "%s%s", used ? " <- " : "", name);
    return (uint32_t)strlen(buffer);
}

/* =========================================================================
 * Threads in a save
 * ========================================================================= */

/* One open frame, from a thread's lowest up. A function's name and locals follow it, the arguments a call has read so
 * far, and the index that a `set` has read when it differs per player. What else a frame holds comes from the script and
 * from the frames below it (jass_snapshot_readframe). */
typedef struct {
    uint32_t kind, token, phase, count, mask, writes;
} jassSnapshotFrame_t;

#define BZ_JASS_SNAPSHOT_NO_TOKEN UINT32_MAX // jassSnapshotFrame_t.token; a function's, and a block's behind its last one

/* The scripts' tokens by the number that names them in a save. */
typedef struct {
    ARRAY(token_t const *, items);
} jassSnapshotTokens_t;

/* Number a program's tokens in the order of this walk, and list them by it when there is a table. Games that parsed the
 * same scripts agree on the numbers. */
static uint32_t jass_numbertokens(token_t *program, token_t const **table, uint32_t count) {
    FOR_EACH_LIST(token_t, token, program) {
        if (table) table[count] = token;
        token->number = count++;
        count = jass_numbertokens(token->init, table, count);
        count = jass_numbertokens(token->body, table, count);
        count = jass_numbertokens(token->args, table, count);
        count = jass_numbertokens(token->condition, table, count);
        count = jass_numbertokens(token->elseblock, table, count);
        count = jass_numbertokens(token->index, table, count);
    }
    return count;
}

static uint32_t jass_numberprograms(jass_t *j, token_t const **table) {
    uint32_t count = 0;
    FOR_EACH_LIST(jassprogram_t, program, j->programs) count = jass_numbertokens(program->tokens, table, count);
    return count;
}

static bool jass_snapshot_writeframe(jass_t *j, jassSnapshot_t *snapshot, jassEvalFrame_t const *frame) {
    jassSnapshotFrame_t record = {
        .kind = frame->kind, .token = frame->token ? frame->token->number : BZ_JASS_SNAPSHOT_NO_TOKEN,
        .phase = frame->phase, .count = frame->count, .mask = frame->mask, .writes = frame->writes,
    };
    if (frame->kind == EXEC_ARRAY_READ && frame->next != frame->token) {
        fprintf(stderr, "JASS snapshot: a thread sleeps in a further index of %s\n", frame->token->primary);
        return false;
    }
    if (frame->kind == EXEC_IF) /* which branch of the chain it asks or runs */
        for (token_t const *branch = frame->token; branch != frame->next; branch = branch->elseblock) record.count++;
    if (!jass_snapshot_io(snapshot, &record, sizeof(record))) return false;
    if (frame->kind == EXEC_FUNCTION) {
        jassVar_t const *slot = jass_slot(j, frame->base);
        return jass_snapshot_writestr(snapshot, jass_functionname(slot->value)) &&
               jass_snapshot_writedict(j, snapshot, slot->env.locals);
    }
    if (frame->kind == EXEC_ASSIGN && frame->mask) return jass_snapshot_writevar(j, snapshot, jass_slot(j, frame->base));
    FOR_LOOP(i, frame->kind == EXEC_CALL && frame->phase == CALL_ARGUMENT ? frame->count : 0)
        if (!jass_snapshot_writevar(j, snapshot, jass_slot(j, frame->base + 1 + i))) return false;
    return true;
}

/* Whether a frame can lie on `below`, the one that opened it, runs such a token and can sleep in its phase. */
static bool jass_snapshot_fits(jassEvalFrame_t const *below, jassSnapshotFrame_t const *record, token_t const *token) {
    static struct { uint32_t tokens, phases; } const kinds[] = { /* a bit for each. TT_UNKNOWN stands for no token */
        [EXEC_BLOCK] = { 1u << TT_UNKNOWN | 1u << TT_CALL | 1u << TT_SET | 1u << TT_VARDECL | 1u << TT_IF |
                         1u << TT_LOOP | 1u << TT_EXITWHEN | 1u << TT_RETURN, 1u << EVAL_SETUP },
        [EXEC_LOOP] = { 1u << TT_LOOP, 1u << EVAL_SETUP },
        [EXEC_CALL] = { 1u << TT_CALL, 1u << CALL_ARGUMENT | 1u << CALL_RETURN },
        [EXEC_FUNCTION] = { 1u << TT_UNKNOWN, 1u << EVAL_SETUP },
        [EXEC_IF] = { 1u << TT_IF, 1u << IF_CONDITION | 1u << IF_BODY },
        [EXEC_LOGIC] = { 1u << TT_LOGIC, 1u << LOGIC_LEFT | 1u << LOGIC_RIGHT },
        [EXEC_RETURN] = { 1u << TT_RETURN, 1u << EVAL_VALUE },
        [EXEC_EXITWHEN] = { 1u << TT_EXITWHEN, 1u << EVAL_VALUE },
        [EXEC_ASSIGN] = { 1u << TT_SET | 1u << TT_VARDECL, 1u << ASSIGN_INDEX | 1u << ASSIGN_VALUE },
        [EXEC_ARRAY_READ] = { 1u << TT_ARRAYACCESS, 1u << EVAL_VALUE },
    };
    if (record->kind >= sizeof(kinds) / sizeof(*kinds) || record->phase >= 32 || record->writes > 1 ||
        !(kinds[record->kind].tokens >> (token ? token->type : TT_UNKNOWN) & 1u) ||
        !(kinds[record->kind].phases >> record->phase & 1u)) return false;
    bool const function = record->kind == EXEC_FUNCTION, block = record->kind == EXEC_BLOCK;
    bool const value = record->kind == EXEC_LOGIC || record->kind == EXEC_ARRAY_READ ||
                       (record->kind == EXEC_CALL && !record->writes);
    if (!below || (below->kind == EXEC_CALL && below->phase == CALL_RETURN)) return function;
    switch (below->kind) {
        case EXEC_FUNCTION: return block || function; /* on the next of a trigger's actions, which has no statements */
        case EXEC_BLOCK: return !block && !value;     /* or has some */
        case EXEC_LOOP: return block;
        case EXEC_IF: return below->phase == IF_BODY ? block : value;
        default: return value;
    }
}

/* A called function stands on the value its call named. */
static bool jass_snapshot_readfunction(jass_t *j, jassSnapshot_t *snapshot, bool called, bool writes) {
    string_t name = NULL;
    jassFunc_t const *func = jass_snapshot_readstr(snapshot, &name) && name ? find_function(j, name) : NULL;
    SAFE_DELETE(name, jass_free);
    if (!func || func->native || (called && jass_topvalue(j)->value != func)) return false;
    if (!called) jass_pushfunction(j, func);
    jassEvalFrame_t *frame = jass_openfunction(j, 0, func);
    jassVar_t *slot = jass_slot(j, frame->base);
    frame->writes = writes;
    if (!jass_snapshot_readdict(j, snapshot, &slot->env.locals)) return false;
    FOR_EACH_LIST(jassarg_t const, arg, func->args)
        FOR_EACH_LIST(jassdict_t, local, slot->env.locals)
            if (!strcmp(local->key, arg->name)) local->argument = true;
    return true;
}

/* A call that waits for an argument has what it calls and the arguments before that one on the stack. Of a call that
 * runs only the function is left there, which has made them its locals. */
static bool jass_snapshot_readcall(jass_t *j, jassSnapshot_t *snapshot, jassEvalFrame_t *frame, uint32_t count) {
    jassFunc_t const *func = find_function(j, frame->token->primary);
    if (func ? func->native && !func->nativefunc : !find_cfunction(j, frame->token->primary)) return false;
    jass_pushcallee(j, frame);
    frame->next = frame->token->args;
    for (; frame->count < count; frame->count++) {
        if (!frame->next || (frame->phase == CALL_ARGUMENT && !jass_snapshot_readvar(j, snapshot, jass_stack_push(j))))
            return false;
        frame->next = frame->next->next;
    }
    if (frame->phase != CALL_ARGUMENT) return true;
    if (!frame->next) return false;
    frame->next = frame->next->next; /* it waits for the one before */
    return true;
}

/* Open the save's next frame on a thread as the evaluator had opened it. */
static bool jass_snapshot_readframe(jass_t *j, jassSnapshot_t *snapshot, jassSnapshotTokens_t const *tokens) {
    jassSnapshotFrame_t record;
    if (!jass_snapshot_io(snapshot, &record, sizeof(record)) ||
        (record.token != BZ_JASS_SNAPSHOT_NO_TOKEN && record.token >= ARRAY_COUNT(tokens->items))) return false;
    token_t const *token = record.token == BZ_JASS_SNAPSHOT_NO_TOKEN ? NULL : tokens->items[record.token];
    jassEvalFrame_t const *below = j->eval_depth ? jass_evaltop(j) : NULL;
    if (!jass_snapshot_fits(below, &record, token)) return false;
    if (record.kind == EXEC_FUNCTION)
        return jass_snapshot_readfunction(j, snapshot, below && below->kind == EXEC_CALL, record.writes);
    jassEvalFrame_t *frame = jass_pusheval(j, record.kind, token);
    frame->phase = record.phase;
    frame->writes = record.writes;
    switch (frame->kind) {
        case EXEC_CALL:
            if (!jass_snapshot_readcall(j, snapshot, frame, record.count)) return false;
            break;
        case EXEC_IF:
            for (frame->next = token; frame->next && record.count; record.count--) frame->next = frame->next->elseblock;
            if (!frame->next) return false;
            break;
        case EXEC_LOOP: frame->count = record.count; break;
        case EXEC_LOGIC: frame->mask = record.mask; break;
        case EXEC_RETURN: jass_setreturn(j); break;
        case EXEC_ARRAY_READ: frame->next = token; break;
        case EXEC_ASSIGN:
            if (token->type == TT_VARDECL) frame->decl = jass_declare(j, token);
            frame->count = record.count;
            frame->mask = record.mask;
            if (frame->mask && !jass_snapshot_readvar(j, snapshot, jass_stack_push(j))) return false;
            break;
        default: break;
    }
    frame->operand = j->num_stack; /* the value it waits for comes next */
    return true;
}

/* Whether a thread's last frame has the value it waited for already: the wait was in one player's context, which ended
 * only what that player ran. */
static bool jass_answered(jass_t const *j) {
    return j->eval_depth && jass_evaltop(j)->kind != EXEC_BLOCK && j->num_stack > jass_evaltop(j)->operand;
}

static bool jass_snapshot_writethread(jassSnapshot_t *snapshot, jasscoroutine_t const *co) {
    jass_t *state = co->state;
    uint32_t const now = jass_gettime();
    uint32_t remaining = co->wake_time > now ? co->wake_time - now : 0;
    uint32_t timed = co->timed, answered = jass_answered(state);
    if (!jass_snapshot_writecontext(snapshot, &state->context) ||
        !jass_snapshot_io(snapshot, (void *)co->held, sizeof(co->held)) ||
        !jass_snapshot_io(snapshot, &remaining, sizeof(remaining)) ||
        !jass_snapshot_io(snapshot, &timed, sizeof(timed)) ||
        !jass_snapshot_io(snapshot, &answered, sizeof(answered)) ||
        !jass_snapshot_io(snapshot, &state->eval_depth, sizeof(state->eval_depth))) return false;
    FOR_LOOP(i, state->eval_depth)
        if (!jass_snapshot_writeframe(state, snapshot, jass_evalframe(state, i))) return false;
    return !answered || jass_snapshot_writevar(state, snapshot, jass_topvalue(state));
}

static bool jass_snapshot_readframes(jass_t *j, jassSnapshot_t *snapshot, jassSnapshotTokens_t const *tokens,
                                     uint32_t count) {
    FOR_LOOP(i, count) if (!jass_snapshot_readframe(j, snapshot, tokens)) return false;
    return !count || !jass_closing(j);
}

static bool jass_snapshot_readthread(jassSnapshot_t *snapshot, jasscoroutine_t *co, jassSnapshotTokens_t const *tokens) {
    jass_t *state = co->state, *root = jass_root(state);
    uint32_t remaining, timed, answered, frames;
    if (!jass_snapshot_readcontext(root, snapshot, &state->context) || !jass_snapshot_readheld(snapshot, co) ||
        !jass_snapshot_io(snapshot, &remaining, sizeof(remaining)) ||
        !jass_snapshot_io(snapshot, &timed, sizeof(timed)) || timed > 1 ||
        !jass_snapshot_io(snapshot, &answered, sizeof(answered)) || answered > 1 ||
        !jass_snapshot_io(snapshot, &frames, sizeof(frames)) || frames > JASS_EVAL_LIMIT) return false;
    co->wake_time = jass_gettime() + remaining;
    co->timed = timed;
    co->yielded = frames != 0; /* a queued action has not begun */
    /* Each function was opened by the one below it, in the context of the thread's player. */
    player_t *const player = currentplayer;
    jassFunc_t const *func = root->calling_function;
    root->calling_function = NULL;
    currentplayer = state->context.localPlayerState;
    bool const ok = jass_snapshot_readframes(state, snapshot, tokens, frames);
    currentplayer = player;
    root->calling_function = func;
    if (!ok || !answered) return ok;
    return jass_snapshot_readvar(state, snapshot, jass_stack_push(state)) && jass_answered(state);
}

static bool jass_snapshot_writecoroutines(jass_t *j, jassSnapshot_t *snapshot) {
    uint32_t count = jass_snapshot_coroutinecount(j);
    if (!jass_snapshot_io(snapshot, &count, sizeof(count))) return false;
    if (count) jass_numberprograms(j, NULL);
    FOR_EACH_LIST(jasscoroutine_t const, co, j->coroutines)
        if (!co->done && !jass_snapshot_writethread(snapshot, co)) return false;
    return true;
}

/* A thread that does not read stays in the list, for the caller to free. */
static bool jass_snapshot_readcoroutines(jass_t *j, jassSnapshot_t *snapshot, jasscoroutine_t **list) {
    uint32_t count;
    if (!jass_snapshot_io(snapshot, &count, sizeof(count)) || count > BZ_JASS_SNAPSHOT_MAX_COUNT) return false;
    if (!count) return true;
    jassSnapshotTokens_t tokens = { .items_count = jass_numberprograms(j, NULL) };
    tokens.items = jass_alloc(ARRAY_COUNT(tokens.items) * sizeof(*tokens.items));
    jass_numberprograms(j, tokens.items);
    bool ok = true;
    for (; ok && count; count--) {
        jasscoroutine_t *co = JASSALLOC(jasscoroutine_t);
        co->state = JASSALLOC(jass_t);
        memcpy(co->state, j, sizeof(*co->state));
        jass_reset_cloned_state(co->state);
        memset(&co->state->context, 0, sizeof(co->state->context));
        co->state->root = j;
        *list = co;
        list = &co->next;
        ok = jass_snapshot_readthread(snapshot, co, &tokens);
    }
    jass_free(tokens.items);
    return ok;
}
