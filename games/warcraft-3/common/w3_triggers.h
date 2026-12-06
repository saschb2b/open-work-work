#ifndef W3_TRIGGERS_H
#define W3_TRIGGERS_H

#include "common/stb_slk.h"
#include "games/warcraft-3/common/w3_codec.h"

/* war3map.wtg and war3map.wct, the map's GUI triggers, as far as the editor reads them before it has a Trigger Editor
 * of its own (w3_triggers.c, docs/editor/map-script.md): categories and triggers whose events, conditions and actions
 * take no parameter, which is what World Editor 1.29.2 puts into a new map (UI\TriggerData.txt's [DefaultTriggers]:
 * Melee Initialization) and what 175 of the install's 187 maps hold. Anything more (variables, a function with
 * parameters, custom text, a disabled or commented trigger) is refused with its reason, so the script generator
 * leaves that map's script alone. Used by New Map (w3_newmap.c), which writes the default triggers, and by the whole
 * script (w3_jassgen_whole.c), which writes the Triggers section from them. */

#define WTG_MAGIC MAKEFOURCC('W', 'T', 'G', '!') // war3map.wtg's first four bytes
#define WTG_ROC 4       // war3map.wtg version of Reign of Chaos maps (war3map.wct: 0)
#define WTG_TFT 7       // of The Frozen Throne maps (war3map.wct: 1)
#define WTG_ROC_SUB 1   // the number after the categories: 1 in version 4 files, 2 in version 7
#define WTG_TFT_SUB 2

/* What a function of a trigger is: war3map.wtg's number, and the section of UI\TriggerData.txt that lists it. */
typedef enum { WTG_EVENT, WTG_CONDITION, WTG_ACTION, WTG_KINDS } wtgKind_t;

typedef struct {
    uint32_t id;
    char *name;
    uint32_t comment; /* version 7: the category is a comment */
} wtgCategory_t;

/* A function without parameters: its kind, its name in UI\TriggerData.txt, whether it is enabled. */
typedef struct {
    uint32_t kind;
    char *name;
    uint32_t enabled;
} wtgFunc_t;

typedef struct {
    char *name, *desc;
    uint32_t comment;                /* version 7 */
    uint32_t enabled, custom, off;   /* custom: its text is in war3map.wct; off: initially off */
    uint32_t runinit;                /* run on map initialization: custom text triggers only */
    uint32_t category;
    ARRAY(wtgFunc_t, funcs);
} wtgTrigger_t;

/* Both files of a map. version is war3map.wtg's; war3map.wct's follows from it. note is war3map.wct's comment over
 * the map's custom script code (version 7). */
typedef struct {
    uint32_t magic, version, sub, vars;
    ARRAY(wtgCategory_t, categories);
    ARRAY(wtgTrigger_t, triggers);
    char *note;
} w3Triggers_t;

/* A file's bytes: read from, or written for the caller to free. */
typedef struct { ARRAY(uint8_t, bytes); } w3Bytes_t;

/* A World Editor string by its key (WESTRING_...), for the default triggers' names; ctx is the caller's. */
typedef cstring_t (*w3TrigText_f)(void *ctx, cstring_t key);

/* The files' bytes as triggers. data is UI\TriggerData.txt: a function it lists with parameters, or does not list,
 * is not read. False with the reason in err when the files hold more than the struct does; out is then empty. */
bool W3_ReadTriggers(w3Bytes_t wtg, w3Bytes_t wct, stbIniCache_t const *data, w3Triggers_t *out, char *err, size_t errsz);
/* The triggers as the two files' bytes, which the caller frees. False when out of memory. */
bool W3_WriteTriggers(w3Triggers_t const *t, w3Bytes_t *wtg, w3Bytes_t *wct);
/* The triggers World Editor puts into a new map: [DefaultTriggerCategories] and [DefaultTriggers] of data, their
 * names through text. note is the custom script code's comment. False, logged, when data lacks them. */
bool W3_DefaultTriggers(stbIniCache_t const *data, w3TrigText_f text, void *ctx, bool tft, w3Triggers_t *out);
void W3_FreeTriggers(w3Triggers_t *t);
/* Whether a trigger runs at map initialization: it holds UI\TriggerData.txt's MapInitializationEvent. */
bool W3_TriggerRunsAtInit(wtgTrigger_t const *t);
/* The name an action is called by in the script: its _ScriptName in data when it has one, else its own. */
cstring_t W3_TriggerScriptName(stbIniCache_t const *data, cstring_t action);

#endif
