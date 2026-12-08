/* Shared control reads the owner's grant, as 1.29.2 does: SetPlayerAlliance(owner, viewer, ALLIANCE_SHARED_CONTROL)
 * lets the viewer command, group-select and see green the owner's units (control test at Warcraft III.exe 0x47f9f0,
 * called by the box filter 0x5fa130 as (owner, viewer)). Each test grants one direction only, so a check that reads
 * the viewer's own row instead fails here. selection-and-control.md has the rule. */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

#define SCD_VIEWER 0 // player slot; the player given control of the owner's units
#define SCD_OWNER 1 // player slot; the player who grants shared control

static player_t *scd_player(uint32_t n) { return &game.clients[n].ps; }

/* Viewer and owner are allied both ways; only the owner shares control (or advanced control) with the viewer. The
 * per-test reset has put the alliance table back to the map's start and numbered the client slots. */
static void scd_setup(PLAYERALLIANCE grant) {
    reset_entities();
    setup_test_world();
    game.clients[SCD_VIEWER].connected = true;
    G_SetPlayerAlliance(scd_player(SCD_VIEWER), scd_player(SCD_OWNER), ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(scd_player(SCD_OWNER), scd_player(SCD_VIEWER), ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(scd_player(SCD_OWNER), scd_player(SCD_VIEWER), grant, true);
}

static edict_t *scd_unit(uint32_t owner) {
    static float x;
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x += 48.0f, 0.0f);
    ent->svflags |= SVF_MONSTER;
    ent->s.player = owner;
    return ent;
}

/* The flags the snapshot carries to one recipient, through the server's per-client hook. */
static uint32_t scd_flags_for(uint32_t player, edict_t const *ent) {
    entityState_t state = ent->s;
    globals.CustomizeEntity(player, ent, &state);
    return state.flags;
}

TEST(wc3_shared_control_direction, owner_grant_lets_the_viewer_command) {
    scd_setup(ALLIANCE_SHARED_CONTROL);
    edict_t *theirs = scd_unit(SCD_OWNER), *mine = scd_unit(SCD_VIEWER);

    T_ASSERT(G_UnitCanControl(&game.clients[SCD_VIEWER], theirs));
    T_ASSERT(!G_UnitCanControl(&game.clients[SCD_OWNER], mine));
}

TEST(wc3_shared_control_direction, viewer_grant_does_not_hand_over_the_owner_units) {
    scd_setup(ALLIANCE_SHARED_CONTROL);
    edict_t *theirs = scd_unit(SCD_OWNER);

    /* The reverse edge alone: the viewer shares its own units, which gives it nothing over the owner's. */
    G_SetPlayerAlliance(scd_player(SCD_OWNER), scd_player(SCD_VIEWER), ALLIANCE_SHARED_CONTROL, false);
    G_SetPlayerAlliance(scd_player(SCD_VIEWER), scd_player(SCD_OWNER), ALLIANCE_SHARED_CONTROL, true);
    T_ASSERT(!G_UnitCanControl(&game.clients[SCD_VIEWER], theirs));
    T_EQ(G_SelectionRelation(SCD_VIEWER, theirs), SELECT_RELATION_NEUTRAL);
}

TEST(wc3_shared_control_direction, relation_and_snapshot_flags_follow_the_grant) {
    scd_setup(ALLIANCE_SHARED_CONTROL);
    edict_t *theirs = scd_unit(SCD_OWNER), *mine = scd_unit(SCD_VIEWER);
    uint32_t const viewer_sees = scd_flags_for(SCD_VIEWER, theirs), owner_sees = scd_flags_for(SCD_OWNER, mine);

    T_EQ(G_SelectionRelation(SCD_VIEWER, theirs), SELECT_RELATION_FRIEND);
    T_EQ(G_SelectionRelation(SCD_OWNER, mine), SELECT_RELATION_NEUTRAL);
    /* Green ring and cursor for the viewer; the owner sees the viewer's units as an ally it cannot command. */
    T_ASSERT(viewer_sees & EF_HOVER_HEALTH);
    T_ASSERT(viewer_sees & EF_ALLIED);
    T_ASSERT(!(viewer_sees & (EF_NEUTRAL | EF_HOSTILE)));
    T_ASSERT(owner_sees & EF_HOVER_HEALTH);
    T_ASSERT(owner_sees & EF_ALLIED);
    T_ASSERT(owner_sees & EF_NEUTRAL);
    T_ASSERT(!(owner_sees & EF_HOSTILE));
}

/* A drag box keeps the controllable units: the granted owner's units join the viewer's, never the other way. */
TEST(wc3_shared_control_direction, box_selection_takes_only_granted_units) {
    scd_setup(ALLIANCE_SHARED_CONTROL);
    edict_t *mine = scd_unit(SCD_VIEWER), *theirs = scd_unit(SCD_OWNER);
    char a[12], b[12];

    snprintf(a, sizeof(a), "%u", mine->s.number);
    snprintf(b, sizeof(b), "%u", theirs->s.number);
    globals.ClientCommand(&g_edicts[0], 3, (cstring_t[]){ "select", a, b });
    T_ASSERT(G_IsEntitySelected(&game.clients[SCD_VIEWER], mine));
    T_ASSERT(G_IsEntitySelected(&game.clients[SCD_VIEWER], theirs));

    G_SetPlayerAlliance(scd_player(SCD_OWNER), scd_player(SCD_VIEWER), ALLIANCE_SHARED_CONTROL, false);
    globals.ClientCommand(&g_edicts[0], 3, (cstring_t[]){ "select", a, b });
    T_ASSERT(G_IsEntitySelected(&game.clients[SCD_VIEWER], mine));
    T_ASSERT(!G_IsEntitySelected(&game.clients[SCD_VIEWER], theirs));
}

/* Full shared control also opens the owner's production and economy to the viewer, in the same direction. */
TEST(wc3_shared_control_direction, advanced_grant_opens_spending_and_team_resources) {
    scd_setup(ALLIANCE_SHARED_ADVANCED_CONTROL);
    edict_t *theirs = scd_unit(SCD_OWNER), *mine = scd_unit(SCD_VIEWER);

    T_ASSERT(G_UnitCanSpendResources(&game.clients[SCD_VIEWER], theirs));
    T_ASSERT(!G_UnitCanSpendResources(&game.clients[SCD_OWNER], mine));
    T_ASSERT(G_CanViewTeamResources(SCD_VIEWER, SCD_OWNER));
    T_ASSERT(!G_CanViewTeamResources(SCD_OWNER, SCD_VIEWER));
}

#endif
