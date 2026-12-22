#ifdef BZ_TESTS
#include "t_utils.h"
#include "../core/g_event_order.h"

bool repair_build_primary(edict_t *ent, edict_t *building);

typedef struct {
    edict_t *worker, *building, *mine, *other;
    UnitBalance_t balance;
    slkTestData_t *ability, *old_ability;
    uint32_t food_after;
    void (*old_write)(pfWriteType_t, void const *);
    void (*old_unicast)(edict_t *);
} finishFixture_t;

static char const cfo_abilities[] =
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\n"
    "C;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\nC;X7;K\"DataE1\"\nC;X8;K\"Rng1\"\nC;X9;K\"targs1\"\n"
    "C;X1;Y2;K\"Ahar\"\nC;X2;K\"Ahar\"\nC;X3;K10\nC;X4;K10\nC;X5;K10\n"
    "C;X1;Y3;K\"Agld\"\nC;X2;K\"Agld\"\nC;X3;K12500\nC;X4;K1\nC;X5;K1\n"
    "C;X1;Y4;K\"Ahrp\"\nC;X2;K\"Arep\"\nC;X3;K0.35\nC;X4;K1.5\nC;X5;K0\nC;X6;K0.15\nC;X7;K0\n"
    "C;X8;K50\nC;X9;K\"ground,structure,friend,mechanical,nonancient\"\nE\n";

static char const cfo_script[] =
    "globals\n"
    "    unit w = null\n"
    "    unit b = null\n"
    "    unit other = null\n"
    "    unit mine = null\n"
    "    trigger disableMe = null\n"
    "    trigger destroyMe = null\n"
    "    integer mode = 0\n"
    "    string trace = \"\"\n"
    "endglobals\n"
    "function FindFixture takes nothing returns nothing\n"
    "    local unit u = GetEnumUnit()\n"
    "    if GetUnitUserData(u) == 1 then\n"
    "        set w = u\n"
    "    elseif GetUnitUserData(u) == 2 then\n"
    "        set b = u\n"
    "    elseif GetUnitUserData(u) == 3 then\n"
    "        set other = u\n"
    "    elseif GetUnitUserData(u) == 4 then\n"
    "        set mine = u\n"
    "    endif\n"
    "endfunction\n"
    "function FinishCheck takes nothing returns nothing\n"
    "    call BJassAssert(GetTriggerUnit() == b and GetConstructedStructure() == b, \"finish structure\")\n"
    "    call BJassAssert(GetTriggerPlayer() == Player(0), \"finish issuer\")\n"
    "    call BJassAssert(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP) == 17, \"food before finish\")\n"
    "    call BJassAssert(GetPlayerScore(Player(0), PLAYER_SCORE_STRUCT_BUILT) == 1, \"score before finish\")\n"
    "    call BJassAssert(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) == 4840, \"gold before finish\")\n"
    "    call BJassAssert(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER) == 4960, \"lumber before finish\")\n"
    "    if GetUnitTypeId(b) == 'hhou' then\n"
    "        call BJassAssert(not IsUnitHidden(w) and GetUnitCurrentOrder(w) == 852024, \"Farm finishes during Repair\")\n"
    "    elseif mode != 2 and mode != 4 then\n"
    "        call BJassAssert(IsUnitHidden(w) and GetUnitCurrentOrder(w) == GetUnitTypeId(b), \"finish before release\")\n"
    "    endif\n"
    "endfunction\n"
    "function UnexpectedFinish takes nothing returns nothing\n"
    "    set trace = trace + \"!\"\n"
    "endfunction\n"
    "function PlayerFinish takes nothing returns nothing\n"
    "    local trigger late = CreateTrigger()\n"
    "    set trace = trace + \"P\"\n"
    "    call FinishCheck()\n"
    "    call DisableTrigger(disableMe)\n"
    "    call DestroyTrigger(destroyMe)\n"
    "    call TriggerRegisterPlayerUnitEvent(late, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, null)\n"
    "    call TriggerAddAction(late, function UnexpectedFinish)\n"
    "    call UnitSetConstructionProgress(b, 100)\n"
    "    if mode == 1 then\n"
    "        call BJassAssert(IssuePointOrder(w, \"move\", 256., 256.), \"accept a Move during finish\")\n"
    "        call BJassAssert(GetUnitCurrentOrder(w) == GetUnitTypeId(b), \"Move waits for release\")\n"
    "        call BJassAssert(trace == \"P\", \"no order or older event before the other finish\")\n"
    "    elseif mode == 2 then\n"
    "        call RemoveUnit(w)\n"
    "    elseif mode == 3 then\n"
    "        call RemoveUnit(b)\n"
    "    elseif mode == 4 or mode == 5 then\n"
    "        call SetUnitX(other, 240.)\n"
    "    endif\n"
    "endfunction\n"
    "function UnitFinish takes nothing returns nothing\n"
    "    set trace = trace + \"U\"\n"
    "    call FinishCheck()\n"
    "endfunction\n"
    "function ScopeName takes boolean playerScope, string playerID, string unitID returns string\n"
    "    if playerScope then\n"
    "        return playerID\n"
    "    endif\n"
    "    return unitID\n"
    "endfunction\n"
    "function OrderSeen takes nothing returns nothing\n"
    "    local integer e = GetHandleId(GetTriggerEventId())\n"
    "    local integer o = GetIssuedOrderId()\n"
    "    if GetTriggerUnit() == other then\n"
    "        set trace = trace + \"X\"\n"
    "    elseif GetTriggerUnit() == w then\n"
    "        call BJassAssert(GetTriggerPlayer() == Player(0), \"worker order issuer\")\n"
    "        call BJassAssert(o == GetUnitCurrentOrder(w), \"worker order is current in its callbacks\")\n"
    "        if o == 851974 then\n"
    "            call BJassAssert(GetOrderTargetUnit() == null, \"nameless order has no target\")\n"
    "            set trace = trace + ScopeName(e == 38, \"N\", \"n\")\n"
    "            if e == 38 and mode == 6 then\n"
    "                call RemoveUnit(mine)\n"
    "            endif\n"
    "        elseif o == 852018 then\n"
    "            call BJassAssert(GetUnitTypeId(GetOrderTargetUnit()) == 'ngol', \"harvest target is the gold mine\")\n"
    "            set trace = trace + ScopeName(e == 40, \"H\", \"h\")\n"
    "        elseif o == 851986 then\n"
    "            call BJassAssert(GetOrderPointX() == 256. and GetOrderPointY() == 256., \"retained Move target\")\n"
    "            set trace = trace + ScopeName(e == 39, \"M\", \"m\")\n"
    "        endif\n"
    "    endif\n"
    "endfunction\n"
    "function UseMove takes nothing returns nothing\n"
    "    set mode = 1\n"
    "endfunction\n"
    "function DropWorker takes nothing returns nothing\n"
    "    set mode = 2\n"
    "endfunction\n"
    "function DropBuilding takes nothing returns nothing\n"
    "    set mode = 3\n"
    "endfunction\n"
    "function RecycleWorker takes nothing returns nothing\n"
    "    set mode = 4\n"
    "endfunction\n"
    "function RecycleBuilding takes nothing returns nothing\n"
    "    set mode = 5\n"
    "endfunction\n"
    "function DropMineOnExit takes nothing returns nothing\n"
    "    set mode = 6\n"
    "endfunction\n"
    "function CheckNormal takes nothing returns nothing\n"
    "    call BJassAssert(trace == \"PUNnHhX\", trace)\n"
    "endfunction\n"
    "function CheckMove takes nothing returns nothing\n"
    "    call BJassAssert(trace == \"PUXMm\", trace)\n"
    "endfunction\n"
    "function CheckNoOrder takes nothing returns nothing\n"
    "    call BJassAssert(trace == \"PUX\", trace)\n"
    "endfunction\n"
    "function CheckNoHarvest takes nothing returns nothing\n"
    "    call BJassAssert(trace == \"PUNnX\", trace)\n"
    "endfunction\n"
    "function CheckRemovedBuilding takes nothing returns nothing\n"
    "    call BJassAssert(trace == \"PX\", trace)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "    local trigger p = CreateTrigger()\n"
    "    local trigger u = CreateTrigger()\n"
    "    local trigger o = CreateTrigger()\n"
    "    local group g = CreateGroup()\n"
    "    call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
    "    call ForGroup(g, function FindFixture)\n"
    "    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_PASSIVE), null)\n"
    "    call ForGroup(g, function FindFixture)\n"
    "    call DestroyGroup(g)\n"
    "    call BJassAssert(w != null and b != null and other != null, \"fixture units\")\n"
    "    call TriggerRegisterPlayerUnitEvent(p, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, null)\n"
    "    set disableMe = CreateTrigger()\n"
    "    set destroyMe = CreateTrigger()\n"
    "    call TriggerRegisterPlayerUnitEvent(disableMe, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, null)\n"
    "    call TriggerRegisterPlayerUnitEvent(destroyMe, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, null)\n"
    "    call TriggerAddAction(disableMe, function UnexpectedFinish)\n"
    "    call TriggerAddAction(destroyMe, function UnexpectedFinish)\n"
    "    call TriggerRegisterUnitEvent(u, b, EVENT_UNIT_CONSTRUCT_FINISH)\n"
    "    call TriggerAddAction(p, function PlayerFinish)\n"
    "    call TriggerAddAction(u, function UnitFinish)\n"
    "    call TriggerRegisterPlayerUnitEvent(o, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
    "    call TriggerRegisterPlayerUnitEvent(o, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
    "    call TriggerRegisterPlayerUnitEvent(o, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "    call TriggerRegisterUnitEvent(o, w, ConvertUnitEvent(75))\n"
    "    call TriggerRegisterUnitEvent(o, w, ConvertUnitEvent(77))\n"
    "    call TriggerRegisterUnitEvent(o, w, ConvertUnitEvent(76))\n"
    "    call TriggerAddAction(o, function OrderSeen)\n"
    "endfunction\n";

static void cfo_jass(cstring_t name) {
    jass_callbyname(level.vm, name, true);
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "construction finish: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static edict_t *cfo_unit(uint32_t id, float x, uint32_t user_data) {
    edict_t *unit = alloc_test_unit(id, x, 0);
    unit->user_data = user_data;
    unit->stand = unit_stand;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 190.0f;
    unit->collision = 16.0f;
    unit->svflags |= SVF_MONSTER;
    unit->s.model = 1;
    return unit;
}

static void cfo_write(pfWriteType_t type, void const *data) {
    (void)type;
    (void)data;
}

static void cfo_unicast(edict_t *ent) {
    (void)ent;
}

static void cfo_setup(finishFixture_t *fx, constructionType_t type, cstring_t mode) {
    static UnitAbilities_t const gold = { .abilList = "Ahar" }, mine_ab = { .abilList = "Agld" };
    static UnitAbilities_t const repair = { .abilList = "Ahrp" };
    uint32_t const worker_id = FS_SLKKey(type == CONSTRUCTION_HUMAN ? "hpea" : type == CONSTRUCTION_NIGHTELF ? "ewsp" : "opeo");
    uint32_t const build_id = FS_SLKKey(type == CONSTRUCTION_HUMAN ? "hhou" : type == CONSTRUCTION_NIGHTELF ? "emow" : "otrb");
    reset_entities();
    setup_test_world();
    /* Finish refreshes the owner's HUD. This fixture has no server message buffer. */
    fx->old_write = gi.Write;
    fx->old_unicast = gi.unicast;
    gi.Write = cfo_write;
    gi.unicast = cfo_unicast;
    level.time = 10000;
    fx->ability = parse_slk_string(cfo_abilities);
    fx->old_ability = G_SetSLKRows("AbilityData", fx->ability);
    fx->worker = cfo_unit(worker_id, 0, 1);
    fx->worker->data.UnitAbilities = type == CONSTRUCTION_HUMAN ? &repair : &gold;
    fx->building = cfo_unit(build_id, 64, 2);
    fx->building->movetype = MOVETYPE_NONE;
    fx->building->s.flags |= EF_BUILDING;
    fx->building->collision = 32.f;
    fx->balance = *fx->building->data.UnitBalance;
    fx->balance.buildTime = 1;
    fx->balance.foodMade = 7;
    fx->building->data.UnitBalance = &fx->balance;
    fx->other = cfo_unit(FS_SLKKey("hfoo"), 256, 3);
    fx->mine = cfo_unit(FS_SLKKey("ngol"), -256, 4);
    fx->mine->movetype = MOVETYPE_NONE;
    fx->mine->s.player = PLAYER_NEUTRAL_PASSIVE;
    fx->mine->data.UnitAbilities = &mine_ab;
    fx->mine->resources = 12500;
    gi.LinkEntity(fx->worker);
    gi.LinkEntity(fx->building);
    gi.LinkEntity(fx->other);
    gi.LinkEntity(fx->mine);
    unit_stand(fx->worker);
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 10;
    fx->food_after = 17;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 4840;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 4960;
    T_ASSERT(run_test_jass(cfo_script));
    if (mode) cfo_jass(mode);
    if (type == CONSTRUCTION_HUMAN) {
        T_ASSERT(G_StartHumanConstruction(fx->worker, fx->building));
        T_ASSERT(repair_build_primary(fx->worker, fx->building));
        G_PublishIssuedTargetOrder(fx->worker, G_OrderId("repair"), fx->building, 0, "repair");
        S_WorkStartNow(fx->worker); /* the build start raises Repair's CHANNEL, CAST and EFFECT (#3201) */
    } else {
        if (type == CONSTRUCTION_NIGHTELF) T_ASSERT(G_StartNightElfConstruction(fx->worker, fx->building));
        else T_ASSERT(G_StartOrcConstruction(fx->worker, fx->building));
        G_PublishIssuedPointOrder(fx->worker, build_id, &fx->building->s.origin2, 0, "build");
    }
    G_GetConstruction(fx->building)->progress = 1000.f;
    level.events.read = level.events.write;
    G_PublishIssuedImmediateOrder(fx->other, G_OrderId("stop"), 0, "stop");
}

static void cfo_verify(finishFixture_t *fx, cstring_t check, uint32_t old_read) {
    T_EQ(level.events.read, old_read);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_NULL(G_GetConstruction(fx->building));
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP], fx->food_after);
    T_EQ(game.clients[0].score.values[WC3_PLAYER_SCORE_STRUCT_BUILT], 1);
    G_RunEvents();
    cfo_jass(check);
    G_SetSLKRows("AbilityData", fx->old_ability);
    free_slk_rows(fx->ability);
    gi.Write = fx->old_write;
    gi.unicast = fx->old_unicast;
}

TEST(wc3_construction_finish_order, peon_finishes_before_the_nameless_order_and_harvest) {
    finishFixture_t fx;
    cfo_setup(&fx, CONSTRUCTION_ORC, NULL);
    uint32_t const first = level.events.read;
    G_RunConstructionFrame(fx.building);
    T_ASSERT(!(fx.worker->s.renderfx & RF_HIDDEN));
    T_EQ(G_GetCurrentOrderId(fx.worker), G_OrderId("harvest"));
    T_EQ(fx.worker->goalentity, fx.mine);
    cfo_verify(&fx, "CheckNormal", first);
}

TEST(wc3_construction_finish_order, a_callback_move_replaces_the_default_orders_after_both_finishes) {
    finishFixture_t fx;
    cfo_setup(&fx, CONSTRUCTION_ORC, "UseMove");
    uint32_t const first = level.events.read;
    T_ASSERT(G_QueueUnitOrder(fx.worker, "move", UNIT_ORDER_TARGET_POINT, &MAKE(vec2_t, -128.f, 0), NULL, 0, 0.f, 0));
    G_RunConstructionFrame(fx.building);
    T_ASSERT(!(fx.worker->s.renderfx & RF_HIDDEN));
    T_EQ(G_GetCurrentOrderId(fx.worker), G_OrderId("move"));
    T_EQ(G_UnitQueuedOrderCount(fx.worker), 0);
    cfo_verify(&fx, "CheckMove", first);
}

TEST(wc3_construction_finish_order, the_peasant_repairs_during_both_finish_callbacks) {
    finishFixture_t fx;
    cfo_setup(&fx, CONSTRUCTION_HUMAN, NULL);
    fx.worker->currentmove->think(fx.worker);
    T_EQ(G_GetCurrentOrderId(fx.worker), 0);
    T_NULL(fx.worker->build);
    /* Repair's own FINISH runs the queue, but only after both finish callbacks: CheckNoOrder's trace has X last. */
    cfo_verify(&fx, "CheckNoOrder", level.events.write);
}

TEST(wc3_construction_finish_order, the_wisp_stays_inside_until_both_finish_callbacks_run) {
    finishFixture_t fx;
    cfo_setup(&fx, CONSTRUCTION_NIGHTELF, NULL);
    uint32_t const first = level.events.read;
    G_RunConstructionFrame(fx.building);
    T_ASSERT(fx.worker->inuse && !(fx.worker->s.renderfx & RF_HIDDEN));
    T_EQ(G_GetCurrentOrderId(fx.worker), 0);
    cfo_verify(&fx, "CheckNoOrder", first);
}

TEST(wc3_construction_finish_order, removed_worker_does_not_issue_exit_orders) {
    finishFixture_t fx;
    cfo_setup(&fx, CONSTRUCTION_ORC, "DropWorker");
    uint32_t const first = level.events.read;
    G_RunConstructionFrame(fx.building);
    T_ASSERT(G_IsDeferredFree(fx.worker));
    cfo_verify(&fx, "CheckNoOrder", first);
    G_RunDeferredFrees();
    T_ASSERT(!fx.worker->inuse);
}

TEST(wc3_construction_finish_order, removing_the_building_does_not_strand_its_worker) {
    finishFixture_t fx;
    cfo_setup(&fx, CONSTRUCTION_ORC, "DropBuilding");
    uint32_t const first = level.events.read;
    G_RunConstructionFrame(fx.building);
    T_ASSERT(G_IsDeferredFree(fx.building));
    T_ASSERT(fx.worker->inuse && !(fx.worker->s.renderfx & RF_HIDDEN));
    T_NULL(fx.worker->build);
    cfo_verify(&fx, "CheckRemovedBuilding", first);
    G_RunDeferredFrees();
    T_ASSERT(!fx.building->inuse);
}

TEST(wc3_construction_finish_order, without_an_eligible_mine_the_next_existing_order_can_start) {
    finishFixture_t fx;
    cfo_setup(&fx, CONSTRUCTION_ORC, NULL);
    uint32_t const first = level.events.read;
    fx.mine->resources = 0;
    T_ASSERT(G_QueueUnitOrder(fx.worker, "move", UNIT_ORDER_TARGET_POINT, &MAKE(vec2_t, 256.f, 256.f), NULL, 0, 0.f, 0));
    G_RunConstructionFrame(fx.building);
    T_EQ(G_GetCurrentOrderId(fx.worker), G_OrderId("move"));
    cfo_verify(&fx, "CheckMove", first);
}

TEST(wc3_construction_finish_order, an_immediate_listener_can_invalidate_the_chosen_mine) {
    finishFixture_t fx;
    cfo_setup(&fx, CONSTRUCTION_ORC, "DropMineOnExit");
    uint32_t const first = level.events.read;
    G_RunConstructionFrame(fx.building);
    T_ASSERT(G_IsDeferredFree(fx.mine));
    T_EQ(G_GetCurrentOrderId(fx.worker), 0);
    T_NULL(fx.worker->goalentity);
    cfo_verify(&fx, "CheckNoHarvest", first);
}

static void (*cfo_saved_link)(edict_t *);
static edict_t *cfo_reuse_on_link, *cfo_victim, *cfo_replacement;

/* SetUnitX on the sentinel gives the test a same-stack remove/reuse seam inside the player callback. */
static void cfo_recycle_on_link(edict_t *ent) {
    cfo_saved_link(ent);
    if (ent != cfo_reuse_on_link) return;
    gi.LinkEntity = cfo_saved_link;
    uint32_t const spawn = cfo_victim->spawn_time;
    G_FreeEdict(cfo_victim);
    cfo_victim->freetime = 0;
    cfo_replacement = cfo_unit(FS_SLKKey("hfoo"), -192, 0);
    cfo_replacement->spawn_time = spawn;
    cfo_replacement->s.renderfx |= RF_HIDDEN;
    cfo_saved_link(cfo_replacement);
}

static void cfo_reuse(edict_t *victim, finishFixture_t *fx) {
    uint32_t const serial = victim->serial;
    cfo_saved_link = gi.LinkEntity;
    cfo_reuse_on_link = fx->other;
    cfo_victim = victim;
    cfo_replacement = NULL;
    gi.LinkEntity = cfo_recycle_on_link;
    if (fx->building->class_id == FS_SLKKey("hhou")) fx->worker->currentmove->think(fx->worker);
    else G_RunConstructionFrame(fx->building);
    gi.LinkEntity = cfo_saved_link;
    T_EQ(cfo_replacement, victim);
    T_ASSERT(victim->inuse && victim->serial != serial);
    T_ASSERT(victim->s.renderfx & RF_HIDDEN);
    T_EQ(G_GetCurrentOrderId(victim), 0);
    T_FEQ(victim->s.origin2.x, -192.f, 0.001f);
}

TEST(wc3_construction_finish_order, the_replacement_in_the_workers_slot_keeps_its_own_state) {
    finishFixture_t fx;
    cfo_setup(&fx, CONSTRUCTION_ORC, "RecycleWorker");
    uint32_t const first = level.events.read;
    cfo_reuse(fx.worker, &fx);
    cfo_verify(&fx, "CheckNoOrder", first);
}

TEST(wc3_construction_finish_order, the_replacement_in_the_buildings_slot_has_no_finish_callback) {
    finishFixture_t fx;
    cfo_setup(&fx, CONSTRUCTION_ORC, "RecycleBuilding");
    uint32_t const first = level.events.read;
    cfo_reuse(fx.building, &fx);
    T_ASSERT(fx.worker->inuse && !(fx.worker->s.renderfx & RF_HIDDEN));
    T_NULL(fx.worker->build);
    fx.food_after = 10;
    cfo_verify(&fx, "CheckRemovedBuilding", first);
}

TEST(wc3_construction_finish_order, a_peasant_does_not_keep_repairing_a_reused_building_slot) {
    finishFixture_t fx;
    cfo_setup(&fx, CONSTRUCTION_HUMAN, "RecycleBuilding");
    cfo_reuse(fx.building, &fx);
    T_NULL(fx.worker->build);
    T_NULL(fx.worker->goalentity);
    T_EQ(G_GetCurrentOrderId(fx.worker), 0);
    fx.food_after = 10;
    cfo_verify(&fx, "CheckRemovedBuilding", level.events.write); /* Repair's FINISH has run the queue, as above */
}
#endif
