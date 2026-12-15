/* The block view uses the selected GUI trigger's WTG tree, including its empty branches. */
#ifndef ed_trigblocks_h
#define ed_trigblocks_h

#include "ed_trigger_local.h"

/* New labels, outside World Editor's data, from OpenWorkWorkEditStrings.txt. */
typedef enum {
    TB_NEW, TB_BLOCKS, TB_LIST, TB_WHEN, TB_ONLY, TB_THEN, TB_START, TB_CHECK, TB_ORDER,
    TB_EVENT, TB_CONDITION, TB_ACTION, TB_TRY, TB_WELCOME, TB_DELAY, TB_GOLD, TB_MESSAGE, TB_CHOOSE,
    TB_VALUE, TB_OPTIONS, TB_NONE, TB_NUMBER, TB_TOGGLE, TB_MOVE, TB_UP, TB_DOWN, TB_REMOVE,
    TB_VARIABLE, TB_INDEX, TB_FIRST, TB_HINT, TB_MAP, TB_AFTER, TB_EVERY, TB_ENTER, TB_UNIT, TB_CHAT,
    TB_OWNER, TB_KIND, TB_COMPARE, TB_SEND, TB_WAIT, TB_GIVE, TB_CREATE, TB_IF, TB_LOOP, TB_PICK, TB_LIMIT, TB_COUNT
} edBlockText_t;

extern char ed_block_text[TB_COUNT][ED_MAX_STRING];

/* A borrowed view of one lane. Top-level lanes share funcs. A block's branches share subs. */
typedef struct {
    wtgFunc_t **items;
    uint32_t *count, group;
    wtgKind_t kind;
} edBlockList_t;

/* A parameter of a function, followed by index array subscripts (zero for the parameter itself). */
typedef struct {
    wtgFunc_t *func;
    uint32_t idx, index;
    bool event;
} edBlockSlot_t;

/* A value selected from the typed picker, or a checked literal. The key is copied on commit. */
typedef struct {
    wtgParamType_t type;
    cstring_t key;
    wtgKind_t kind;
    bool array;
} edBlockValue_t;

void Ed_BlocksReset(void);
void Ed_BlocksToolbar(bool gui);
bool Ed_BlocksShown(void);
void Ed_BlocksReveal(wtgFunc_t const *added);
void Ed_BlocksDraw(wtgTrigger_t *g, float h);
void Ed_BlockPick(edBlockList_t list);
void Ed_BlockEdit(edBlockSlot_t slot, cstring_t hint);
void Ed_BlockDismiss(void);
bool Ed_BlockDialog(void);

wtgParam_t *Ed_BlockParam(edBlockSlot_t slot);
void Ed_BlockType(edBlockSlot_t slot, char *out);
wtgKind_t Ed_BlockKind(cstring_t type);
bool Ed_BlockCanType(cstring_t type);
bool Ed_BlockValid(cstring_t type, cstring_t value);
bool Ed_BlockSet(edBlockSlot_t slot, edBlockValue_t value);
bool Ed_BlockAdd(edBlockList_t list, cstring_t key);
bool Ed_BlockExample(edBlockText_t example);
bool Ed_BlockStart(wtgTrigger_t *g, edBlockText_t example);
void Ed_BlockRemove(edBlockList_t list, uint32_t at);
void Ed_BlockMove(edBlockList_t list, uint32_t from, uint32_t to);

#endif
