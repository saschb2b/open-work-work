#include "common.h"
#include "reforged_files.h"
#include "common/config_merge.h"
#include "common/startup_cvars.h"
#include "common/ui_constants.h"
#include "sys_lock.h"

#include <ctype.h>
#include <stdlib.h>

extern void Key_WriteBindings(FILE *file);

#define CVAR_COMPLETE_CHARS 1024

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif
#if defined(__EMSCRIPTEN__) || defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
#define BZ_SERVER_THREAD_DEFAULT "0" // browser, Android, iPad: not measured there, so the server stays on the main thread
#else
#define BZ_SERVER_THREAD_DEFAULT "1" // desktop: measured faster with the server on its own thread (docs/architecture/threads.md)
#endif

typedef struct cvaralias_s {
    struct cvaralias_s *next;
    string_t name;
    cvar_t *target;
} cvarAlias_t;



static cvar_t *cvar_vars;
static cvarAlias_t *aliases;
static bool aliases_open;

/* The local server thread reads cvars while the client thread sets them (docs/architecture/threads.md). Every
 * public function holds cvar_lock. A value Cvar_String handed out stays readable after the lock is released:
 * while the server thread is running, Cvar_Set retires the old string instead of freeing it, and the main loop
 * frees retired strings with Cvar_ReleaseRetired once the server thread is between frames. */
static sysMutex_t cvar_lock = SYS_MUTEX_INIT;
static bool cvar_concurrent;
static ARRAY(string_t, cvar_retired);
static uint32_t cvar_retired_capacity;

/* A default that this version changed ("cvarretired" in the shipped config.cfg). Every version writes all archived
 * cvars into the player's config.cfg, so an old default reads like the player's choice there and a changed one reached
 * nobody who had played before. The player's file names those it was written after: each gives way once, and what the
 * player chooses from then on stays (docs/architecture/runtime.md#changed-defaults). */
typedef struct {
    UINAME name, value; /* the cvar, and what its default was */
    string_t now;       /* what it is, read after the shipped config.cfg; NULL for a cvar nobody registered */
    bool known;         /* the player's file names it: the value there is the player's */
} oldDefault_t;

#define CVAR_MAX_OLD_DEFAULTS 16 // defaults; the shipped config.cfg names 3
static oldDefault_t cvar_old[CVAR_MAX_OLD_DEFAULTS];
static uint32_t num_cvar_old;
static bool cvar_shipped; /* the shipped config.cfg has run: a "cvarretired" is now the player's file's */

static bool Cvar_NameMatches(cstring_t name, cstring_t partial) {
    size_t len;

    if (!name || !partial) {
        return false;
    }
    len = strlen(partial);
    return !strncasecmp(name, partial, len);
}

static void Cvar_CommonPrefix(string_t out, uint32_t out_size, cstring_t name) {
    uint32_t i;

    if (!out || out_size == 0 || !name) {
        return;
    }
    if (!out[0]) {
        snprintf(out, out_size, "%s", name);
        return;
    }
    for (i = 0; out[i] && name[i] && i + 1 < out_size; i++) {
        if (tolower((unsigned char)out[i]) != tolower((unsigned char)name[i])) {
            break;
        }
    }
    out[i] = '\0';
}

static string_t Cvar_CopyString(cstring_t in) {
    size_t len = in ? strlen(in) : 0;
    string_t out = MemAlloc((long)len + 1);

    if (len) {
        memcpy(out, in, len);
    }
    return out;
}

static bool Cvar_NameIsValid(cstring_t name) {
    if (!name || !*name) {
        return false;
    }
    for (cstring_t p = name; *p; p++) {
        if (isspace((unsigned char)*p) || *p == '"' || *p == ';') {
            return false;
        }
    }
    return true;
}

static void Cvar_UpdateValue(cvar_t *var) {
    if (!var || !var->string) {
        return;
    }
    var->value = strtof(var->string, NULL);
    var->integer = (int)var->value;
}

static cvar_t *Cvar_FindVar(cstring_t name) {
    if (!name) {
        return NULL;
    }
    FOR_EACH_LIST(cvarAlias_t, alias, aliases)
        if (!strcmp(alias->name, name)) return alias->target;
    FOR_EACH_LIST(cvar_t, var, cvar_vars) {
        if (!strcmp(var->name, name)) {
            return var;
        }
    }
    return NULL;
}

/* Removed cvars from old configs must not be recreated by seta. */
static bool Cvar_IsObsolete(cstring_t name) {
    return name && !strcmp(name, "r_module");
}

static cvar_t *Cvar_GetLocked(cstring_t name, cstring_t value, uint32_t flags) {
    cvar_t *var;

    if (Cvar_IsObsolete(name))
        return NULL;
    if (!Cvar_NameIsValid(name)) {
        fprintf(stderr, "Cvar_Get: invalid cvar name \"%s\"\n", name ? name : "");
        return NULL;
    }
    var = Cvar_FindVar(name);
    if (var) {
        var->flags |= flags;
        return var;
    }
    var = MemAlloc(sizeof(*var));
    var->name = Cvar_CopyString(name);
    var->string = Cvar_CopyString(value ? value : "");
    var->flags = flags;
    var->modified = true;
    Cvar_UpdateValue(var);
    ADD_TO_LIST(var, cvar_vars);
    return var;
}

cvar_t *Cvar_Get(cstring_t name, cstring_t value, uint32_t flags) {
    cvar_t *var;
    Sys_MutexLock(&cvar_lock);
    var = Cvar_GetLocked(name, value, flags);
    Sys_MutexUnlock(&cvar_lock);
    return var;
}

/* Keep a replaced value alive for a reader on the other thread; it is freed at the next Cvar_ReleaseRetired. */
static void Cvar_RetireString(string_t text) {
    if (!cvar_concurrent) {
        MemFree(text);
        return;
    }
    if (ARRAY_COUNT(cvar_retired) == cvar_retired_capacity) {
        uint32_t const capacity = cvar_retired_capacity ? cvar_retired_capacity * 2 : 16;
        string_t *grown = realloc(cvar_retired, capacity * sizeof(*grown));
        if (!grown) {
            /* Leaking is safe, freeing is not: the server thread may still read it. */
            fprintf(stderr, "Cvar_Set: out of memory keeping a replaced value; it stays allocated\n");
            return;
        }
        cvar_retired = grown;
        cvar_retired_capacity = capacity;
    }
    cvar_retired[ARRAY_COUNT(cvar_retired)++] = text;
}

void Cvar_SetConcurrent(bool concurrent) {
    Sys_MutexLock(&cvar_lock);
    cvar_concurrent = concurrent;
    Sys_MutexUnlock(&cvar_lock);
}

void Cvar_ReleaseRetired(void) {
    Sys_MutexLock(&cvar_lock);
    FOR_LOOP(i, ARRAY_COUNT(cvar_retired)) MemFree(cvar_retired[i]);
    ARRAY_COUNT(cvar_retired) = 0;
    Sys_MutexUnlock(&cvar_lock);
}

static cvar_t *Cvar_SetLocked(cstring_t name, cstring_t value) {
    cvar_t *var = Cvar_GetLocked(name, value ? value : "", 0);

    if (!var) {
        return NULL;
    }
    value = value ? value : "";
    /* Any set but the command line's is a choice config.cfg keeps: the user's config (also one equal to the command
     * line's value), Options, the console. Before, a scripted run's `+set` was written into the player's config. */
    if (var->flags & CVAR_CMDLINE) {
        MemFree(var->saved);
        var->saved = NULL;
        var->flags &= ~CVAR_CMDLINE;
    }
    if (!strcmp(var->string, value)) {
        return var;
    }
    Cvar_RetireString(var->string);
    var->string = Cvar_CopyString(value);
    var->modified = true;
    Cvar_UpdateValue(var);
    return var;
}

cvar_t *Cvar_Set(cstring_t name, cstring_t value) {
    cvar_t *var;
    Sys_MutexLock(&cvar_lock);
    var = Cvar_SetLocked(name, value);
    Sys_MutexUnlock(&cvar_lock);
    return var;
}

/* The command line's values hold for this run (Cbuf_AddEarlyCommands): the value it replaces is kept for config.cfg,
 * across both of Com_Init's passes, so a scripted run's `+set vid_fullscreen 0` never becomes the player's setting. */
cvar_t *Cvar_SetCommandLine(cstring_t name, cstring_t value) {
    Sys_MutexLock(&cvar_lock);
    cvar_t *var = Cvar_FindVar(name);
    string_t saved = !var ? NULL : (var->flags & CVAR_CMDLINE) ? var->saved : Cvar_CopyString(var->string);
    if (var) var->saved = NULL, var->flags &= ~CVAR_CMDLINE; /* Cvar_SetLocked would free saved */
    var = Cvar_SetLocked(name, value);
    if (var) var->saved = saved, var->flags |= CVAR_CMDLINE;
    else MemFree(saved);
    Sys_MutexUnlock(&cvar_lock);
    return var;
}

cvar_t *Cvar_SetValue(cstring_t name, float value) {
    char text[64];

    snprintf(text, sizeof(text), "%g", value);
    return Cvar_Set(name, text);
}

cstring_t Cvar_String(cstring_t name, cstring_t fallback) {
    cvar_t *var;
    cstring_t value;
    Sys_MutexLock(&cvar_lock);
    var = Cvar_FindVar(name);
    value = var ? var->string : fallback;
    Sys_MutexUnlock(&cvar_lock);
    return value;
}

int Cvar_Integer(cstring_t name, int fallback) {
    cvar_t *var;
    int value;
    Sys_MutexLock(&cvar_lock);
    var = Cvar_FindVar(name);
    value = var ? var->integer : fallback;
    Sys_MutexUnlock(&cvar_lock);
    return value;
}

float Cvar_Value(cstring_t name, float fallback) {
    cvar_t *var;
    float value;
    Sys_MutexLock(&cvar_lock);
    var = Cvar_FindVar(name);
    value = var ? var->value : fallback;
    Sys_MutexUnlock(&cvar_lock);
    return value;
}

/* Flags of a registered cvar; 0 when the name is unknown, so callers can gate on a flag without creating it. */
uint32_t Cvar_Flags(cstring_t name) {
    cvar_t *var;
    uint32_t flags;
    Sys_MutexLock(&cvar_lock);
    var = Cvar_FindVar(name);
    flags = var ? var->flags : 0;
    Sys_MutexUnlock(&cvar_lock);
    return flags;
}

void Cvar_Describe(cstring_t name, cstring_t description) {
    cvar_t *var;
    Sys_MutexLock(&cvar_lock);
    var = Cvar_FindVar(name);
    if (var) var->description = description;
    Sys_MutexUnlock(&cvar_lock);
}

cvar_t *Cvar_GetD(cstring_t name, cstring_t value, uint32_t flags, cstring_t description) {
    cvar_t *var;
    Sys_MutexLock(&cvar_lock);
    var = Cvar_GetLocked(name, value, flags);
    if (var) var->description = description;
    Sys_MutexUnlock(&cvar_lock);
    return var;
}

/* The callback runs under cvar_lock (recursive), so it may read cvars; names never move. */
void Cvar_ForEachVariable(cmdListFunc_t func, void *userData) {
    if (!func) {
        return;
    }
    Sys_MutexLock(&cvar_lock);
    FOR_EACH_LIST(cvar_t, var, cvar_vars) {
        func(var->name, userData);
    }
    Sys_MutexUnlock(&cvar_lock);
}

int Cvar_CompleteVariable(cstring_t partial, string_t out, uint32_t out_size, bool print) {
    int matches = 0;
    char common[CVAR_COMPLETE_CHARS];

    if (out && out_size > 0) {
        out[0] = '\0';
    }
    common[0] = '\0';
    partial = partial ? partial : "";
    Sys_MutexLock(&cvar_lock);
    FOR_EACH_LIST(cvar_t, var, cvar_vars) {
        if (!Cvar_NameMatches(var->name, partial)) {
            continue;
        }
        if (print) {
            if (var->description)
                fprintf(stderr, "  %-28s — %s\n", var->name, var->description);
            else
                fprintf(stderr, "  %s\n", var->name);
        }
        Cvar_CommonPrefix(common, sizeof(common), var->name);
        matches++;
    }
    Sys_MutexUnlock(&cvar_lock);
    if (out && out_size > 0 && matches > 0) {
        snprintf(out, out_size, "%s", common);
    }
    return matches;
}

static void Cvar_Set_f(void) {
    int argc = Cmd_Argc();
    cstring_t name = Cmd_Argv(1);

    if (argc < 2) {
        fprintf(stderr, "usage: set <name> <value>\n");
        return;
    }
    if (argc == 2) {
        Sys_MutexLock(&cvar_lock);
        cvar_t *var = Cvar_FindVar(name);
        if (var) {
            fprintf(stderr, "\"%s\" is \"%s\"\n", var->name, var->string);
        } else {
            fprintf(stderr, "\"%s\" is undefined\n", name);
        }
        Sys_MutexUnlock(&cvar_lock);
        return;
    }
    Cvar_Set(name, Cmd_ArgsFrom(2));
}

static void Cvar_SetA_f(void) {
    cvar_t *var;
    int argc = Cmd_Argc();
    cstring_t name = Cmd_Argv(1);

    if (argc < 3) {
        Cvar_Set_f();
        return;
    }
    Sys_MutexLock(&cvar_lock);
    var = Cvar_SetLocked(name, Cmd_ArgsFrom(2));
    if (var) {
        var->flags |= CVAR_ARCHIVE;
    }
    Sys_MutexUnlock(&cvar_lock);
}

static void Cvar_List_f(void) {
    uint32_t count = 0;

    Sys_MutexLock(&cvar_lock);
    FOR_EACH_LIST(cvar_t, var, cvar_vars) {
        if (var->description)
            fprintf(stderr, "%c %-28s \"%s\"  — %s\n",
                    (var->flags & CVAR_ARCHIVE) ? '*' : ' ',
                    var->name, var->string, var->description);
        else
            fprintf(stderr, "%c %s \"%s\"\n",
                    (var->flags & CVAR_ARCHIVE) ? '*' : ' ',
                    var->name, var->string);
        count++;
    }
    Sys_MutexUnlock(&cvar_lock);
    fprintf(stderr, "%u cvars\n", count);
}

bool Cvar_Command(void) {
    cvar_t *var;

    Sys_MutexLock(&cvar_lock);
    var = Cvar_FindVar(Cmd_Argv(0));
    if (var && Cmd_Argc() == 1) {
        if (var->description)
            fprintf(stderr, "\"%s\" is \"%s\"  — %s\n", var->name, var->string, var->description);
        else
            fprintf(stderr, "\"%s\" is \"%s\"\n", var->name, var->string);
    } else if (var) {
        Cvar_SetLocked(var->name, Cmd_ArgsFrom(1));
    }
    Sys_MutexUnlock(&cvar_lock);
    return var != NULL;
}

static string_t Cvar_ReadLocalConfig(cstring_t filename) {
    FILE *file;
    long fileSize;
    string_t buffer;

    file = fopen(filename, "rb");
    if (!file) {
        return NULL;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return NULL;
    }
    fileSize = ftell(file);
    if (fileSize < 0 || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return NULL;
    }
    buffer = MemAlloc(fileSize + 1);
    if (fileSize > 0 && fread(buffer, 1, fileSize, file) != (size_t)fileSize) {
        MemFree(buffer);
        fclose(file);
        return NULL;
    }
    fclose(file);
    buffer[fileSize] = '\0';
    return buffer;
}

/* The player's config (the cvar `config`) as this program last read or wrote it: what Config_Merge compares with. */
static string_t cvar_config_seen;

bool Cvar_LoadConfig(cstring_t filename) {
    string_t text;

    if (!filename || !*filename) {
        return false;
    }
    text = FS_ReadFileIntoString(filename);
    if (!text) {
        text = Cvar_ReadLocalConfig(filename);
    }
    if (!text) {
        return false;
    }
    fprintf(stderr, "Executing %s\n", filename);
    Cbuf_AddText(text);
    Cbuf_AddText("\n");
    FS_FreeFileString(text);
    if (!strcmp(filename, Cvar_String("config", "")))
        MemFree(cvar_config_seen), cvar_config_seen = Cvar_ReadLocalConfig(filename);
    return true;
}

static void Cvar_WriteEscaped(FILE *file, cstring_t text) {
    for (cstring_t p = text ? text : ""; *p; p++) {
        if (*p == '"') {
            fputc('\\', file);
        }
        fputc(*p, file);
    }
}

static bool Cvar_IsSessionOnly(cstring_t name) {
    return name && (!strcmp(name, "map") || !strcmp(name, "connect") || !strcmp(name, "r_hdr_calibrate") ||
                    !strcmp(name, "r_hdr_compare"));
}

/* The value config.cfg keeps for a cvar: not the command line's, which holds for this run alone. NULL when no config
 * had set it. */
static cstring_t Cvar_KeptValue(cvar_t const *var) { return var->flags & CVAR_CMDLINE ? var->saved : var->string; }

/* cvarretired <name> <old default>: in the shipped config.cfg, a default that this version changed; in the player's,
 * that the file was written after the change, so the value in it is the player's own. */
static void Cvar_Retired_f(void) {
    if (Cmd_Argc() != 3) {
        fprintf(stderr, "usage: cvarretired <name> <old default>\n");
        return;
    }
    FOR_LOOP(i, num_cvar_old) {
        if (strcmp(cvar_old[i].name, Cmd_Argv(1)) || strcmp(cvar_old[i].value, Cmd_Argv(2))) continue;
        cvar_old[i].known = cvar_shipped;
        return;
    }
    if (cvar_shipped) return; /* the file of another version, whose changed default is still today's here */
    if (num_cvar_old >= CVAR_MAX_OLD_DEFAULTS) {
        fprintf(stderr, "cvarretired: \"%s\" left out\n", Cmd_ArgsFrom(1));
        return;
    }
    oldDefault_t *old = &cvar_old[num_cvar_old++];
    snprintf(old->name, sizeof(old->name), "%s", Cmd_Argv(1));
    snprintf(old->value, sizeof(old->value), "%s", Cmd_Argv(2));
}

/* Before the shipped config.cfg. */
void Cvar_BeginConfigs(void) {
    FOR_LOOP(i, num_cvar_old) MemFree(cvar_old[i].now);
    memset(cvar_old, 0, sizeof(cvar_old));
    num_cvar_old = 0, cvar_shipped = false;
}

/* After the shipped config.cfg, before the player's. */
void Cvar_KeepDefaults(void) {
    Sys_MutexLock(&cvar_lock);
    FOR_LOOP(i, num_cvar_old) {
        cvar_t const *var = Cvar_FindVar(cvar_old[i].name);
        cstring_t const now = var ? Cvar_KeptValue(var) : NULL;
        if (now) cvar_old[i].now = Cvar_CopyString(now);
        else fprintf(stderr, "cvarretired: %s has no default today\n", cvar_old[i].name);
    }
    Sys_MutexUnlock(&cvar_lock);
    cvar_shipped = true;
}

/* After the player's config.cfg: a default that changed since that file was written gives way to today's. */
void Cvar_DropOldDefaults(void) {
    Sys_MutexLock(&cvar_lock);
    FOR_LOOP(i, num_cvar_old) {
        oldDefault_t const *old = &cvar_old[i];
        cvar_t const *var = old->known || !old->now ? NULL : Cvar_FindVar(old->name);
        cstring_t const kept = var ? Cvar_KeptValue(var) : NULL;
        if (!kept || strcmp(kept, old->value)) continue;
        Cvar_SetLocked(old->name, old->now);
        fprintf(stderr, "%s: an earlier version's default \"%s\" is now \"%s\"\n", old->name, old->value, old->now);
    }
    Sys_MutexUnlock(&cvar_lock);
}

/* The launcher or the game it started may have written the config (now) since this program saw it (seen): those
 * changes go into the file just written (Config_Merge). cvar_config_seen stays this program's own text, not the merged
 * one: its cvars still hold the old values, and the next write would take them for changes made here. */
static void Cvar_MergeConfig(cstring_t filename, cstring_t seen, cstring_t now) {
    string_t const merged = Config_Merge(cvar_config_seen, seen, now);
    FILE *file = strcmp(merged, cvar_config_seen) ? fopen(filename, "wb") : NULL;
    if (file) {
        fputs(merged, file), fclose(file);
        fprintf(stderr, "Kept another program's changes to %s\n", filename);
    }
    MemFree(merged);
}

void Cvar_WriteConfig(cstring_t filename) {
    FILE *file;
    uint32_t count = 0;

    if (!filename || !*filename) {
        filename = Cvar_String("config", "");
    }
    bool const shared = cvar_config_seen && !strcmp(filename, Cvar_String("config", ""));
    string_t const now = shared ? Cvar_ReadLocalConfig(filename) : NULL;
    file = fopen(filename, "wb");
    if (!file) {
        fprintf(stderr, "Couldn't write %s\n", filename);
        MemFree(now);
        return;
    }
    fprintf(file, "// generated by %s, do not modify\n", BZ_GAME);
    fprintf(file, "// Loaded after the shipped game defaults and before autoexec.cfg. Lists the changed key bindings only.\n\n");
    Key_WriteBindings(file);
    fprintf(file, "\n");
    FOR_LOOP(i, num_cvar_old) {
        fprintf(file, "cvarretired %s \"", cvar_old[i].name);
        Cvar_WriteEscaped(file, cvar_old[i].value);
        fprintf(file, "\"\n");
    }
    Sys_MutexLock(&cvar_lock);
    FOR_EACH_LIST(cvar_t, var, cvar_vars) {
        if (!(var->flags & CVAR_ARCHIVE) || Cvar_IsSessionOnly(var->name) || Cvar_IsObsolete(var->name) ||
            !Cvar_KeptValue(var)) {
            continue;
        }
        fprintf(file, "seta %s \"", var->name);
        Cvar_WriteEscaped(file, Cvar_KeptValue(var));
        fprintf(file, "\"\n");
        count++;
    }
    Sys_MutexUnlock(&cvar_lock);
    fclose(file);
    if (!strcmp(filename, Cvar_String("config", ""))) {
        string_t const seen = cvar_config_seen;
        cvar_config_seen = Cvar_ReadLocalConfig(filename);
        if (now && cvar_config_seen) Cvar_MergeConfig(filename, seen, now);
        MemFree(seen);
    }
    MemFree(now);
    fprintf(stderr, "Wrote %u archived cvars to %s\n", count, filename);
}

static void Cvar_WriteConfig_f(void) {
    Cvar_WriteConfig(Cmd_Argc() > 1 ? Cmd_Argv(1) : Cvar_String("config", ""));
}

static void Cvar_Exec_f(void) {
    if (Cmd_Argc() != 2) {
        fprintf(stderr, "usage: exec <filename>\n");
        return;
    }
    if (!Cvar_LoadConfig(Cmd_Argv(1))) fprintf(stderr, "exec: %s is no game file and no disk file\n", Cmd_Argv(1));
}

static bool Cvar_ApplyDashArg(int argc, cstring_t *argv, int *index, cstring_t name) {
    cstring_t arg = argv[*index];
    size_t len = strlen(name);

    if (arg[0] != '-' || strncmp(arg + 1, name, len)) {
        return false;
    }
    if (arg[len + 1] == '\0' && *index + 1 < argc) {
        Cvar_Set(name, argv[++(*index)]);
        return true;
    }
    return false;
}

bool Cvar_ApplyBooleanCommandLineFlag(cstring_t name) {
    if (!name || !*name) {
        return false;
    }
    if (!strcmp(name, "vid_modes")) {
        Cvar_Set("vid_modes", "1");
        return true;
    }
    if (!strcmp(name, "com_fast_forward")) {
        Cvar_Set("com_fast_forward", "1");
        return true;
    }
    if (!strcmp(name, "tft")) {
        Cvar_Set("fs_expansion", "1");
        return true;
    }
    if (!strcmp(name, "roc")) {
        Cvar_Set("fs_expansion", "0");
        return true;
    }
    return false;
}

void Cvar_ApplyConfigCommandLine(int argc, cstring_t *argv) {
    for (int i = 1; i < argc; i++) {
        cstring_t arg = argv[i];

        if (!arg || !*arg) {
            continue;
        }
        if (Cvar_ApplyDashArg(argc, argv, &i, "config")) {
            continue;
        }
    }
}

void Cvar_ApplyCommandLine(int argc, cstring_t *argv) {
    for (int i = 1; i < argc; i++) {
        cstring_t arg = argv[i];

        if (!arg || !*arg) {
            continue;
        }
        if (Cvar_ApplyDashArg(argc, argv, &i, "connect")) {
            continue;
        }
        if (Cvar_ApplyDashArg(argc, argv, &i, "data")) {
            continue;
        }
        if (arg[0] == '-' && Cvar_ApplyBooleanCommandLineFlag(arg + 1)) {
            continue;
        }
    }
}

/* Config-owned compatibility names share one cvar, including flags and archived output. */
static void Cvar_Alias_f(void) {
    cstring_t name = Cmd_Argv(1), dest = Cmd_Argv(2);
    cvar_t *target, *old;
    if (Cmd_Argc() != 3 || !Cvar_NameIsValid(name) || !Cvar_NameIsValid(dest) || !strcmp(name, dest)) {
        fprintf(stderr, "usage: cvar_alias <old-name> <canonical-name>\n");
        return;
    }
    target = Cvar_FindVar(dest);
    if (!target) {
        fprintf(stderr, "cvar_alias: define canonical cvar %s first\n", dest);
        return;
    }
    FOR_EACH_LIST(cvarAlias_t, alias, aliases) {
        if (strcmp(alias->name, name)) continue;
        if (alias->target != target) fprintf(stderr, "cvar_alias: %s already names %s\n", name, alias->target->name);
        return;
    }
    if (!aliases_open) {
        fprintf(stderr, "cvar_alias: declare %s in startup config before modules cache cvars\n", name);
        return;
    }
    old = Cvar_FindVar(name);
    if (old == target) {
        fprintf(stderr, "cvar_alias: %s would replace its own canonical name\n", name);
        return;
    }
    if (old) {
        /* Early command-line settings can precede the shipped alias declaration. Keep their value and flags. */
        Cvar_Set(target->name, old->string);
        /* The command line runs again after the configs and marks the canonical cvar run-only then. */
        target->flags |= old->flags & ~CVAR_CMDLINE;
        FOR_EACH_LIST(cvarAlias_t, alias, aliases)
            if (alias->target == old) alias->target = target;
        for (cvar_t **link = &cvar_vars; *link; link = &(*link)->next) {
            if (*link != old) continue;
            *link = old->next;
            MemFree((void *)old->name); MemFree(old->string); MemFree(old->saved); MemFree(old);
            break;
        }
    }
    cvarAlias_t *alias = MemAlloc(sizeof(*alias));
    *alias = (cvarAlias_t){ .next = aliases, .name = Cvar_CopyString(name), .target = target };
    aliases = alias;
}

/* Alias migration may retire old cvars only before modules retain cvar pointers. */
void Cvar_EndConfig(void) { aliases_open = false; }

static void Cvar_InitOptions(void);

void Cvar_Init(void) {
    aliases_open = true;
    Cmd_AddCommand("cvar_alias", Cvar_Alias_f);
    Cmd_AddCommand("cvarretired", Cvar_Retired_f);
    Cmd_AddCommand("set", Cvar_Set_f);
    Cmd_AddCommand("seta", Cvar_SetA_f);
    Cmd_AddCommand("cvarlist", Cvar_List_f);
    Cmd_AddCommand("exec", Cvar_Exec_f);
    Cmd_AddCommand("writeconfig", Cvar_WriteConfig_f);

    {
        static PATHSTR config_path;

        FS_ConfigPath("config.cfg", config_path, sizeof(config_path));
        Cvar_GetD("config", config_path, 0, "writable config file; loaded/saved on startup");
    }
    /* Resolved filesystem roots, exposed as cvars so UI/game modules (shared
     * libs that can't reach common.c statics) can locate their own user files. */
    Cvar_GetD("fs_basepath", FS_BasePath(), 0, "read-only engine/share data directory");
    Cvar_GetD("fs_homepath", FS_HomePath(), 0, "writable per-user directory (empty if unavailable)");
    Cvar_GetD("data",             "",                  CVAR_ARCHIVE, "override game data directory path");
    Game_InitCvars();
    Cvar_GetD("connect",          "",                  0,            "server address to connect to at startup");
    Cvar_GetD("online_force_relay", "0",               0,            "force EOS relay transport; set before entering Internet games for the first time");
    Cvar_GetD("cl_debug_entities","0",                 0,            "log client-side entity sync events");
    Cvar_GetD("sv_debug_entities","0",                 0,            "log server-side entity sync events");
    Cvar_GetD("r_debug_entities", "0",                 0,            "log renderer entity lifecycle events");
    Cvar_GetD("menu_module",        "menu",                CVAR_ARCHIVE, "UI shared library name");
    Cvar_GetD("g_module",         "game",              CVAR_ARCHIVE, "game logic shared library name");
    Cvar_GetD("camera_trace", "0", 0,
              "emit opt-in camera trace samples for game camera setup applications");
    Cvar_GetD("game_port",        PORT_SERVER_STRING,  CVAR_ARCHIVE, "UDP port the game server listens on");
    Cvar_GetD("name",             "Player",            CVAR_ARCHIVE, "player display name shown in lobbies");
    Cvar_GetD("sv_cheats",        "0",                 0,            "enable cheat commands on this server");
    Cvar_GetD("sv_rate",          "0",                 0,            "UDP client link in bytes/second; snapshots due while it drains are skipped; 0=unlimited");
    Cvar_GetD("sv_rejoin_minutes", BZ_XSTR(BZ_REJOIN_MINUTES), CVAR_ARCHIVE, "minutes a LAN game holds a lost slot for a rejoin; 0=leave at once");
    Cvar_GetD("sv_rejoin_pause", "0", CVAR_ARCHIVE, "pause a LAN game while waiting for disconnected players to rejoin");
    Cvar_GetD("sv_host_transfer", "1", CVAR_ARCHIVE | CVAR_UI,
              "1=when a LAN game's host leaves or is lost, another player's machine goes on with it; this machine as host and as guest");
    Cvar_GetD("sv_host_copy_seconds", "60", CVAR_ARCHIVE,
              "seconds between two copies of a LAN game for the machine that goes on when the host is lost; 0=only when it leaves");
    Cvar_GetD("dedicated",        "0",                 0,            "dedicated server mode (no client)");
    Cvar_GetD("com_frame_limit",  "0",                 0,            "exit after N main-loop iterations; 0=disabled");
    Cvar_GetD("sv_lobby_waiting", "0",                 0,            "LAN lobby players still without the map (the host's Start stays disabled)");
    Cvar_GetD("com_cmdfile",      "",                  0,            "run this file's lines as console commands once, then delete it (scripted control)");
    Cvar_GetD("com_profile",      "0",                 0,            "log one-second client/server stage timings and gameplay FPS samples; 2 adds one [SV_TICK] line per server tick");
    Cvar_GetD("com_server_worker",BZ_SERVER_THREAD_DEFAULT, CVAR_ARCHIVE, "run the local server on its own thread while the client draws; 0=one thread");
    Cvar_GetD("com_fast_forward", "0",                 0,            "run one fixed server tick per main-loop frame");
    Cvar_GetD("scr_showfps",      "0",                 CVAR_ARCHIVE | CVAR_UI,
              "FPS display: 0=off, 1=simple, 2=medium, 3=full");
    Cvar_GetD("skip_cutscene",    "0",                 0,            "skip intro cutscene on startup");
    Cvar_GetD("vid_mode",         "0",                 CVAR_ARCHIVE, "resolution index: 0=640x480, 1=800x600, 2=1024x768, ...");
    Cvar_GetD("vid_native",       "0",                 CVAR_ARCHIVE, "use the current desktop resolution instead of vid_mode");
    Cvar_GetD("vid_fullscreen",   "0",                 CVAR_ARCHIVE, "window mode: 0=windowed, 1=fullscreen");
    Cvar_GetD("vid_modes",        "0",                 0,            "log SDL display modes during video initialization");
    /* Registered here so the documented `+vid_hidden 1` is applied before the window opens: an unregistered name
     * stayed a late command, ran after R_Init and was refused, and the "hidden" run showed its window. */
    Cvar_GetD("vid_hidden",       "0",                 0,            "create the window hidden (scripted captures)");
    Cvar_GetD("r_particles",      "2",                 CVAR_ARCHIVE | CVAR_UI,
              "particle emitters: 0=low (a quarter of the emissions), 1=medium (half), 2=high (all)");
    Cvar_GetD("r_bloom",          "0",                 CVAR_ARCHIVE | CVAR_UI,
              "glow around fires and other bright things in the 3D view: 0=off, 100=normal, up to 200");
    Cvar_GetD("r_contact_shading", "0",                CVAR_ARCHIVE | CVAR_UI,
              "soft shade where units, buildings and trees meet the ground: 0=off, 1=on");
    Cvar_GetD("r_ground_cull",    "1",                 CVAR_ARCHIVE, "skip off-screen Warcraft III ground segments");
    Cvar_GetD("r_unit_shadows",   "1",                 CVAR_ARCHIVE | CVAR_UI,
              "shadows: 0=off, 1=classic (shadow textures and baked terrain shadows), 2=real-time shadow map");
    Cvar_GetD("r_lighting",       "0",                 CVAR_ARCHIVE | CVAR_UI,
              "lighting: 0=classic (per-vertex, clipped, linear fog), 1=enhanced (per-pixel HDR, filmic tone curve, aerial fog)");
    Cvar_GetD("r_fire_shadows",   "0",                 CVAR_ARCHIVE | CVAR_UI,
              "shadows cast by the four strongest fires and spells in view, with enhanced lighting and real-time unit shadows: 0=off, 1=on");
    Cvar_GetD("r_glow_lights",    "0",                 CVAR_ARCHIVE | CVAR_UI,
              "enhanced lighting: fires, missiles and spells without a light of their own light their surroundings: 0=off, 1=on");
    Cvar_GetD("r_flicker",        "0",                 CVAR_ARCHIVE | CVAR_UI, "enhanced lighting: firelight wavers: 0=off, 1=on");
    Cvar_GetD("r_water",          "0",                 CVAR_ARCHIVE | CVAR_UI,
              "water: 0=classic (textured, depth-tinted), 1=enhanced (sky reflection, sparkle, depth shading, shore foam)");
    Cvar_GetD("fs_reforged",      "0",                 CVAR_ARCHIVE | CVAR_UI,
              "the world's art from the Warcraft III: Reforged install in fs_reforged_dir, from the next map: 0=classic, 1=Reforged");
    Cvar_GetD("r_reforged_environment", "1", CVAR_ARCHIVE | CVAR_UI, "with fs_reforged 1, the ground, cliffs, water, trees and doodads, from the next map: 0=classic, 1=Reforged");
    Cvar_GetD("r_reforged_units",  "1", CVAR_ARCHIVE | CVAR_UI, "with fs_reforged 1, units that are no heroes, from the next map: 0=classic, 1=Reforged");
    Cvar_GetD("r_reforged_heroes", "1", CVAR_ARCHIVE | CVAR_UI, "with fs_reforged 1, heroes, from the next map: 0=classic, 1=Reforged");
    Cvar_GetD("r_reforged_buildings", "1", CVAR_ARCHIVE | CVAR_UI, "with fs_reforged 1, buildings, from the next map: 0=classic, 1=Reforged");
    Cvar_GetD("r_reforged_icons",  "1", CVAR_ARCHIVE | CVAR_UI, "with fs_reforged 1, the icons and the HUD, from the next map: 0=classic, 1=Reforged");
    Cvar_GetD("r_reforged_effects", "1", CVAR_ARCHIVE | CVAR_UI, "with fs_reforged 1, spells, missiles and items, from the next map: 0=classic, 1=Reforged");
    Cvar_GetD("r_reforged_groups", "0", 0, "which of Reforged's art is drawn, a bit for each group and one more while any may be; set by the game");
    Cvar_GetD("fs_reforged_dir",  BZ_REFORGED_DIR,     CVAR_ARCHIVE, "folder of the Warcraft III: Reforged install that fs_reforged reads");
    Cvar_GetD("r_anisotropy",     "1",                 CVAR_ARCHIVE | CVAR_UI,
              "anisotropic texture filtering: 1=off, 2, 4, 8 or 16 (up to the driver's maximum)");
    Cvar_GetD("r_async_load",     "1",                 0,
              "decode newly referenced models and textures on background worker threads");
    Cvar_GetD("r_vsync",          "0",                 CVAR_ARCHIVE | CVAR_UI, "vertical sync: 0=off (use for perf testing), 1=on");
    Cvar_GetD("r_cursor",         "0",                 CVAR_ARCHIVE, "cursor: 0=native SDL, 1=game-authored");
    Cvar_GetD("r_stats",          "0",                 0,            "print per-frame draw/world stats to console each second");
    Cvar_GetD("r_profile",        "0",                 0,            "frame timings: 0=off, 1=CPU/particles, 2=CPU and async GPU queries");
    Cvar_GetD("r_program_cache",  "1",                 0,            "skip unchanged GL program bindings; 0 enables uncached profiling");
    Cvar_GetD("r_mdx_local_pose_cache", "1",            0,            "reuse exact MDX local poses between instances within a render view");
    Cvar_GetD("r_mdx_instancing", "1",                 0,            "draw units of one model as instanced batches (0: one draw per unit and layer)");
    Cvar_GetD("r_norefresh",      "0",                 0,            "skip all screen rendering while client/server processing continues");
    Cvar_GetD("r_entities",       "1",                 0,            "render game entities (units, buildings, etc.)");
    Cvar_GetD("r_fogofwar",       "1",                 0,            "render fog-of-war overlay");
    Cvar_GetD("r_render_scale",   "100",               CVAR_ARCHIVE | CVAR_UI,
              "3D render scale percentage; UI remains at native resolution");
    Cvar_GetD("r_upscale",        "0",                 CVAR_ARCHIVE | CVAR_UI,
              "how a reduced r_render_scale reaches the screen: 0=bilinear, 1=AMD FSR 1 (EASU), 2=Apple MetalFX, or FSR 1 where there is none");
    Cvar_GetD("r_sharpen",        "0",                 CVAR_ARCHIVE | CVAR_UI,
              "3D view sharpening (AMD FSR 1 RCAS): 0=off .. 100=strongest");
    Cvar_GetD("r_fxaa",           "0",                 CVAR_ARCHIVE | CVAR_UI, "FXAA on the 3D view: 0=off, 1=on");
    Cvar_GetD("r_gamma",          "1",                 CVAR_ARCHIVE | CVAR_UI,
              "display gamma over the whole frame: 1=unchanged, above 1 brighter, below darker");
    Cvar_GetD("r_hdr",            "0",                 CVAR_ARCHIVE | CVAR_UI, "request HDR on a Wayland display or an Apple silicon Mac (restart)");
    Cvar_GetD("r_hdr_calibrate",  "0",                 CVAR_UI, "HDR options preview: scene, white, highlights, shadows");
    Cvar_GetD("r_hdr_compare",    "0",                 CVAR_UI, "HDR options: compare with the values from before the page opened");
    Cvar_GetD("r_hdr_white",      "160",               CVAR_ARCHIVE | CVAR_UI, "HDR paper white and UI in nits (80..250)");
    Cvar_GetD("r_hdr_peak",       "0",                 CVAR_ARCHIVE | CVAR_UI, "HDR highlight ceiling in nits, 0 follows display metadata");
    Cvar_GetD("r_hdr_preview",    "0",                 0, "SDR diagnostic: show world highlights above paper white in orange");
    Cvar_InitOptions();
}

/* The Options screens' Sound and Gameplay settings: archived, and offered to a game's in-game Options dialog (CVAR_UI),
 * which edits them through server-authored cvar controls (docs/gameplay-and-sound-options.md). */
static void Cvar_InitOptions(void) {
    Cvar_GetD("s_volume",        "1",                 CVAR_ARCHIVE | CVAR_UI, "game sound effects volume: 0.0..1.0");
    Cvar_GetD("s_responses",      "1",                 CVAR_ARCHIVE | CVAR_UI, "play unit responses (spoken replies)");
    Cvar_GetD("s_mastervolume",   "1",                 CVAR_ARCHIVE | CVAR_UI, "volume of everything heard: 0.0..1.0");
    Cvar_GetD("s_voicevolume",    "1",                 CVAR_ARCHIVE | CVAR_UI, "speech volume (dialogue, unit responses): 0.0..1.0");
    Cvar_GetD("s_ambientvolume",  "1",                 CVAR_ARCHIVE | CVAR_UI, "ambience volume (day/night loops, doodads): 0.0..1.0");
    Cvar_GetD("s_uivolume",       "1",                 CVAR_ARCHIVE | CVAR_UI, "interface sound volume (clicks, alerts): 0.0..1.0");
    Cvar_GetD("s_dynamics",       "0",                 CVAR_ARCHIVE | CVAR_UI, "audio mode: 0=wide, 1=normal, 2=night (quiet listening)");
    Cvar_GetD("s_mono",           "0",                 CVAR_ARCHIVE | CVAR_UI, "1=both ears hear the same mono mix");
    Cvar_GetD("s_background",     "1",                 CVAR_ARCHIVE | CVAR_UI, "0=silence while the window is not focused");
    Cvar_GetD("s_device",         "",                  CVAR_ARCHIVE,           "output device name; empty is the system's default");
    Cvar_GetD("cl_subtitles",     "1",                 CVAR_ARCHIVE | CVAR_UI | CVAR_USERINFO,
              "show cinematic and gameplay dialogue text");
    Cvar_GetD("sv_replay_autosave", "0",               CVAR_ARCHIVE | CVAR_UI,
              "keep a copy of every recorded game beside replays/LastReplay.owr: 0=no, 1=named by date, 2=by map and players");
    Cvar_GetD("sv_autosave",      "5",                 CVAR_ARCHIVE | CVAR_UI,
              "minutes of play between the saves a solo game makes by itself, of which the newest three stay; 0=none");
    Cvar_GetD("ui_hud_mode",      "0",                 CVAR_ARCHIVE | CVAR_UI, "HUD layout: 0=classic, 1=modern (full-width edge-anchored)");
    Cvar_GetD("cl_camera_edge_scroll", "0",            CVAR_ARCHIVE | CVAR_UI, "1=the camera scrolls when the mouse touches the screen's edge");
    Cvar_GetD("cl_camera_scroll_speed", "0",           CVAR_ARCHIVE | CVAR_UI,
              "arrow keys' and gamepad stick's scroll speed, world units per second; config.cfg sets 1400");
    Cvar_GetD("cl_camera_mouse_scroll_speed", "1400",  CVAR_ARCHIVE | CVAR_UI, "screen edge scroll speed, world units per second");
    Cvar_GetD("cl_entity_overlay_default", "0",        CVAR_ARCHIVE | CVAR_UI, "1=always show health bars");
    Cvar_GetD("cl_deny_indicator", "1",                CVAR_ARCHIVE | CVAR_UI,
              "1=draw the game's floating texts marked with this option (UI_TEXT_OPTION), a unit's own side's kill");
    Cvar_GetD("cl_enhanced_tooltips", "1",             CVAR_ARCHIVE | CVAR_UI,
              "0=tooltips without their detail: no description, no resource-bar tooltip (UI_TOOLTIP_DETAIL_BEGIN)");
    Cvar_GetD("cl_formation_toggle", "1",              CVAR_ARCHIVE | CVAR_UI,
              "1=holding Alt on a move order flips formation movement for that order");
    Cvar_GetD("cl_subgroup_order", "0",                CVAR_ARCHIVE | CVAR_UI,
              "1=holding Ctrl gives an order only to the selection's highlighted (Tab) subgroup");
    Cvar_GetD("cl_custom_keys",   "0",                 CVAR_ARCHIVE | CVAR_UI,
              "1=read the player's own hotkeys and button positions (CustomKeys.txt) at each map load");
    Cvar_GetD("cl_quick_cast",    "0",                 CVAR_ARCHIVE | CVAR_UI | CVAR_USERINFO,
              "1=a targeted spell's hotkey casts at the cursor; an area spell casts when the key is let go; "
              "a spell's own QuickCast in CustomKeys.txt (the Hotkeys page) comes first");
    Cvar_GetD("cl_selection_limit", "24",              CVAR_ARCHIVE | CVAR_UI | CVAR_USERINFO,
              "units a selection and a control group hold, 1 to 64; the game may allow fewer (Warcraft III: 12 or 24)");
    Cvar_GetD("cl_box_army",      "0",                 CVAR_ARCHIVE | CVAR_UI | CVAR_USERINFO,
              "1=a drag box over fighting units leaves workers out; holding Ctrl takes them too");
    Cvar_GetD("cl_autocast_on",   "0",                 CVAR_ARCHIVE | CVAR_UI | CVAR_USERINFO,
              "1=your units' automatic abilities (repair, healing, arrows) start switched on, also in a loaded game");
    Cvar_GetD("r_player_colors",  "0",                 CVAR_ARCHIVE | CVAR_UI,
              "player colour palette of tinted names and markers: 0=classic (1.29.2), 1=reforged; each player's own");
    Cvar_GetD("r_health_bar_colors", "0",              CVAR_ARCHIVE | CVAR_UI,
              "what the bars over units are coloured by: 0=life (1.29.2), 1=whose unit it is, 2=the same, colour-blind safe");
    Cvar_GetD("cl_game_timer",    "1",                 CVAR_ARCHIVE | CVAR_UI | CVAR_USERINFO,
              "1=the elapsed game time under the day/night clock (Reforged 2.0's timer; /time flips it for a game)");
    Cvar_GetD("cl_reforged_hud",  "0",                 CVAR_USERINFO,
              "1=this game draws Reforged's HUD (fs_reforged, r_reforged_icons and a readable install); set by the game, tells the server how to lay out the HUD");
    Cvar_GetD("cl_mine_workers",  "1",                 CVAR_ARCHIVE | CVAR_UI | CVAR_USERINFO,
              "1=the number of your workers on each mine they harvest, over the mine (Reforged 2.0's counter)");
    Cvar_GetD("cl_ally_cursors",  "1",                 CVAR_ARCHIVE | CVAR_UI | CVAR_USERINFO,
              "1=see where your allies point; of every ally whose cl_share_plans is on");
    Cvar_GetD("cl_ally_orders",   "1",                 CVAR_ARCHIVE | CVAR_UI | CVAR_USERINFO,
              "1=see what each ally is about to order or to build, and where");
    Cvar_GetD("cl_ally_selections", "1",               CVAR_ARCHIVE | CVAR_UI | CVAR_USERINFO,
              "1=see what each ally has selected");
    Cvar_GetD("cl_share_plans",   "1",                 CVAR_ARCHIVE | CVAR_UI | CVAR_USERINFO,
              "0=your allies see none of your pointer, next orders and selection, whatever they turned on");
    Cvar_GetD("cl_chat_from",     "0",                 CVAR_ARCHIVE | CVAR_UI | CVAR_USERINFO,
              "whose chat lines a game shows you: 0=everyone's, 1=your allies' alone, 2=nobody's; your own always");
    Cvar_GetD("cl_muted_players", "",                  CVAR_ARCHIVE,
              "names muted for good, the first in front, a backslash between two; /mute NAME in chat adds one (common/mute_list.h)");
}
