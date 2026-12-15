#include <limits.h>
#include "units/script_order.h"
#include "script/group_members.h"

#define IS_UNIT(ent) (ent->svflags & SVF_MONSTER)
#define GROUP_ORDER_MAX 12u // units; 1.29.2's point and target group orders reach only the group's first 12 in its own order, a selection's worth; immediate orders reach every unit (#751)

/* The query of one GroupEnumUnits* native (owner: this file; consumers: group_enum and group_enum_matches). Retail
 * 1.29.2 runs the ten natives through four enumerators, range 0x00502460, rect 0x005024D0, owner 0x00502540 and
 * type 0x00502580, and GroupEnumUnitsSelected through its own walk of the player's selection; kind names which. */
typedef enum { GROUPENUM_RANGE, GROUPENUM_RECT, GROUPENUM_PLAYER, GROUPENUM_TYPE, GROUPENUM_SELECTED } groupEnumKind_t;

/* kind selects the fields that apply. limit is a Counted native's countLimit read as retail compares it, unsigned
 * against the adds that failed (so -1 never stops anything); 0, and every native without a limit, means none. */
typedef struct {
    groupEnumKind_t kind;
    vec2_t center;           /* GROUPENUM_RANGE: world units */
    float radius;            /* GROUPENUM_RANGE: world units, inclusive */
    box2_t const *rect;      /* GROUPENUM_RECT: the JASS rect, borrowed for the call */
    uint32_t player;         /* GROUPENUM_PLAYER, GROUPENUM_SELECTED: player number */
    uint32_t type;           /* GROUPENUM_TYPE: unit id */
    uint32_t limit;
} groupEnum_t;

static bool group_insert_entity(ggroup_t *group, edict_t *ent, bool by_edict) {
    if (!G_JassGroupValid(group) || !ent || group->num_units == UINT32_MAX) return false;
    uint32_t at = group->num_units;
    FOR_LOOP(i, group->num_units) {
        edict_t const *member = group->units[i];
        if (member == ent) return false;
        if (by_edict && at == group->num_units && member && ent->s.number < member->s.number) at = i;
    }
    if (!G_EnsureJassGroupMembers(group, group->num_units + 1)) return false;
    if (at < group->num_units)
        memmove(group->units + at + 1, group->units + at, (group->num_units - at) * sizeof(*group->units));
    group->units[at] = ent;
    group->num_units++;
    return true;
}

bool group_add_entity(ggroup_t *group, edict_t *ent) {
    return group_insert_entity(group, ent, false);
}

uint32_t CreateGroup(jass_t *j) {
    char chain[256] = {0};
    cstring_t creator = NULL;
    int32_t trigger_ordinal = -1;
    ggroup_t *group;
    bool const debug = G_JassGroupDebugEnabled();

    if (debug) {
        jassContext_t const *context = jass_getcontext(j);
        creator = jass_currentfunctionname(j);
        jass_formatcallchain(j, chain, sizeof(chain));
        if (context && context->trigger && context->trigger >= level.triggers &&
            context->trigger < level.triggers + level.num_triggers) {
            trigger_ordinal = (int32_t)(context->trigger - level.triggers);
        }
    }
    uint32_t const script_id = G_UpcomingJassObjectId(j);
    group = G_AllocJassGroup();
    if (!group) {
        if (debug) G_DumpJassGroupDebug(creator, chain, trigger_ordinal);
        jass_rterror(j, "CreateGroup: group allocation failed");
        return 0;
    }
    group->script_id = level.last_jass_object_id = script_id;
    if (debug) G_SetJassGroupDebugContext(group, creator, chain, trigger_ordinal);
    return jass_pushlighthandle(j, group, "group");
}
uint32_t DestroyGroup(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    G_FreeJassGroup(whichGroup);
    return 0;
}
uint32_t GroupAddUnit(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    edict_t *whichUnit = jass_checkhandle(j, 2, "unit");
    return jass_pushboolean(j, group_add_entity(whichGroup, whichUnit));
}
uint32_t GroupRemoveUnit(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    edict_t *whichUnit = jass_checkhandle(j, 2, "unit");
    if (!G_JassGroupValid(whichGroup) || !whichUnit) {
        return 0;
    }
    FOR_LOOP(i, whichGroup->num_units) {
        if (whichGroup->units[i] == whichUnit) {
            for (uint32_t j = i; j < whichGroup->num_units - 1; j++) {
                whichGroup->units[j] = whichGroup->units[j + 1];
            }
            whichGroup->num_units--;
            return jass_pushboolean(j, true);
        }
    }
    return jass_pushboolean(j, false);
}
uint32_t GroupClear(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    if (G_JassGroupValid(whichGroup)) whichGroup->num_units = 0;
    return 0;
}
uint32_t BlzGroupAddGroupFast(jass_t *j) {
    ggroup_t *dst = jass_checkhandle(j, 1, "group");
    ggroup_t *src = jass_checkhandle(j, 2, "group");
    int32_t added = 0;
    if (!G_JassGroupValid(dst) || !G_JassGroupValid(src)) return jass_pushinteger(j, 0);
    FOR_LOOP(i, src->num_units) {
        if (group_add_entity(dst, src->units[i])) added++;
    }
    return jass_pushinteger(j, added);
}
uint32_t BlzGroupRemoveGroupFast(jass_t *j) {
    ggroup_t *dst = jass_checkhandle(j, 1, "group");
    ggroup_t *src = jass_checkhandle(j, 2, "group");
    int32_t removed = 0;
    if (!G_JassGroupValid(dst) || !G_JassGroupValid(src)) return jass_pushinteger(j, 0);
    FOR_LOOP(s, src->num_units) {
        edict_t *unit = src->units[s];
        if (!unit) continue;
        FOR_LOOP(i, dst->num_units) {
            if (dst->units[i] != unit) continue;
            for (uint32_t k = i; k + 1 < dst->num_units; k++) dst->units[k] = dst->units[k + 1];
            dst->num_units--;
            removed++;
            break;
        }
    }
    return jass_pushinteger(j, removed);
}
/* Area enumerators used to admit Locust dummies. Retail skips them alongside hidden units before the filter. */
static bool group_enum_area_unit(edict_t const *ent) {
    return !(ent->s.renderfx & RF_HIDDEN) && !G_ActorHasSkill(ent, "Aloc") && !G_IsDeferredFree(ent);
}

/* Owner and type queries still see a script-removed unit until frame retirement (#2436).
 * Area and selection queries continue to exclude all deferred frees. */
static bool group_enum_matches(groupEnum_t const *q, edict_t const *ent) {
    vec2_t const *pos = &ent->s.origin2;
    /* A queued trainee is only production progress. Owner and type queries exposed it to scripts
     * before TRAIN_FINISH, unlike an existing unit hidden with ShowUnit, which both must still list. */
    if (!IS_UNIT(ent) || G_UnitHasFlag(ent, UNIT_FLAG_TRAINING)) return false;
    switch (q->kind) {
        case GROUPENUM_RANGE:
            return Vector2_distance(pos, &q->center) <= q->radius && group_enum_area_unit(ent);
        case GROUPENUM_RECT:
            /* Box2_containsPoint admits the minimum edges. Retail requires a centre strictly inside all four. */
            return q->rect->min.x < pos->x && pos->x < q->rect->max.x &&
                   q->rect->min.y < pos->y && pos->y < q->rect->max.y && group_enum_area_unit(ent);
        case GROUPENUM_PLAYER: return ent->s.player == q->player && G_JassGroupCanVisitUnit(ent);
        case GROUPENUM_TYPE: return ent->class_id == q->type && G_JassGroupCanVisitUnit(ent);
        case GROUPENUM_SELECTED: return (ent->selected & G_PlayerSelectionMask(q->player)) && !G_IsDeferredFree(ent);
    }
    return false;
}

typedef struct {
    edict_t *unit;
    uint32_t serial;
} groupEnumCandidate_t;

static int group_enum_newest_first(void const *a, void const *b) {
    groupEnumCandidate_t const *left = a, *right = b;
    return (left->serial < right->serial) - (left->serial > right->serial);
}

/* Retail's type and player filters visit the starting set in reverse creation order (#2035). Edict indexes can
 * be reused, so order the visits by lifetime serial. Insert each accepted member immediately in the existing result
 * order. A filter may observe or edit the group before the next visit. */
static void group_enum_filter_by_creation(jass_t *j, ggroup_t *group, jassFunc_t const *filter,
                                          groupEnum_t const *q) {
    uint32_t const group_serial = group->serial;
    groupEnumCandidate_t *candidates = gi.MemAlloc((size_t)globals.num_edicts * sizeof(*candidates));
    uint32_t count = 0, failed = 0;
    if (!candidates) {
        jass_rterror(j, "GroupEnumUnits: candidate allocation failed");
        return;
    }
    FILTER_EDICTS(ent, group_enum_matches(q, ent))
        candidates[count++] = MAKE(groupEnumCandidate_t, .unit = ent, .serial = ent->serial);
    qsort(candidates, count, sizeof(*candidates), group_enum_newest_first);
    FOR_LOOP(i, count) {
        edict_t *ent = candidates[i].unit;
        if (ent->serial != candidates[i].serial || !group_enum_matches(q, ent))
            continue;
        bool const accepted = jass_evaluateboolexpr(j, filter, ent);
        if (!group->inuse || group->serial != group_serial) break;
        if (accepted && ent->inuse && ent->serial == candidates[i].serial)
            failed += !group_insert_entity(group, ent, true);
        if (q->limit && failed >= q->limit) break;
    }
    gi.MemFree(candidates);
}

/* Every GroupEnumUnits* native: the group (argument 1) ends up holding exactly the live units the query and the
 * boolexpr (argument filter_arg, evaluated with each candidate as GetFilterUnit()) accept. Retail 1.29.2 clears the
 * group first (setup 0x00503310); this used to append. Its per-unit callback 0x005028E0 counts a unit against a
 * Counted limit only when adding it fails (0x005029AC: test eax,eax; jne past the increment), and the add fails only
 * for a unit already in the group, i.e. one the filter added itself; the limit then ends the enumeration. This used
 * to cap the units the filter accepted, which 1.29.2 never does. */
static uint32_t group_enum(jass_t *j, int filter_arg, groupEnum_t const *q) {
    ggroup_t *group = jass_checkhandle(j, 1, "group");
    jassFunc_t const *filter = jass_checkhandle(j, filter_arg, "boolexpr");
    uint32_t failed = 0;
    if (!G_JassGroupValid(group)) return 0;
    group->num_units = 0;
    if (filter && (q->kind == GROUPENUM_PLAYER || q->kind == GROUPENUM_TYPE)) {
        group_enum_filter_by_creation(j, group, filter, q);
        return 0;
    }
    for (uint32_t i = 0; i < globals.num_edicts && !(q->limit && failed >= q->limit); i++) {
        edict_t *ent = &globals.edicts[i];
        if (group_enum_matches(q, ent) && jass_evaluateboolexpr(j, filter, ent))
            failed += !group_add_entity(group, ent);
    }
    return 0;
}
/* The (x, y) and location forms share one range query; a null location returns before the clear, as in retail. */
static uint32_t group_enum_in_range(jass_t *j, uint32_t limit) {
    groupEnum_t const q = { .kind = GROUPENUM_RANGE, .center = { jass_checknumber(j, 2), jass_checknumber(j, 3) },
        .radius = jass_checknumber(j, 4), .limit = limit };
    return group_enum(j, 5, &q);
}
static uint32_t group_enum_in_range_of_loc(jass_t *j, uint32_t limit) {
    vec2_t const *at = jass_checkhandle(j, 2, "location");
    if (!at) return 0;
    groupEnum_t const q = { .kind = GROUPENUM_RANGE, .center = *at, .radius = jass_checknumber(j, 3), .limit = limit };
    return group_enum(j, 4, &q);
}
static uint32_t group_enum_in_rect(jass_t *j, uint32_t limit) {
    box2_t const *r = jass_checkhandle(j, 2, "rect");
    return r ? group_enum(j, 3, &MAKE(groupEnum_t, .kind = GROUPENUM_RECT, .rect = r, .limit = limit)) : 0;
}
/* GroupEnumUnitsOfType(Counted): units of the type a UnitUI name names ("marketplace" in Blizzard.j's stock
 * updates), whoever owns them. Retail looks the name up before the setup, so one no unit has leaves the group. */
static uint32_t group_enum_of_type(jass_t *j, uint32_t limit) {
    uint32_t const type = G_UnitIdByName(jass_checkstring(j, 2));
    return type ? group_enum(j, 3, &MAKE(groupEnum_t, .kind = GROUPENUM_TYPE, .type = type, .limit = limit)) : 0;
}
uint32_t GroupEnumUnitsOfType(jass_t *j) { return group_enum_of_type(j, 0); }
uint32_t GroupEnumUnitsOfTypeCounted(jass_t *j) { return group_enum_of_type(j, (uint32_t)jass_checkinteger(j, 4)); }
uint32_t GroupEnumUnitsOfPlayer(jass_t *j) {
    player_t *who = jass_checkhandle(j, 2, "player");
    return who ? group_enum(j, 3, &MAKE(groupEnum_t, .kind = GROUPENUM_PLAYER, .player = PLAYER_NUM(who))) : 0;
}
uint32_t GroupEnumUnitsInRect(jass_t *j) { return group_enum_in_rect(j, 0); }
uint32_t GroupEnumUnitsInRectCounted(jass_t *j) { return group_enum_in_rect(j, (uint32_t)jass_checkinteger(j, 4)); }
uint32_t GroupEnumUnitsInRange(jass_t *j) { return group_enum_in_range(j, 0); }
uint32_t GroupEnumUnitsInRangeOfLoc(jass_t *j) { return group_enum_in_range_of_loc(j, 0); }
uint32_t GroupEnumUnitsInRangeCounted(jass_t *j) { return group_enum_in_range(j, (uint32_t)jass_checkinteger(j, 6)); }
uint32_t GroupEnumUnitsInRangeOfLocCounted(jass_t *j) {
    return group_enum_in_range_of_loc(j, (uint32_t)jass_checkinteger(j, 5));
}
/* Retail clears through GroupClear's own method once the player resolves, then walks that player's selection. */
uint32_t GroupEnumUnitsSelected(jass_t *j) {
    player_t *who = jass_checkhandle(j, 2, "player");
    return who ? group_enum(j, 3, &MAKE(groupEnum_t, .kind = GROUPENUM_SELECTED, .player = PLAYER_NUM(who))) : 0;
}
/* Each group order issues one order id to its units, point and target orders to the first GROUP_ORDER_MAX only, and
 * returns whether any accepted it. The string natives resolve their string as the unit natives do (G_StringOrderId:
 * the order table, then a UnitUI name), so a group of barracks trains with "footman" and the ById natives run the
 * same per-unit order. */
static bool group_immediate_order(ggroup_t const *whichGroup, uint32_t order) {
    bool any = false;
    FOR_LOOP(i, G_JassGroupValid(whichGroup) ? whichGroup->num_units : 0) {
        edict_t *unit = whichGroup->units[i];
        if (unit && !G_IsDeferredFree(unit)) any |= G_ScriptImmediateOrder(unit, order);
    }
    return any;
}
/* A group's move stands it in 1.29.2's grid round the point rather than giving every unit the point (#682). Like a
 * target order it reaches the first GROUP_ORDER_MAX units only: 1.29.2 left the other 12 of a group of 24 standing,
 * where every unit used to walk (#751). */
static bool group_point_order(ggroup_t const *whichGroup, uint32_t order, vec2_t const *dest) {
    edict_t *units[GROUP_ORDER_MAX];
    uint32_t count = 0;
    bool any;
    if (!G_JassGroupValid(whichGroup) || !dest) return false;
    FOR_LOOP(i, MIN(whichGroup->num_units, GROUP_ORDER_MAX)) {
        edict_t *unit = whichGroup->units[i];
        if (unit && !G_IsDeferredFree(unit)) units[count++] = unit;
    }
    CM_BeginPathingBatch();
    any = G_ScriptGroupPointOrder(units, count, order, dest);
    CM_EndPathingBatch();
    return any;
}
static bool group_target_order(ggroup_t const *whichGroup, uint32_t order, edict_t *target) {
    bool any = false;
    FOR_LOOP(i, G_JassGroupValid(whichGroup) ? MIN(whichGroup->num_units, GROUP_ORDER_MAX) : 0) {
        edict_t *unit = whichGroup->units[i];
        if (unit && !G_IsDeferredFree(unit)) any |= G_ScriptTargetOrder(unit, order, target);
    }
    return any;
}
uint32_t GroupImmediateOrder(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    return api_order_result(j, group_immediate_order(whichGroup, G_StringOrderId(jass_checkstring(j, 2))));
}
uint32_t GroupImmediateOrderById(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    return api_order_result(j, group_immediate_order(whichGroup, (uint32_t)jass_checkinteger(j, 2)));
}
uint32_t GroupPointOrder(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    uint32_t const order = G_StringOrderId(jass_checkstring(j, 2));
    vec2_t const dest = { jass_checknumber(j, 3), jass_checknumber(j, 4) };
    return api_order_result(j, group_point_order(whichGroup, order, &dest));
}
uint32_t GroupPointOrderLoc(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    uint32_t const order = G_StringOrderId(jass_checkstring(j, 2));
    return api_order_result(j, group_point_order(whichGroup, order, jass_checkhandle(j, 3, "location")));
}
uint32_t GroupPointOrderById(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    uint32_t const order = (uint32_t)jass_checkinteger(j, 2);
    vec2_t const dest = { jass_checknumber(j, 3), jass_checknumber(j, 4) };
    return api_order_result(j, group_point_order(whichGroup, order, &dest));
}
uint32_t GroupPointOrderByIdLoc(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    uint32_t const order = (uint32_t)jass_checkinteger(j, 2);
    return api_order_result(j, group_point_order(whichGroup, order, jass_checkhandle(j, 3, "location")));
}
uint32_t GroupTargetOrder(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    uint32_t const order = G_StringOrderId(jass_checkstring(j, 2));
    return api_order_result(j, group_target_order(whichGroup, order, jass_checkhandle(j, 3, "widget")));
}
uint32_t GroupTargetOrderById(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    uint32_t const order = (uint32_t)jass_checkinteger(j, 2);
    return api_order_result(j, group_target_order(whichGroup, order, jass_checkhandle(j, 3, "widget")));
}
/* Retail enumerates a retained snapshot, so callbacks may remove units or change the group. */
uint32_t ForGroup(jass_t *j) {
    extern edict_t *currentunit;
    extern edict_t *currentenumunit;
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    jassFunc_t const *callback = jass_checkcode(j, 2);
    if (!G_JassGroupValid(whichGroup) || !callback) {
        return 0;
    }
    edict_t *previous = currentunit;
    edict_t *previous_enum = currentenumunit;
    struct { edict_t *unit; uint32_t serial; } *units;
    uint32_t const max_count = MIN((uintmax_t)UINT32_MAX,
                                  MIN((uintmax_t)SIZE_MAX, (uintmax_t)LONG_MAX) / sizeof(*units));
    uint32_t count = 0, index = 0;
    FOR_LOOP(i, whichGroup->num_units) if (whichGroup->units[i]) count++;
    if (!count || count > max_count) return 0;
    units = gi.MemAlloc((long)((size_t)count * sizeof(*units)));
    if (!units) return 0;
    /* A callback may edit the group or retire a pending unit before the snapshot reaches it. Null slots cannot
     * produce callbacks, even when there are more expired positions than live units. */
    FOR_LOOP(i, whichGroup->num_units) {
        edict_t *unit = whichGroup->units[i];
        if (!unit) continue;
        units[index].unit = unit;
        units[index++].serial = unit->serial;
    }
    FOR_LOOP(i, count) {
        edict_t *unit = units[i].unit;
        if (unit->serial != units[i].serial || !G_JassGroupCanVisitUnit(unit)) continue;
        currentunit = unit;
        currentenumunit = unit;
        jass_pushfunction(j, callback);
        jass_call(j, 0);
    }
    currentunit = previous;
    currentenumunit = previous_enum;
    gi.MemFree(units);
    return 0;
}
uint32_t FirstOfGroup(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    if (G_JassGroupValid(whichGroup) && whichGroup->num_units > 0) {
        return jass_pushlighthandle(j, whichGroup->units[0], "unit");
    }
    return jass_pushnullhandle(j, "unit");
}
uint32_t BlzGroupGetSize(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    return jass_pushinteger(j, G_JassGroupValid(whichGroup) ? (int32_t)whichGroup->num_units : 0);
}
uint32_t BlzGroupUnitAt(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    int32_t index = jass_checkinteger(j, 2);
    if (!G_JassGroupValid(whichGroup) || index < 0 || (uint32_t)index >= whichGroup->num_units)
        return jass_pushnullhandle(j, "unit");
    return jass_pushlighthandle(j, whichGroup->units[index], "unit");
}
