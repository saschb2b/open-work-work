#define IS_UNIT(ent) (ent->svflags & SVF_MONSTER)

bool group_add_entity(ggroup_t *group, edict_t *ent) {
    if (!G_JassGroupValid(group) || !ent) return false;
    FOR_LOOP(i, group->num_units) if (group->units[i] == ent) return false;
    if (!G_EnsureJassGroupMembers(group, group->num_units + 1)) return false;
    group->units[group->num_units++] = ent;
    return true;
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
    group = G_AllocJassGroup();
    if (!group) {
        if (debug) G_DumpJassGroupDebug(creator, chain, trigger_ordinal);
        jass_rterror(j, "CreateGroup: group allocation failed");
        return 0;
    }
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
/* Enumeration filters run with each candidate bound as GetFilterUnit(). Apply
 * counted limits after the filter accepts a unit, and restore context so nested
 * group callbacks do not leak their candidate.
 * GroupEnumUnitsOfType(Counted): units of the type a UnitUI name names ("marketplace" in Blizzard.j's stock
 * updates), whoever owns them; limit caps the units the filter accepts. A name no unit has adds nothing. */
static uint32_t group_enum_units_of_type(jass_t *j, int32_t limit) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    uint32_t const type = G_UnitIdByName(jass_checkstring(j, 2));
    jassFunc_t const *filter = jass_checkhandle(j, 3, "boolexpr");
    if (!G_JassGroupValid(whichGroup) || !type) return 0;
    for (uint32_t i = 0; i < globals.num_edicts && limit > 0; i++) {
        edict_t *ent = &globals.edicts[i];
        if (IS_UNIT(ent) && !G_IsDeferredFree(ent) && ent->class_id == type && jass_evaluateboolexpr(j, filter, ent))
            group_add_entity(whichGroup, ent), limit--;
    }
    return 0;
}
uint32_t GroupEnumUnitsOfType(jass_t *j) { return group_enum_units_of_type(j, INT32_MAX); }
uint32_t GroupEnumUnitsOfPlayer(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    player_t *whichPlayer = jass_checkhandle(j, 2, "player");
    jassFunc_t const *filter = jass_checkhandle(j, 3, "boolexpr");
    if (!G_JassGroupValid(whichGroup) || !whichPlayer) {
        return 0;
    }
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = &globals.edicts[i];
        if (IS_UNIT(ent) && !G_IsDeferredFree(ent) && ent->s.player == PLAYER_NUM(whichPlayer) &&
            jass_evaluateboolexpr(j, filter, ent)) {
            group_add_entity(whichGroup, ent);
        }
    }
    return 0;
}
uint32_t GroupEnumUnitsOfTypeCounted(jass_t *j) { return group_enum_units_of_type(j, jass_checkinteger(j, 4)); }
uint32_t GroupEnumUnitsInRect(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    box2_t *r = jass_checkhandle(j, 2, "rect");
    /* boolexpr filter (e.g. GetUnitsInRectOfPlayer's owner==player test):
     * evaluated per candidate with the unit bound so GetFilterUnit() resolves.
     * NULL passes (no filter). */
    jassFunc_t const *filter = jass_checkhandle(j, 3, "boolexpr");
    if (!G_JassGroupValid(whichGroup) || !r) {
        return 0;
    }
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = &globals.edicts[i];
        if (IS_UNIT(ent) && !G_IsDeferredFree(ent) && Box2_containsPoint(r, &ent->s.origin2) &&
            jass_evaluateboolexpr(j, filter, ent)) {
            group_add_entity(whichGroup, ent);
        }
    }
    return 0;
}

uint32_t GroupEnumUnitsInRectCounted(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    box2_t const *r = jass_checkhandle(j, 2, "rect");
    jassFunc_t const *filter = jass_checkhandle(j, 3, "boolexpr");
    int32_t countLimit = jass_checkinteger(j, 4);
    if (!G_JassGroupValid(whichGroup) || !r) {
        return 0;
    }
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = &globals.edicts[i];
        if (countLimit > 0 && IS_UNIT(ent) && !G_IsDeferredFree(ent) && Box2_containsPoint(r, &ent->s.origin2) &&
            jass_evaluateboolexpr(j, filter, ent)) {
            group_add_entity(whichGroup, ent);
            countLimit--;
        }
    }
    return 0;
}
uint32_t GroupEnumUnitsInRange(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    float x = jass_checknumber(j, 2);
    float y = jass_checknumber(j, 3);
    float radius = jass_checknumber(j, 4);
    jassFunc_t const *filter = jass_checkhandle(j, 5, "boolexpr");
    if (!G_JassGroupValid(whichGroup)) {
        return 0;
    }
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = &globals.edicts[i];
        if (IS_UNIT(ent) && !G_IsDeferredFree(ent) &&
            Vector2_distance(&ent->s.origin2, &MAKE(vec2_t, x, y)) <= radius &&
            jass_evaluateboolexpr(j, filter, ent)) {
            group_add_entity(whichGroup, ent);
        }
    }
    return 0;
}
uint32_t GroupEnumUnitsInRangeOfLoc(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    vec2_t const *whichLocation = jass_checkhandle(j, 2, "location");
    float radius = jass_checknumber(j, 3);
    jassFunc_t const *filter = jass_checkhandle(j, 4, "boolexpr");
    if (!G_JassGroupValid(whichGroup) || !whichLocation) {
        return 0;
    }
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = &globals.edicts[i];
        if (IS_UNIT(ent) && !G_IsDeferredFree(ent) && Vector2_distance(&ent->s.origin2, whichLocation) <= radius &&
            jass_evaluateboolexpr(j, filter, ent)) {
            group_add_entity(whichGroup, ent);
        }
    }
    return 0;
}
uint32_t GroupEnumUnitsInRangeCounted(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    float x = jass_checknumber(j, 2);
    float y = jass_checknumber(j, 3);
    float radius = jass_checknumber(j, 4);
    jassFunc_t const *filter = jass_checkhandle(j, 5, "boolexpr");
    int32_t countLimit = jass_checkinteger(j, 6);
    if (!G_JassGroupValid(whichGroup)) {
        return 0;
    }
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = &globals.edicts[i];
        if (countLimit > 0 && IS_UNIT(ent) && !G_IsDeferredFree(ent) &&
            Vector2_distance(&ent->s.origin2, &MAKE(vec2_t, x, y)) <= radius &&
            jass_evaluateboolexpr(j, filter, ent)) {
            group_add_entity(whichGroup, ent);
            countLimit--;
        }
    }
    return 0;
}
uint32_t GroupEnumUnitsInRangeOfLocCounted(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    vec2_t const *whichLocation = jass_checkhandle(j, 2, "location");
    float radius = jass_checknumber(j, 3);
    jassFunc_t const *filter = jass_checkhandle(j, 4, "boolexpr");
    int32_t countLimit = jass_checkinteger(j, 5);
    if (!G_JassGroupValid(whichGroup) || !whichLocation) {
        return 0;
    }
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = &globals.edicts[i];
        if (countLimit > 0 && IS_UNIT(ent) && !G_IsDeferredFree(ent) &&
            Vector2_distance(&ent->s.origin2, whichLocation) <= radius &&
            jass_evaluateboolexpr(j, filter, ent)) {
            group_add_entity(whichGroup, ent);
            countLimit--;
        }
    }
    return 0;
}
uint32_t GroupEnumUnitsSelected(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    player_t *whichPlayer = jass_checkhandle(j, 2, "player");
    jassFunc_t const *filter = jass_checkhandle(j, 3, "boolexpr");
    if (!G_JassGroupValid(whichGroup) || !whichPlayer) return 0;
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = &globals.edicts[i];
        if (IS_UNIT(ent) && !G_IsDeferredFree(ent) && ent->selected & (1 << PLAYER_NUM(whichPlayer)) &&
            jass_evaluateboolexpr(j, filter, ent))
            group_add_entity(whichGroup, ent);
    }
    return 0;
}
/* Each group order issues one order id to every unit and returns whether any accepted it. The string natives
 * resolve their string as the unit natives do (G_StringOrderId: the order table, then a UnitUI name), so a group
 * of barracks trains with "footman" and the ById natives run the same per-unit order. */
static bool group_immediate_order(ggroup_t const *whichGroup, uint32_t order) {
    bool any = false;
    FOR_LOOP(i, G_JassGroupValid(whichGroup) ? whichGroup->num_units : 0)
        any |= G_IssueImmediateOrderById(whichGroup->units[i], order);
    return any;
}
static bool group_point_order(ggroup_t const *whichGroup, uint32_t order, vec2_t const *dest) {
    bool any = false;
    if (!G_JassGroupValid(whichGroup) || !dest) return false;
    CM_BeginPathingBatch();
    FOR_LOOP(i, whichGroup->num_units)
        any |= G_IssuePointOrderById(whichGroup->units[i], order, dest);
    CM_EndPathingBatch();
    return any;
}
static bool group_target_order(ggroup_t const *whichGroup, uint32_t order, edict_t *target) {
    bool any = false;
    FOR_LOOP(i, G_JassGroupValid(whichGroup) ? whichGroup->num_units : 0)
        any |= G_IssueTargetOrderById(whichGroup->units[i], order, target);
    return any;
}
uint32_t GroupImmediateOrder(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    return jass_pushboolean(j, group_immediate_order(whichGroup, G_StringOrderId(jass_checkstring(j, 2))));
}
uint32_t GroupImmediateOrderById(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    return jass_pushboolean(j, group_immediate_order(whichGroup, (uint32_t)jass_checkinteger(j, 2)));
}
uint32_t GroupPointOrder(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    uint32_t const order = G_StringOrderId(jass_checkstring(j, 2));
    vec2_t const dest = { jass_checknumber(j, 3), jass_checknumber(j, 4) };
    return jass_pushboolean(j, group_point_order(whichGroup, order, &dest));
}
uint32_t GroupPointOrderLoc(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    uint32_t const order = G_StringOrderId(jass_checkstring(j, 2));
    return jass_pushboolean(j, group_point_order(whichGroup, order, jass_checkhandle(j, 3, "location")));
}
uint32_t GroupPointOrderById(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    uint32_t const order = (uint32_t)jass_checkinteger(j, 2);
    vec2_t const dest = { jass_checknumber(j, 3), jass_checknumber(j, 4) };
    return jass_pushboolean(j, group_point_order(whichGroup, order, &dest));
}
uint32_t GroupPointOrderByIdLoc(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    uint32_t const order = (uint32_t)jass_checkinteger(j, 2);
    return jass_pushboolean(j, group_point_order(whichGroup, order, jass_checkhandle(j, 3, "location")));
}
uint32_t GroupTargetOrder(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    uint32_t const order = G_StringOrderId(jass_checkstring(j, 2));
    return jass_pushboolean(j, group_target_order(whichGroup, order, jass_checkhandle(j, 3, "widget")));
}
uint32_t GroupTargetOrderById(jass_t *j) {
    ggroup_t *whichGroup = jass_checkhandle(j, 1, "group");
    uint32_t const order = (uint32_t)jass_checkinteger(j, 2);
    return jass_pushboolean(j, group_target_order(whichGroup, order, jass_checkhandle(j, 3, "widget")));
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
    struct { edict_t *unit; uint32_t spawn; } *units;
    uint32_t count = whichGroup->num_units;
    if ((size_t)count > (size_t)-1 / sizeof(*units)) return 0;
    units = count ? gi.MemAlloc((size_t)count * sizeof(*units)) : NULL;
    if (count && !units) return 0;
    /* RemoveUnit compacts every group immediately; walking that array skipped Elves01's trackers. */
    FOR_LOOP(i, count) {
        units[i].unit = whichGroup->units[i];
        units[i].spawn = units[i].unit->spawn_time;
    }
    FOR_LOOP(i, count) {
        edict_t *unit = units[i].unit;
        if (!unit->inuse || unit->spawn_time != units[i].spawn || G_IsDeferredFree(unit)) continue;
        currentunit = unit;
        currentenumunit = unit;
        jass_pushfunction(j, callback);
        jass_call(j, 0);
    }
    currentunit = previous;
    currentenumunit = previous_enum;
    if (units) gi.MemFree(units);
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
