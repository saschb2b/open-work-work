/* handle_reuse.c: the count of what holds a handle number, and the free ones (#2897). Ours never used a number again,
 * so a long game's numbers ran away from 1.29.2's, and a map that compares one with a constant took the wrong branch.
 *
 * A number has one count for its object and one for each variable, argument, array element and hashtable entry set to
 * it. At zero it is free, and the last one that came free goes to the next object. A destroyed object gives up its own
 * count at the next step of 1.29.2's clock. handle-reuse.j, -when, -globals and -events measured all of this. */

#include "script/handle_reuse.h"
#include "script/handle_ids.h"
#include "script/region_walk.h"
#include "jass/jass.h"

#define BZ_JASS_NUMBERS_MAX (1u << 22) // numbers with a count; 32 MB for a map that leaks four million handles, whose
                                       // later ones are given only once
#define BZ_JASS_STEP_MS 5u // ms; the clock steps at which 1.29.2 clears what scripts destroyed (handle-reuse-globals.j "start")
#define BZ_JASS_EFFECT_HOLD_MS 5000u // ms; how much later a destroyed effect goes (handle-reuse-globals.j "destroyed-effect")
#define BZ_JASS_LIST_MIN 16u // entries; first size of a list, which then doubles

typedef struct {
    uint32_t holders : 31; /* 0: free, or lost for good (G_LoseTriggerActions) */
    uint32_t ended : 1;    /* its object was destroyed, so the object's own count goes or has gone */
    uint32_t life;         /* objects it was given to so far; counts of a former one's values are ignored */
} numberOwner_t;

typedef struct {
    jassNumber_t number;
    uint32_t at; /* ms; when its object's own count goes; 0 in the lists without a time */
} numberEntry_t;

/* In the order of `at`. `ending` is taken from `first` on and `free` from its end. */
typedef struct {
    ARRAY(numberEntry_t, items);
    uint32_t first, capacity;
} numberList_t;

/* What ends at one step goes in the order of the calls, but 1.29.2 clears removed units after everything else. */
enum { ENDING_OBJECTS, ENDING_UNITS, ENDING_EFFECTS, ENDING_COUNT };

static struct {
    ARRAY(numberOwner_t, owners); /* by id - JASS_OBJECT_ID_FIRST */
    uint32_t capacity;
    numberList_t free;                 /* the last one is given first */
    numberList_t ending[ENDING_COUNT]; /* the own counts of destroyed objects until their step */
    numberList_t events[MAX_TRIGGERS]; /* by trigger slot: its registrations' numbers in their order */
    uint32_t due;                      /* ms; at or before the first of `ending` */
    uint32_t newest;                   /* the number given last, until it is taken back */
    bool reused;                       /* whether that one came out of `free` */
} numbers;

/* Scripts run inside the timer pass at the time of their timer, else at the frame's. */
static uint32_t number_time(void) { return level.timer_at ? level.timer_at : level.time; }

static void list_add(numberList_t *list, numberEntry_t entry) {
    uint32_t const left = ARRAY_COUNT(list->items) - list->first;
    uint32_t at = ARRAY_COUNT(list->items);
    if (at == list->capacity) {
        numberEntry_t *const old = list->items;
        if (left >= list->capacity / 2) {
            list->capacity = MAX(BZ_JASS_LIST_MIN, list->capacity * 2);
            list->items = gi.MemAlloc((long)(list->capacity * sizeof(*old)));
        }
        if (left) memmove(list->items, old + list->first, left * sizeof(*old));
        if (old && old != list->items) gi.MemFree(old);
        list->first = 0, at = left;
    }
    ARRAY_COUNT(list->items) = at + 1;
    /* The timer pass goes back to its timers' times, so an earlier step can come in after a later one. */
    for (; at > list->first && list->items[at - 1].at > entry.at; at--) list->items[at] = list->items[at - 1];
    list->items[at] = entry;
}

static void list_free(numberList_t *list) {
    SAFE_DELETE(list->items, gi.MemFree);
    *list = (numberList_t){ 0 };
}

static uint32_t number_life(uint32_t id) {
    uint32_t const index = id - JASS_OBJECT_ID_FIRST;
    return index < ARRAY_COUNT(numbers.owners) ? numbers.owners[index].life : 0;
}

/* The number as the object that has it now holds it. */
static jassNumber_t number_current(uint32_t id) { return (jassNumber_t){ id, number_life(id) }; }

/* What counts `number` while its object has it. NULL once it came free, and for one that is not counted. */
static numberOwner_t *number_owner(jassNumber_t number) {
    uint32_t const index = number.id - JASS_OBJECT_ID_FIRST;
    numberOwner_t *const owner = index < ARRAY_COUNT(numbers.owners) ? numbers.owners + index : NULL;
    return owner && owner->holders && owner->life == number.life ? owner : NULL;
}

static void number_give(uint32_t id) {
    uint32_t const index = id - JASS_OBJECT_ID_FIRST;
    if (index >= BZ_JASS_NUMBERS_MAX) return;
    if (index >= numbers.capacity) {
        numberOwner_t *const old = numbers.owners;
        numbers.capacity = MAX(index + 1, numbers.capacity * 2);
        numbers.owners = gi.MemAlloc((long)(numbers.capacity * sizeof(*old)));
        if (old) {
            memcpy(numbers.owners, old, ARRAY_COUNT(numbers.owners) * sizeof(*old));
            gi.MemFree(old);
        }
    }
    ARRAY_COUNT(numbers.owners) = MAX(ARRAY_COUNT(numbers.owners), index + 1);
    numbers.owners[index] = (numberOwner_t){ .holders = 1, .life = numbers.owners[index].life + 1 };
}

/* One count less. Gives back what counted it when that was the last. */
static numberOwner_t *number_drop(jassNumber_t number) {
    numberOwner_t *const owner = number_owner(number);
    if (!owner || --owner->holders) return NULL;
    list_add(&numbers.free, (numberEntry_t){ .number = number });
    return owner;
}

/* Take the own counts whose step has come. Every count and every new object asks first, so the free numbers are always
 * in the order 1.29.2 has them. */
static void number_settle(void) {
    uint32_t const now = number_time();
    while (numbers.due <= now) {
        numberList_t *line = NULL;
        FOR_LOOP(i, ENDING_COUNT) {
            numberList_t *const other = numbers.ending + i;
            if (other->first == ARRAY_COUNT(other->items)) continue;
            if (!line || other->items[other->first].at < line->items[line->first].at) line = other;
        }
        numbers.due = line ? line->items[line->first].at : UINT32_MAX;
        if (numbers.due <= now) number_drop(line->items[line->first++].number);
    }
}

static void number_end(uint32_t id, uint32_t line) {
    jassNumber_t const number = number_current(id);
    numberOwner_t *const owner = number_owner(number);
    uint32_t const step = (number_time() / BZ_JASS_STEP_MS + 1) * BZ_JASS_STEP_MS;
    uint32_t const at = line == ENDING_EFFECTS ? step + BZ_JASS_EFFECT_HOLD_MS : step;
    if (!owner || owner->ended) return;
    owner->ended = true;
    list_add(numbers.ending + line, (numberEntry_t){ .number = number, .at = at });
    numbers.due = MIN(numbers.due, at);
}

uint32_t G_AllocJassObjectId(jass_t *j) {
    uint32_t id;
    number_settle();
    numbers.reused = ARRAY_COUNT(numbers.free.items) > 0;
    if (numbers.reused) id = numbers.free.items[--ARRAY_COUNT(numbers.free.items)].number.id;
    else if (level.last_jass_object_id < REGION_HANDLE_ID_BASE - 1)
        id = level.last_jass_object_id = MAX(level.last_jass_object_id + 1, JASS_OBJECT_ID_FIRST);
    else {
        if (j) jass_rterror(j, "JASS object id range exhausted");
        return 0;
    }
    number_give(id);
    return numbers.newest = id;
}

void G_ReturnNewestJassObjectId(uint32_t *script_id) {
    uint32_t const id = *script_id;
    numberOwner_t *const owner = number_owner(number_current(id));
    if (!id || id != numbers.newest) return;
    if (owner) owner->holders = 0, owner->life--;
    if (numbers.reused) list_add(&numbers.free, (numberEntry_t){ .number.id = id });
    else {
        level.last_jass_object_id = id > JASS_OBJECT_ID_FIRST ? id - 1 : 0;
        ARRAY_COUNT(numbers.owners) = MIN(ARRAY_COUNT(numbers.owners), id - JASS_OBJECT_ID_FIRST);
    }
    numbers.newest = *script_id = 0;
}

void G_EndJassNumber(uint32_t id) { number_end(id, ENDING_OBJECTS); }
void G_EndJassEffectNumber(uint32_t id) { number_end(id, ENDING_EFFECTS); }

/* The same for a number that may have gone to another object since. */
static void number_end_value(jassNumber_t number) {
    if (number_owner(number)) G_EndJassNumber(number.id);
}

void G_LoseTriggerActions(trigger_t *trigger) {
    FOR_EACH_LIST(gTriggerAction_t const, action, trigger->actions) {
        numberOwner_t *const owner = number_owner(number_current(action->script_id));
        if (owner) owner->holders = 0; /* the last variable must not look for the freed action (number_lost) */
    }
    DELETE_LIST(gTriggerAction_t, trigger->actions, gi.MemFree);
    trigger->actions = NULL;
}

/* A sleeping thread that answers the object keeps its number longer. */
static void number_end_answered(handle_t object, uint32_t id, uint32_t line) {
    number_end(id, line);
    if (level.vm) jass_holdthreads(level.vm, object, number_current(id));
}

void G_EndJassUnitNumber(edict_t *unit) {
    FOR_LOOP(i, MAX_INVENTORY) {
        edict_t const *item = G_InventoryItem(unit, i);
        if (item && G_ItemState(item)->carrier == unit) G_EndJassNumber(item->script_id);
    }
    number_end_answered(unit, unit->script_id, ENDING_UNITS);
}

void G_JoinJassEvent(trigger_t const *trigger, event_t const *event) {
    if (!trigger || !event->script_id) return;
    list_add(numbers.events + (trigger - level.triggers), (numberEntry_t){ .number = number_current(event->script_id) });
}

void G_EndJassTriggerNumbers(trigger_t *trigger) {
    numberList_t *const events = numbers.events + (trigger - level.triggers);
    number_end_answered(trigger, trigger->script_id, ENDING_OBJECTS);
    FOR_EACH_ARRAY(numberEntry_t const, event, events->items) number_end_value(event->number);
    list_free(events);
    FOR_EACH_LIST(gTriggerCondition_t const, condition, trigger->conditions) G_EndJassNumber(condition->script_id);
}

/* The object still lives and nothing names it by this number any more, which 1.29.2 gives to the next one all the same:
 * a global that its own initializer set takes its count away without having given one (jass_finishassign). A trigger or
 * a player gets a new number when the script sees it again. A timer never expires and nobody enters a region after
 * that (handle-reuse-globals.j "expired" and "entered"). */
static void number_lost(uint32_t id, handle_t value, cstring_t type) {
    uint32_t *const slot = value && type ? G_JassNumberSlot(value, type) : NULL;
    if (!slot || *slot != id) return;
    *slot = 0;
    if (!strcmp(type, "timer")) G_TimerDestroy(value);
    else if (!strcmp(type, "region")) G_RemoveRegion(value);
}

static void number_hold(jassNumber_t number) {
    number_settle();
    numberOwner_t *const owner = number_owner(number);
    if (owner) owner->holders++;
}

static void number_let_go(jassNumber_t number, handle_t value, cstring_t type) {
    number_settle();
    numberOwner_t const *const owner = number_drop(number);
    if (owner && !owner->ended) number_lost(number.id, value, type);
}

jassNumbers_t const jass_numbers = {
    .Of = G_JassHostObjectId,
    .Slot = G_JassNumberSlot,
    .New = G_NewJassOwnedId,
    .Valid = G_JassObjectIdValid,
    .Life = number_life,
    .Hold = number_hold,
    .Drop = number_let_go,
    .End = number_end_value,
};

void G_ClearJassNumbers(void) {
    SAFE_DELETE(numbers.owners, gi.MemFree);
    list_free(&numbers.free);
    FOR_LOOP(i, ENDING_COUNT) list_free(numbers.ending + i);
    FOR_LOOP(i, MAX_TRIGGERS) list_free(numbers.events + i);
    memset(&numbers, 0, sizeof(numbers));
}

/* One field order for both directions. */
#define NUMBER_FIELD(value) do { \
    if (!stream->transfer(stream->context, &(value), sizeof(value))) return false; \
} while (0)
#define NUMBER_ITEMS(list, count) do { \
    if ((count) && !stream->transfer(stream->context, list, (count) * sizeof(*(list)))) return false; \
} while (0)

static bool snapshot_list(jassSnapshot_t *stream, bool reading, numberList_t *list) {
    uint32_t count = ARRAY_COUNT(list->items) - list->first;
    NUMBER_FIELD(count);
    if (!count) return true;
    if (count > BZ_JASS_NUMBERS_MAX) return false;
    if (reading) {
        list->items = gi.MemAlloc((long)(count * sizeof(*list->items)));
        ARRAY_COUNT(list->items) = list->capacity = count;
    }
    NUMBER_ITEMS(list->items + list->first, count);
    for (uint32_t i = list->first; i < ARRAY_COUNT(list->items); i++)
        if (!G_JassObjectIdValid(list->items[i].number.id)) return false;
    return true;
}

/* Written and read after everything that names a number, and read over cleared counts: values that a load makes or lets
 * go count nothing then, and what is saved here includes them. */
bool G_JassNumberSnapshot(jassSnapshot_t *stream, bool reading) {
    uint32_t count = ARRAY_COUNT(numbers.owners);
    NUMBER_FIELD(count);
    if (count > BZ_JASS_NUMBERS_MAX || (count && !G_JassObjectIdValid(JASS_OBJECT_ID_FIRST + count - 1))) return false;
    if (reading) {
        G_ClearJassNumbers();
        if (count) numbers.owners = gi.MemAlloc((long)(count * sizeof(*numbers.owners)));
        ARRAY_COUNT(numbers.owners) = numbers.capacity = count;
    }
    NUMBER_ITEMS(numbers.owners, count);
    if (!snapshot_list(stream, reading, &numbers.free)) return false;
    FOR_LOOP(i, ENDING_COUNT) if (!snapshot_list(stream, reading, numbers.ending + i)) return false;
    FOR_LOOP(i, level.num_triggers) if (!snapshot_list(stream, reading, numbers.events + i)) return false;
    /* A free number with an owner would name two objects. */
    FOR_EACH_ARRAY(numberEntry_t const, entry, numbers.free.items)
        if (number_owner(number_current(entry->number.id))) return false;
    return true;
}
