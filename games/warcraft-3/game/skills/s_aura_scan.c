/*
 * s_aura_scan.c - which edicts the aura provider scan (regen_aura_cache_update in s_hero_passives.c) visits (#2166).
 *
 * The scan runs on the first aura query of a frame and again after every S_AuraProviderOwnershipChanged in it. Each
 * unit spawned calls that through G_BindEntityData, and a DotA creep wave spawns tens of units in one tick, each
 * queried at once, so a full walk per spawn over several thousand destructables was about a quarter of a wave tick.
 *
 * Only an edict with unit ability metadata, unit state or an aura art rawcode (the scan's visit says which) adds
 * anything to the scan. An edict becomes one only in G_InitEdict, G_BindEntityData or G_InitUnitState, which report
 * it here (S_AuraScanTouch), or by an aura art rawcode written on an effect those made. So a scan visits the last
 * scan's candidates and the edicts touched since, in edict order, and builds what a full walk would: the same
 * providers with fresh active flags and the same effect bindings, first in edict order.
 *
 * A full walk still runs after a reset (a new map, G_PoolsReset on a load, the ability data reloaded), when more
 * edicts were touched than fit, and when level.edict_serial moved by other than the spawns reported: it rebuilds the
 * list. With every listed scan of the whole wc3-engine suite checked against a full walk, none differed.
 */
#include "s_skills.h"

#define AURA_SCAN_TOUCHED_MAX 1024 // edicts; touched between two scans; a creep wave spawns tens, more walk them all

static uint16_t scan_lists[2][MAX_ENTITIES]; /* candidates of the last scan, ascending, and the next scan's */
static uint32_t scan_count, scan_cur;
static uint16_t scan_touched[AURA_SCAN_TOUCHED_MAX];
static uint32_t scan_touch_count, scan_spawns, scan_serial;
static bool scan_valid;
#ifdef BZ_TESTS
static uint32_t test_scan_visits;
uint32_t S_TestAuraScanVisits(void) { return test_scan_visits; }
#endif

/* G_InitEdict (spawned), G_BindEntityData and G_InitUnitState: the edict may now be a candidate. */
void S_AuraScanTouch(edict_t const *ent, bool spawned) {
    scan_spawns += spawned;
    if (scan_touch_count < AURA_SCAN_TOUCHED_MAX) scan_touched[scan_touch_count] = (uint16_t)ent->s.number;
    scan_touch_count++;
}

void S_AuraScanReset(void) { scan_valid = false; scan_count = scan_touch_count = scan_spawns = 0; }

static int aura_scan_order(void const *a, void const *b) { return (int)*(uint16_t const *)a - (int)*(uint16_t const *)b; }

/* One in-use edict below the edict count: visit it and keep it for the next scan when it is a candidate. */
static void aura_scan_one(uint32_t e, uint16_t *next, uint32_t *n, bool (*visit)(edict_t *)) {
    edict_t *ent = g_edicts + e;
    if (e >= (uint32_t)globals.num_edicts || !ent->inuse) return;
#ifdef BZ_TESTS
    test_scan_visits++;
#endif
    if (visit(ent)) next[(*n)++] = (uint16_t)e;
}

/* Calls visit on every in-use edict that may be a candidate, in edict order: with listed (the ability data has not
 * changed since the last scan) only the last scan's candidates and the edicts touched since, otherwise every edict.
 * visit returns whether its edict is a candidate. Returns whether the scan was listed. */
bool S_AuraScanWalk(bool listed, bool (*visit)(edict_t *)) {
    uint16_t const *old = scan_lists[scan_cur];
    uint16_t *next = scan_lists[scan_cur ^ 1];
    uint32_t n = 0, i = 0, j = 0;
    listed = listed && scan_valid && scan_touch_count <= AURA_SCAN_TOUCHED_MAX &&
        level.edict_serial == scan_serial + scan_spawns;
    if (listed) {
        qsort(scan_touched, scan_touch_count, sizeof(*scan_touched), aura_scan_order);
        while (i < scan_count || j < scan_touch_count) {
            uint32_t const e = j >= scan_touch_count || (i < scan_count && old[i] <= scan_touched[j]) ? old[i] : scan_touched[j];
            while (i < scan_count && old[i] == e) i++;
            while (j < scan_touch_count && scan_touched[j] == e) j++;
            aura_scan_one(e, next, &n, visit);
        }
    } else {
        FOR_LOOP(e, globals.num_edicts) aura_scan_one(e, next, &n, visit);
    }
    scan_cur ^= 1, scan_count = n, scan_touch_count = scan_spawns = 0;
    scan_serial = level.edict_serial, scan_valid = true;
    return listed;
}
