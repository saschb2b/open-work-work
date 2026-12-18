#include "script/handle_ids.h"
#include "script/effect_handle.h"
#include "script/handle_serial.h"
#include "jass/jass.h"
#include "world/g_destructable.h"

static bool slot_contains(void const *value, void const *base, size_t size, uint32_t count) {
    uintptr_t const addr = (uintptr_t)value, start = (uintptr_t)base;
    return addr >= start && addr - start < size * count && (addr - start) % size == 0;
}

bool G_JassObjectIdValid(uint32_t id) {
    return id >= JASS_OBJECT_ID_FIRST && id <= level.last_jass_object_id && id < REGION_HANDLE_ID_BASE;
}

uint32_t G_UpcomingJassObjectId(jass_t *j) {
    if (level.last_jass_object_id >= REGION_HANDLE_ID_BASE - 1) {
        if (j) jass_rterror(j, "JASS object id range exhausted");
        return 0;
    }
    return level.last_jass_object_id ? level.last_jass_object_id + 1 : JASS_OBJECT_ID_FIRST;
}

uint32_t G_AllocJassObjectId(jass_t *j) {
    uint32_t const next = G_UpcomingJassObjectId(j);
    if (next) level.last_jass_object_id = next;
    return next;
}

/* 1.29.2 makes a map's placements between config and main, in file order. The trees outside the playable area are no
 * script objects and take no number. Ours numbered all of them before config, so every later handle was off.
 * The map reader puts each placement in front of the last one, so the file's first is the last one spawned. */
void G_NumberPlacedObjects(void) {
    for (uint32_t i = globals.num_edicts; i-- > 0;) {
        edict_t *ent = &globals.edicts[i];
        if (ent->script_id != JASS_OBJECT_ID_PLACED) continue;
        bool const object = ent->inuse && (G_IsDestructable(ent) ? !G_IsBoundaryDestructable(ent) :
                                           (ent->s.flags & EF_UNIT) || G_IsItem(ent));
        ent->script_id = object ? G_AllocJassObjectId(NULL) : 0;
    }
}

/* For an object the engine made that no script has seen: it is numbered when a native first returns it. */
void G_ReturnNewestJassObjectId(uint32_t *script_id) {
    if (!*script_id || *script_id != level.last_jass_object_id) return;
    level.last_jass_object_id = *script_id > JASS_OBJECT_ID_FIRST ? *script_id - 1 : 0;
    *script_id = 0;
}

/* 1.29.2 numbers a player when the script first uses it, in one sequence with every other handle. */
static uint32_t G_JassPlayerId(handle_t value) {
    uint32_t const number = slot_contains(value, &game.clients[0].ps, sizeof(*game.clients), MAX_CLIENTS) ?
        (uint32_t)(((uintptr_t)value - (uintptr_t)&game.clients[0].ps) / sizeof(*game.clients)) : MAX_CLIENTS;
    if (number >= (uint32_t)game.max_clients || number >= MAX_CLIENTS) return 0;
    if (!level.player_script_ids[number]) level.player_script_ids[number] = G_AllocJassObjectId(NULL);
    return level.player_script_ids[number];
}

uint32_t G_NewJassOwnedId(jass_t *j, cstring_t type) {
    static cstring_t const owned[] = {
        "location", "rect", "force", "sound", "camerasetup", "gamecache", "itempool", "unitpool", "trackable",
        "defeatcondition", "boolexpr", "conditionfunc", "filterfunc"
    };
    if (!type) return 0;
    FOR_LOOP(i, sizeof(owned) / sizeof(*owned))
        if (!strcmp(type, owned[i])) return G_AllocJassObjectId(j);
    return 0;
}

/* Retail numbers tags down from 99 instead of hashing their addresses. Keep this public pool
 * out of the return-bug table, where zero loses the last tag and small keys can alias entities. */
int32_t G_JassTextTagId(texttag_t const *tag) {
    if (!slot_contains(tag, level.texttags, sizeof(*tag), MAX_TEXTTAGS)) return 0;
    return MAX_TEXTTAGS - 1 - (int32_t)(tag - level.texttags);
}

/* The last tag is usable even though its public ID compares equal to null (#1917). */
bool G_JassIsZeroHandle(handle_t value) { return value == &level.texttags[MAX_TEXTTAGS - 1]; }

static gtimer_t const *timer_handle(handle_t value, cstring_t type) {
    return type && !strcmp(type, "timer") &&
        slot_contains(value, level.timers, sizeof(gtimer_t), level.num_timers) ? value : NULL;
}

static trigger_t const *trigger_handle(handle_t value, cstring_t type) {
    return type && !strcmp(type, "trigger") &&
        slot_contains(value, level.triggers, sizeof(trigger_t), level.num_triggers) ? value : NULL;
}

uint32_t G_JassHostObjectId(handle_t value, cstring_t type) {
    if (!value) return 0;
    if (G_HandleIsEdict(value, NULL)) {
        edict_t *ent = value;
        if (!ent->script_id && ent->inuse && (ent->s.flags & EF_UNIT)) ent->script_id = G_AllocJassObjectId(NULL);
        return ent->script_id;
    }
    if (G_EffectHandleIndex(value, NULL)) return ((scriptEffect_t const *)value)->script_id;
    if (G_HashtableIndex(value, NULL)) return ((hashtable_t const *)value)->script_id;
    if (!type) return 0;
    if (!strcmp(type, "player")) return G_JassPlayerId(value);
    gtimer_t const *timer = timer_handle(value, type);
    if (timer) return timer->script_id;
    trigger_t const *trigger = trigger_handle(value, type);
    if (trigger) return trigger->script_id;
    if (!strcmp(type, "group") && G_JassGroupIndex(value, NULL)) return ((ggroup_t const *)value)->script_id;
    if (!strcmp(type, "region")) { region_t const *r = G_RegionFromHandle(value); return r ? r->script_id : 0; }
    if (!strcmp(type, "event")) { event_t const *e = G_EventFromHandle(value); return e ? e->script_id : 0; }
    if (!strcmp(type, "dialog")) { jassDialog_t const *d = G_JassDialog(value); return d ? d->script_id : 0; }
    if (!strcmp(type, "button")) { jassDialogButton_t const *b = G_JassDialogButton(value); return b ? b->script_id : 0; }
    if (!strcmp(type, "multiboard") && slot_contains(value, level.multiboards, sizeof(multiboard_t), MAX_MULTIBOARDS))
        return ((multiboard_t const *)value)->script_id;
    if (!strcmp(type, "multiboarditem") &&
        slot_contains(value, level.multiboard_items, sizeof(multiboardItem_t), MAX_MULTIBOARD_ITEMS))
        return ((multiboardItem_t const *)value)->script_id;
    if (!strcmp(type, "leaderboard") && G_LeaderboardIndex(value) >= 0) return ((leaderboard_t const *)value)->script_id;
    if (!strcmp(type, "quest") && slot_contains(value, level.quests, sizeof(quest_t), MAX_QUESTS))
        return ((quest_t const *)value)->script_id;
    if (!strcmp(type, "questitem") && G_QuestItemValid(value)) return ((questItem_t const *)value)->script_id;
    if (!strcmp(type, "timerdialog") && slot_contains(value, level.timer_dialogs, sizeof(timerdialog_t), MAX_TIMERDIALOGS))
        return ((timerdialog_t const *)value)->script_id;
    if (!strcmp(type, "fogmodifier")) return G_FogModifierScriptId(value);
    if (!strcmp(type, "triggercondition")) return ((gTriggerCondition_t const *)value)->script_id;
    if (!strcmp(type, "triggeraction")) return ((gTriggerAction_t const *)value)->script_id;
    return 0;
}

uint32_t G_JassTimerTriggerSerial(handle_t value, cstring_t type) {
    gtimer_t const *timer = timer_handle(value, type);
    trigger_t const *trigger = trigger_handle(value, type);
    if (timer && timer->lifetime_serial) return timer->destroyed ? ~timer->lifetime_serial : timer->lifetime_serial;
    if (trigger && trigger->lifetime_serial)
        return trigger->destroyed ? ~trigger->lifetime_serial : trigger->lifetime_serial;
    return 0;
}

/* Preserve the legacy hash outside the null and public ID bands. The old return-bug table accepts signed keys. */
uint32_t G_JassFallbackId(uint32_t hash) {
    if (!hash || (hash >= HASHTABLE_HANDLE_ID_BASE && hash < REGION_HANDLE_ID_BASE)) return hash | 0x80000000u;
    return hash;
}

int32_t G_JassHandleId(handle_t value) {
    uint32_t id, slot, generation;
    if (!value) return 0;
    if (G_HandleIsEdict(value, &id)) {
        uint32_t const sid = ((edict_t const *)value)->script_id;
        return sid ? (int32_t)sid : (int32_t)id;
    }
    if (G_EffectHandleIndex(value, &id)) {
        uint32_t const sid = ((scriptEffect_t const *)value)->script_id;
        return sid ? (int32_t)sid : (int32_t)(MAX_ENTITIES + id);
    }
    if (G_HashtableIndex(value, &id)) {
        uint32_t const sid = ((hashtable_t const *)value)->script_id;
        if (sid) return (int32_t)sid;
    }
    if ((id = G_JassPlayerId(value))) return (int32_t)id;
    if (G_RegionHandleParts(value, &slot, &generation)) {
        region_t const *r = G_RegionFromHandle(value);
        if (r && r->script_id) return (int32_t)r->script_id;
        return (int32_t)(REGION_HANDLE_ID_BASE | (generation << (REGION_TOKEN_SLOT_BITS - 2)) | slot);
    }
    event_t const *ev = G_EventFromHandle(value);
    if (ev && ev->script_id) return (int32_t)ev->script_id;
    if (G_EventHandleParts(value, &slot, &generation))
        return (int32_t)(REGION_EVENT_HANDLE_ID_BASE | (generation << (EVENT_TOKEN_SLOT_BITS - 2)) | slot);
    if (slot_contains(value, level.lightning_effects, sizeof(gLightning_t), MAX_LIGHTNING_EFFECTS))
        return (int32_t)((gLightning_t const *)value)->state.handle;
    if (slot_contains(value, level.weather_effects, sizeof(gweather_t), MAX_WEATHER_EFFECTS))
        return (int32_t)((gweather_t const *)value)->handle_id;
    uintptr_t const ptr = (uintptr_t)value;
#if UINTPTR_MAX > UINT32_MAX
    id = (uint32_t)((ptr >> 3) ^ (ptr >> 32));
#else
    id = (uint32_t)(ptr >> 3);
#endif
    return (int32_t)G_JassFallbackId(HASHTABLE_HANDLE_ID_BASE + 0x1000u + id);
}
