#ifdef BZ_TESTS

/* Footmen Frenzy 9.0 AI gives every player a Barracks that trains nothing: war3map.w3u edits hbar (and its upgrades
 * h00B, h00G, h00O) with utra='', urev=1 and uabi='Adts,ACnr,ACav', so the Barracks lists no Rally ability (ARal)
 * and no unit to train. 1.29.2 still gives it a rally point, as it gives one to the Altar, because it revives Heroes.
 * The map's "Units Move to Rally Point" trigger reads that point: each unit entering the map is ordered to attack-move
 * to GetUnitRallyPoint of its owner's town hall, once the player has moved the rally off the building
 * (GetUnitRallyUnit(hall) != hall). The urev edit was dropped before 2026-12-08 (map-revive-buildings), so the
 * Barracks had no Rally: a right-click on the ground with it selected did nothing and the footmen stood still. */

#include "../g_local.h"
#include "../units/upgrade_progress.h"
#include "t_utils.h"
#include "shared/test.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

enum {
    FFR_BARRACKS = MAKEFOURCC('h','b','a','r'),
    FFR_FOOTMAN = MAKEFOURCC('h','f','o','o'),
    FFR_ATTACK = 851983, // OrderId("attack")
    FFR_RUN_MS = 2000, // ms; a few frames for the enter event and the first steps of the walk
};

#define FFR_RALLY_X 800.0f // world units; the right-click, east of the Barracks, inside the test world's +-1024
#define FFR_RALLY_Y 0.0f // world units; level with the Barracks, so a footman walking there heads east

static int32_t ffr_revive = 1; // urev, as World Editor stores a bool
static unitModification_t ffr_barracks_mods[] = {
    { .modID = MAKEFOURCC('u','t','r','a'), .type = mod_string, .data = "" },
    { .modID = MAKEFOURCC('u','r','e','v'), .type = mod_int, .data = &ffr_revive },
    { .modID = MAKEFOURCC('u','a','b','i'), .type = mod_string, .data = "Adts,ACnr,ACav" },
    { .modID = MAKEFOURCC('u','t','y','p'), .type = mod_string, .data = "mechanical,townhall" },
    { .modID = MAKEFOURCC('u','u','p','t'), .type = mod_string, .data = "hkee" },
};
static unitModification_t ffr_tier2_mods[] = {
    { .modID = MAKEFOURCC('u','t','r','a'), .type = mod_string, .data = "" },
    { .modID = MAKEFOURCC('u','r','e','v'), .type = mod_int, .data = &ffr_revive },
    { .modID = MAKEFOURCC('u','t','y','p'), .type = mod_string, .data = "mechanical,townhall" },
};
static unitData_t ffr_original[] = {
    { .originalUnitID = FFR_BARRACKS, .numbeOfModifications = 5, .modifications = ffr_barracks_mods },
    { .originalUnitID = MAKEFOURCC('h','k','e','e'), .numbeOfModifications = 3, .modifications = ffr_tier2_mods },
};
static mapInfo_t ffr_mapinfo = { .num_originalUnits = 2, .originalUnits = ffr_original };

/* The map's placement of the Barracks and its "Units Move to Rally Point" trigger, with the Blizzard.j wrappers
 * (TriggerRegisterEnterRectSimple, GetUnitsOfPlayerMatching, IssuePointOrderLocBJ...) spelled out in natives. */
static char const ffr_script[] =
    "globals\n"
    "    unit barracks = null\n"
    "    unit footman = null\n"
    "    unit entering = null\n"
    "endglobals\n"
    "function NotSummonedNorPeon takes nothing returns boolean\n"
    "    local unit u = GetTriggerUnit()\n"
    "    return not IsUnitType(u, UNIT_TYPE_SUMMONED) and not IsUnitType(u, UNIT_TYPE_PEON)\n"
    "endfunction\n"
    "function IsTownHall takes nothing returns boolean\n"
    "    return IsUnitType(GetFilterUnit(), UNIT_TYPE_TOWNHALL)\n"
    "endfunction\n"
    /* A point rally has no rally unit, so the map's second order names null and must leave the attack-move be. */
    "function SendToRally takes nothing returns nothing\n"
    "    if GetUnitRallyUnit(GetEnumUnit()) != GetEnumUnit() then\n"
    "        call IssuePointOrderLoc(entering, \"attack\", GetUnitRallyPoint(GetEnumUnit()))\n"
    "        call IssueTargetOrder(entering, \"smart\", GetUnitRallyUnit(GetEnumUnit()))\n"
    "    endif\n"
    "endfunction\n"
    "function MoveToRally takes nothing returns nothing\n"
    "    local group halls = CreateGroup()\n"
    "    set entering = GetTriggerUnit()\n"
    "    call GroupEnumUnitsOfPlayer(halls, GetOwningPlayer(entering), Condition(function IsTownHall))\n"
    "    call ForGroup(halls, function SendToRally)\n"
    "    call DestroyGroup(halls)\n"
    "endfunction\n"
    "function SpawnFootman takes nothing returns nothing\n"
    "    set footman = CreateUnit(Player(0), 'hfoo', 0.0, -300.0, 270.0)\n"
    "endfunction\n"
    "function ScriptSetRally takes real x, real y returns nothing\n"
    "    call IssuePointOrderById(barracks, 851980, x, y)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "    local trigger t = CreateTrigger()\n"
    "    local region map = CreateRegion()\n"
    "    set barracks = CreateUnit(Player(0), 'hbar', 0.0, 0.0, 270.0)\n"
    "    call RegionAddRect(map, GetWorldBounds())\n"
    "    call TriggerRegisterEnterRegion(t, map, null)\n"
    "    call TriggerAddCondition(t, Condition(function NotSummonedNorPeon))\n"
    "    call TriggerAddAction(t, function MoveToRally)\n"
    "endfunction\n";

typedef struct {
    mapInfo_t const *old_mapinfo;
    edict_t *clent, *barracks;
    gameClient_t *client;
} ffrFix_t;

static edict_t *ffr_find(uint32_t class_id) {
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == class_id) return ent;
    return NULL;
}

/* The map's Barracks of player 0, placed by its script, with player 0 connected and at the controls. */
static ffrFix_t ffr_install(void) {
    ffrFix_t f = { .old_mapinfo = level.mapinfo };
    reset_entities();
    setup_test_world();
    level.mapinfo = &ffr_mapinfo;
    G_SetMapUnitOverrides(&ffr_mapinfo);
    f.clent = &g_edicts[0];
    f.client = &game.clients[0];
    f.clent->inuse = true;
    f.clent->client = f.client;
    f.client->connected = true;
    f.client->ps.number = 0;
    T_ASSERT(run_test_jass(ffr_script));
    f.barracks = ffr_find(FFR_BARRACKS);
    T_NOT_NULL(f.barracks);
    return f;
}

static void ffr_restore(ffrFix_t f) {
    reset_entities();
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = f.old_mapinfo;
}

static bool ffr_has_button(edict_t *ent, cstring_t command) {
    gameCommandButton_t buttons[12];
    uint8_t const count = G_GetCommandButtons(ent, buttons, 12);
    FOR_LOOP(i, count) if (!strcmp(buttons[i].command, command)) return true;
    return false;
}

/* Spawn a footman as the map's periodic trigger does and run the server until its enter event has been handled. */
static edict_t *ffr_spawn_footman(void) {
    edict_t *footman;
    uint32_t const end = level.time + FFR_RUN_MS;
    level.started = level.scriptsStarted = true; /* a periodic spawn in play: the unit enters the map */
    jass_callbyname(level.vm, "SpawnFootman", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    footman = ffr_find(FFR_FOOTMAN);
    T_NOT_NULL(footman);
    while (level.time < end) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
    return footman;
}

/* The player selects the Barracks and right-clicks the ground: the rally flag goes there, and the next footman the
 * map spawns attack-moves to it. */
TEST(wc3_map_rally_building, right_click_sets_rally_and_spawns_attack_move_to_it) {
    ffrFix_t f = ffr_install();
    edict_t *footman;
    edict_t *rally_unit = NULL;
    vec2_t point;
    vec2_t const start = f.barracks ? f.barracks->s.origin2 : (vec2_t){ 0 };

    if (!f.barracks) {
        ffr_restore(f);
        return;
    }
    T_ASSERT(G_UnitHasRally(f.barracks));
    T_ASSERT(ffr_has_button(f.barracks, STR_CmdRally));
    G_SelectEntity(f.client, f.barracks);
    G_ClientCommand(f.clent, 3, (cstring_t[]){ "smartpoint", "800", "0" });
    T_EQ(G_ResolveRallyTarget(f.barracks, &point, &rally_unit), RALLY_TARGET_POINT);
    T_FEQ(point.x, FFR_RALLY_X, 0.01f);
    T_FEQ(point.y, FFR_RALLY_Y, 0.01f);
    T_NULL(rally_unit);
    T_NOT_NULL(f.client->rally_indicator); /* the flag, drawn for player 0 */
    if (f.client->rally_indicator) {
        T_FEQ(f.client->rally_indicator->s.origin.x, FFR_RALLY_X, 0.01f);
        T_FEQ(f.client->rally_indicator->s.origin.y, FFR_RALLY_Y, 0.01f);
    }
    footman = ffr_spawn_footman();
    if (footman) {
        T_EQ(G_GetIssuedOrderId(footman), FFR_ATTACK);
        T_ASSERT(footman->s.origin2.x > 0.0f); /* walking east, toward the flag */
    }
    T_FEQ(f.barracks->s.origin2.x, start.x, 0.01f); /* the Barracks itself stays put */
    T_FEQ(f.barracks->s.origin2.y, start.y, 0.01f);
    ffr_restore(f);
}

/* Without a right-click the rally is the Barracks itself (GetUnitRallyUnit returns it), so the map leaves the footman
 * standing where it was made, as on retail. */
TEST(wc3_map_rally_building, untouched_rally_leaves_spawns_standing) {
    ffrFix_t f = ffr_install();
    edict_t *footman;
    edict_t *rally_unit = NULL;

    if (!f.barracks) {
        ffr_restore(f);
        return;
    }
    T_EQ(G_ResolveRallyTarget(f.barracks, NULL, &rally_unit), RALLY_TARGET_SELF);
    T_ASSERT(rally_unit == f.barracks);
    footman = ffr_spawn_footman();
    if (footman) T_EQ(G_GetIssuedOrderId(footman), 0);
    ffr_restore(f);
}

/* Footmen Frenzy FFA v7.60 / 9.0 AI: while the Barracks is upgrading to Tier 2, right-clicking or issuing
 * setrally (851980) still updates the rally point, newly spawned footmen march there, and the rally persists
 * once the upgrade completes (#2875). */
TEST(wc3_map_rally_building, upgrading_barracks_accepts_rally_and_persists_after_upgrade) {
    ffrFix_t f = ffr_install();
    edict_t *footman;
    edict_t *rally_unit = NULL;
    vec2_t point;

    if (!f.barracks) {
        ffr_restore(f);
        return;
    }
    research_t *study = G_AddResearch(f.barracks);
    *study = (research_t){ .component = study->component, .upgrade = MAKEFOURCC('h','k','e','e'),
                           .duration = 30.0f, .started = G_Time() };
    T_ASSERT(G_BuildingUpgradeActive(f.barracks));

    G_SelectEntity(f.client, f.barracks);
    G_ClientCommand(f.clent, 3, (cstring_t[]){ "smartpoint", "800", "0" });
    T_EQ(G_ResolveRallyTarget(f.barracks, &point, &rally_unit), RALLY_TARGET_POINT);
    T_FEQ(point.x, FFR_RALLY_X, 0.01f);
    T_FEQ(point.y, FFR_RALLY_Y, 0.01f);
    T_NULL(rally_unit);

    footman = ffr_spawn_footman();
    if (footman) {
        T_EQ(G_GetIssuedOrderId(footman), FFR_ATTACK);
        T_ASSERT(footman->s.origin2.x > 0.0f);
    }

    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "ScriptSetRally"));
    jass_pushnumber(level.vm, 600.0f);
    jass_pushnumber(level.vm, 128.0f);
    jass_call(level.vm, 2);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(G_ResolveRallyTarget(f.barracks, &point, &rally_unit), RALLY_TARGET_POINT);
    T_FEQ(point.x, 600.0f, 0.01f);
    T_FEQ(point.y, 128.0f, 0.01f);

    T_ASSERT(G_CompleteBuildingUpgrade(f.barracks));
    T_EQ(G_ResolveRallyTarget(f.barracks, &point, &rally_unit), RALLY_TARGET_POINT);
    T_FEQ(point.x, 600.0f, 0.01f);
    T_FEQ(point.y, 128.0f, 0.01f);
    if (footman) G_FreeEdict(footman);
    footman = ffr_spawn_footman();
    if (footman) {
        T_EQ(G_GetIssuedOrderId(footman), FFR_ATTACK);
        T_ASSERT(footman->s.origin2.x > 0.0f);
    }
    ffr_restore(f);
}

#endif
