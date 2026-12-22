#ifdef BZ_TESTS
/* #3314: what stays selected while a unit is inside something. In 1.29.2 a worker stays selected in a Gold Mine and
 * takes orders there; ours dropped it, so the panel went blank for a second of every trip. A unit that boards leaves
 * the selection, and its transport takes the place of the last one; ours left nothing selected. Measured with
 * tools/parity/probes/input-mine-select.j; see "Inside a mine or a transport" in
 * docs/games/warcraft-3/selection-and-control.md. */
#include "t_utils.h"

#define ISEL_CELLS 64 // pathing cells per side of the open test map, 2048 world units
#define ISEL_WALK_FRAMES 40 // server frames of 100 ms within which the Peasant enters the mine 120 units away
#define ISEL_STAY_FRAMES 15 // server frames of 100 ms that outlast its 1.0 s inside

/* A Gold Mine, Harvest, the hall's Return Resources and a Cargo Hold of 4 reaching 120 beyond the units. */
static char const isel_rows[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Rng1\"\nC;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\n"
    "C;X7;K\"DataC1\"\n"
    "C;X1;Y2;K\"Agld\"\nC;X2;K\"Agld\"\nC;X5;K12500\nC;X6;K1\nC;X7;K1\n"
    "C;X1;Y3;K\"Ahar\"\nC;X2;K\"Ahar\"\nC;X5;K10\nC;X6;K10\nC;X7;K10\n"
    "C;X1;Y4;K\"Acar\"\nC;X2;K\"Acar\"\nC;X3;K\"ground,player\"\nC;X4;K120\nC;X5;K4\nC;X6;K0\nC;X7;K0\nE\n";

static uint8_t isel_pathmap[ISEL_CELLS * ISEL_CELLS];

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *player, *peasant, *mine, *hall;
} iselFix_t;

static edict_t *isel_unit(uint32_t type, uint32_t owner, float x, UnitAbilities_t const *abilities) {
    edict_t *ent = alloc_test_unit(type, x, 0);
    ent->svflags |= SVF_MONSTER;
    ent->data.UnitAbilities = (UnitAbilities_t *)abilities, ent->s.player = owner, ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = 500.0f;
    ent->stand = unit_stand, ent->collision = 16.0f;
    unit_stand(ent);
    return ent;
}

static iselFix_t isel_begin(void) {
    iselFix_t fix = { .rows = parse_slk_string(isel_rows) };
    reset_entities(); setup_test_world(); level.time = 0;
    memset(isel_pathmap, 0, sizeof(isel_pathmap));
    CM_SetupTestPathmap(ISEL_CELLS, ISEL_CELLS, isel_pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-1024.0f, -1024.0f}, .max = {1024.0f, 1024.0f}));
    fix.old = G_SetSLKRows("AbilityData", fix.rows);
    fix.player = G_GetPlayerEntityByNumber(0);
    fix.player->client->connected = true;
    return fix;
}

static void isel_end(iselFix_t *fix) {
    reset_entities();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
}

/* A frame of units and the selection pass that ends it (G_RunFrame). */
static void isel_frame(void) {
    level.time += FRAMETIME;
    G_RunEntities();
    CM_ProcessPathJobs(65536);
    G_UpdateClientSelections();
}

/* A selected Peasant of `owner` inside the Gold Mine, with that player's hall 400 east of it. */
static iselFix_t isel_mining(uint32_t owner) {
    static UnitAbilities_t const gold = { .abilList = "Agld" }, harvest = { .abilList = "Ahar" }, hall = { .abilList = "Argd" };
    iselFix_t fix = isel_begin();
    fix.mine = isel_unit(MAKEFOURCC('n','g','o','l'), PLAYER_NEUTRAL_PASSIVE, -400.0f, &gold);
    fix.mine->resources = 12500, fix.mine->collision = 64.0f, fix.mine->movetype = MOVETYPE_NONE, fix.mine->s.model = 1;
    gi.LinkEntity(fix.mine);
    fix.hall = isel_unit(MAKEFOURCC('h','t','o','w'), owner, 0, &hall);
    fix.hall->collision = 64.0f, fix.hall->movetype = MOVETYPE_NONE, fix.hall->s.model = 1;
    gi.LinkEntity(fix.hall);
    fix.peasant = isel_unit(MAKEFOURCC('h','p','e','a'), owner, -280.0f, &harvest);
    fix.peasant->movetype = MOVETYPE_STEP, fix.peasant->unitinfo.MoveSpeed = 190.0f, fix.peasant->think = monster_think;
    gi.LinkEntity(fix.peasant);
    G_SelectEntity(fix.player->client, fix.peasant);
    T_ASSERT(unit_issuetargetorder(fix.peasant, "harvest", fix.mine));
    for (uint32_t i = 0; i < ISEL_WALK_FRAMES && !S_GoldMineWorkerIsInside(fix.peasant); i++) isel_frame();
    T_ASSERT(S_GoldMineWorkerIsInside(fix.peasant));
    return fix;
}

/* Everyone's worker stays selected, but a group key or Ctrl-click, which ask G_UnitCanBeSelected, finds none inside. */
TEST(wc3_inside_selection, a_worker_stays_selected_in_the_mine) {
    FOR_LOOP(owner, 2) {
        iselFix_t fix = isel_mining(owner);
        gameClient_t *const client = fix.player->client;
        uint32_t frames = 0;
        for (; frames < ISEL_STAY_FRAMES && S_GoldMineWorkerIsInside(fix.peasant); frames++) {
            T_ASSERT(fix.peasant->s.renderfx & RF_HIDDEN);
            T_ASSERT(G_IsEntitySelected(client, fix.peasant));
            T_ASSERT(!G_UnitCanBeSelected(client, fix.peasant));
            isel_frame();
        }
        T_ASSERT(frames >= 9); /* it was inside for its second */
        T_ASSERT(!S_GoldMineWorkerIsInside(fix.peasant));
        T_ASSERT(G_IsEntitySelected(client, fix.peasant));
        T_EQ(G_GetCurrentOrderId(fix.peasant), G_OrderId("resumeharvesting"));
        isel_end(&fix);
    }
}

/* Its Gather has the green frame there and on the way in. The client knows the move by the mine's ability, not by
 * Gather's, so the server says so; no button had the frame. */
TEST(wc3_inside_selection, gather_is_lit_in_the_mine) {
    iselFix_t fix = isel_mining(0);
    gameCommandButton_t button = { 0 };
    T_ASSERT(G_BuildCommandButton(fix.peasant, "Ahar", false, 0, &button));
    T_ASSERT(button.engaged);
    T_ASSERT(G_BuildCommandButton(fix.peasant, STR_CmdStop, false, 0, &button));
    T_ASSERT(!button.engaged);
    G_ClientCommand(fix.player, 2, (cstring_t[]){ "button", "CmdStop" });
    FOR_LOOP(n, ISEL_STAY_FRAMES) isel_frame();
    T_ASSERT(G_BuildCommandButton(fix.peasant, "Ahar", false, 0, &button));
    T_ASSERT(!button.engaged);
    T_ASSERT(G_BuildCommandButton(fix.peasant, STR_CmdStop, false, 0, &button));
    T_ASSERT(button.engaged);
    isel_end(&fix);
}

/* The player's Stop and Hold Position reach the worker inside: it comes out, keeps the gold and stands. */
TEST(wc3_inside_selection, stop_and_hold_inside_end_the_trip) {
    static cstring_t const buttons[] = { "CmdStop", "CmdHoldPos" };
    FOR_LOOP(i, 2) {
        iselFix_t fix = isel_mining(0);
        G_ClientCommand(fix.player, 2, (cstring_t[]){ "button", buttons[i] });
        T_ASSERT(S_GoldMineWorkerIsInside(fix.peasant)); /* the order waits for the end of its second */
        FOR_LOOP(n, ISEL_STAY_FRAMES) isel_frame();
        T_ASSERT(!S_GoldMineWorkerIsInside(fix.peasant));
        T_ASSERT(G_GetCurrentOrderId(fix.peasant) != G_OrderId("resumeharvesting"));
        T_ASSERT(fix.peasant->goalentity != fix.hall); /* it does not walk back to it */
        T_EQ(fix.peasant->orders->holding_position, i == 1);
        T_EQ(fix.peasant->harvest ? fix.peasant->harvest->gold : 0, 10);
        isel_end(&fix);
    }
}

/* So does a right-click on the ground: the group walk left out who is in a mine. */
TEST(wc3_inside_selection, a_right_click_sends_the_worker_off_as_it_comes_out) {
    iselFix_t fix = isel_mining(0);
    G_ClientCommand(fix.player, 3, (cstring_t[]){ "smartpoint", "-300", "400" });
    T_ASSERT(S_GoldMineWorkerIsInside(fix.peasant));
    FOR_LOOP(n, ISEL_STAY_FRAMES) isel_frame();
    T_ASSERT(!S_GoldMineWorkerIsInside(fix.peasant));
    T_EQ(G_GetCurrentOrderId(fix.peasant), G_OrderId("smart"));
    T_EQ(fix.peasant->harvest ? fix.peasant->harvest->gold : 0, 10);
    T_ASSERT(fix.peasant->goalentity && fix.peasant->goalentity->s.origin2.y > 300.0f);
    isel_end(&fix);
}

/* Of two Footmen that board one after the other the first just goes, and the Zeppelin takes the last one's place, with
 * no selection event for either. One that was not selected changes nothing. */
TEST(wc3_inside_selection, the_transport_takes_the_last_ones_place) {
    static UnitAbilities_t const hold = { .abilList = "Acar" }, none = { .abilList = "" };
    iselFix_t fix = isel_begin();
    gameClient_t *const client = fix.player->client;
    edict_t *const zeppelin = isel_unit(MAKEFOURCC('n','z','e','p'), 0, 0, &hold);
    edict_t *foot[3];
    FOR_LOOP(i, 3) foot[i] = isel_unit(MAKEFOURCC('h','f','o','o'), 0, 40.0f + 10.0f * i, &none);
    T_ASSERT(S_CargoTryLoad(zeppelin, foot[2]));
    G_UpdateClientSelections();
    T_ASSERT(!G_IsEntitySelected(client, zeppelin));

    G_SelectEntity(client, foot[0]);
    G_SelectEntity(client, foot[1]);
    T_ASSERT(S_CargoTryLoad(zeppelin, foot[0]));
    uint32_t events = level.events.write;
    G_UpdateClientSelections();
    T_ASSERT(!G_IsEntitySelected(client, foot[0]));
    T_ASSERT(G_IsEntitySelected(client, foot[1]));
    T_ASSERT(!G_IsEntitySelected(client, zeppelin));
    T_EQ(level.events.write, events);

    T_ASSERT(S_CargoTryLoad(zeppelin, foot[1]));
    events = level.events.write;
    G_UpdateClientSelections();
    T_ASSERT(!G_IsEntitySelected(client, foot[1]));
    T_ASSERT(G_IsEntitySelected(client, zeppelin));
    T_ASSERT(G_GetMainSelectedUnit(client) == zeppelin);
    T_EQ(level.events.write, events);
    isel_end(&fix);
}

/* Another player's Footman, looked at as it boards their Zeppelin, leaves nothing selected. */
TEST(wc3_inside_selection, another_players_transport_is_not_selected) {
    static UnitAbilities_t const hold = { .abilList = "Acar" }, none = { .abilList = "" };
    iselFix_t fix = isel_begin();
    gameClient_t *const client = fix.player->client;
    edict_t *const zeppelin = isel_unit(MAKEFOURCC('n','z','e','p'), 1, 0, &hold);
    edict_t *const footman = isel_unit(MAKEFOURCC('h','f','o','o'), 1, 40.0f, &none);
    G_SelectEntity(client, footman);
    G_UpdateClientSelections();
    T_ASSERT(G_IsEntitySelected(client, footman));
    T_ASSERT(S_CargoTryLoad(zeppelin, footman));
    G_UpdateClientSelections();
    T_ASSERT(!G_IsEntitySelected(client, footman));
    T_ASSERT(!G_IsEntitySelected(client, zeppelin));
    isel_end(&fix);
}
#endif
