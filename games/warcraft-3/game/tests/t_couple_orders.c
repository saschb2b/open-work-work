#ifdef BZ_TESTS
/* #3079: how 1.29.2's Archer and Hippogryph pair up, and what scripts hear of it (tools/parity/probes/couple-orders.j,
 * couple-breaks.j). Each unit takes `coupletarget` and `smart` at the other and `coupleinstant`; the Hippogryph flies,
 * the Archer waits. The spell events come as the waiting begins and as the two meet, the Rider enters at the
 * Hippogryph's place, and both die without a killer. Ours refused the first and the last order, followed on `smart`,
 * raised no event and freed the two. The log is t_event_log.h's. A Peasant stands in for the Archer (p, and r for a
 * second one), a Grunt for the Hippogryph (q), a Footman for the Rider.
 * See docs/games/warcraft-3/hippogryph-couple.md. */
#include "t_utils.h"
#include "t_event_log.h"

#define CPO_ARCH MAKEFOURCC('h','p','e','a') // unit; the Archer's stand-in
#define CPO_HIPP MAKEFOURCC('o','g','r','u') // unit; the Hippogryph's
#define CPO_RIDE MAKEFOURCC('h','f','o','o') // unit; the Hippogryph Rider's
#define CPO_REHT MAKEFOURCC('R','e','h','t') // upgrade; Hippogryph Taming
#define CPO_FLIGHT 12 // frames; what the 400 units between a pair take at speed 400, and two to spare

static cstring_t const cpo_script =
    EVENT_LOG_JASS(
    "  if GetUnitTypeId(u) == 'hfoo' then\n"
    "    return \"rider\"\n"
    "  elseif GetUnitTypeId(u) == 'hpea' then\n"
    "    return \"archer\"\n"
    "  endif\n"
    "  return \"mount\"\n")
    "function main takes nothing returns nothing\n"
    "  set p = log_pick('hpea')\n"
    "  if p == null then\n"
    "    set p = log_pick('hfoo')\n"
    "  endif\n"
    "  set q = log_pick('ogru')\n"
    "  set r = log_pick('hpea')\n"
    "  call log_start()\n"
    "endfunction\n"
    /* The Archer calls. */
    "function cpo_call takes nothing returns nothing\n"
    "  call log_now(p, \"coupleinstant\")\n"
    "  call log_saw(\"p:coupleinstant p:coupleinstant>q q:coupletarget>p p:Hq p:Cq p:Eq \", \"coupleinstant\", \"coupletarget\")\n"
    "endfunction\n"
    "function cpo_smart takes nothing returns nothing\n"
    "  call log_at(p, \"smart\", q)\n"
    "  call log_saw(\"p:smart>q q:coupletarget>p p:Hq p:Cq p:Eq \", \"smart\", \"coupletarget\")\n"
    "endfunction\n"
    "function cpo_called_met takes nothing returns nothing\n"
    "  call log_saw(\"q:Hp q:Cp q:Ep rider:in p:N p:stop q:N q:dead0 p:dead0 \", \"\", \"\")\n"
    "  call BJassAssert(IsUnitHidden(p) and IsUnitHidden(q), \"hidden\")\n"
    "endfunction\n"
    "function cpo_call_turning takes nothing returns nothing\n"
    "  call log_now(p, \"coupleinstant\")\n"
    "  call log_saw(\"p:coupleinstant p:coupleinstant>q q:coupletarget>p \", \"coupleinstant\", \"coupletarget\")\n"
    "endfunction\n"
    "function cpo_turned takes nothing returns nothing\n"
    "  call log_saw(\"p:Hq p:Cq p:Eq \", \"coupleinstant\", \"coupletarget\")\n"
    "endfunction\n"
    /* The Hippogryph comes by itself. */
    "function cpo_come takes nothing returns nothing\n"
    "  call log_at(q, \"coupletarget\", p)\n"
    "  call log_saw(\"q:coupletarget>p \", \"\", \"coupletarget\")\n"
    "endfunction\n"
    "function cpo_come_smart takes nothing returns nothing\n"
    "  call log_at(q, \"smart\", p)\n"
    "  call log_saw(\"q:smart>p \", \"\", \"smart\")\n"
    "endfunction\n"
    "function cpo_come_now takes nothing returns nothing\n"
    "  call log_now(q, \"coupleinstant\")\n"
    "  call log_saw(\"q:coupleinstant q:coupleinstant>p \", \"\", \"coupleinstant\")\n"
    "endfunction\n"
    "function cpo_met takes nothing returns nothing\n"
    "  call log_saw(\"q:Hp q:Cp q:Ep rider:in q:N q:dead0 p:dead0 \", \"\", \"\")\n"
    "  call BJassAssert(IsUnitHidden(p) and IsUnitHidden(q), \"hidden\")\n"
    "endfunction\n"
    /* The Archer waits for one that nobody told. */
    "function cpo_wait takes nothing returns nothing\n"
    "  call log_at(p, \"coupletarget\", q)\n"
    "  call log_saw(\"p:coupletarget>q p:Hq p:Cq p:Eq \", \"coupletarget\", \"\")\n"
    "endfunction\n"
    "function cpo_waits takes nothing returns nothing\n"
    "  call BJassAssert(not IssueImmediateOrder(p, \"coupleinstant\"), \"coupleinstant refused\")\n"
    "  call log_saw(\"\", \"coupletarget\", \"\")\n"
    "endfunction\n"
    "function cpo_wait_stop takes nothing returns nothing\n"
    "  call log_now(p, \"stop\")\n"
    "  call log_saw(\"p:N p:stop \", \"\", \"\")\n"
    "endfunction\n"
    "function cpo_lose takes nothing returns nothing\n"
    "  call KillUnit(q)\n"
    "  call log_saw(\"q:dead0 \", \"coupletarget\", \"\")\n"
    "endfunction\n"
    /* A called pair is bound. */
    "function cpo_move takes nothing returns nothing\n"
    "  call IssuePointOrder(p, \"move\", 0.0, -300.0)\n"
    "  call log_saw(\"p:N p:stop q:stop p:move \", \"move\", \"\")\n"
    "endfunction\n"
    "function cpo_stop takes nothing returns nothing\n"
    "  call log_now(p, \"stop\")\n"
    "  call log_saw(\"p:N p:stop q:stop p:stop \", \"\", \"\")\n"
    "endfunction\n"
    "function cpo_mount_stop takes nothing returns nothing\n"
    "  call log_now(q, \"stop\")\n"
    "  call log_saw(\"p:N p:stop q:stop \", \"\", \"\")\n"
    "endfunction\n"
    "function cpo_mount_kill takes nothing returns nothing\n"
    "  call KillUnit(q)\n"
    "  call log_saw(\"p:N p:stop q:dead0 \", \"\", \"\")\n"
    "endfunction\n"
    "function cpo_mount_remove takes nothing returns nothing\n"
    "  call RemoveUnit(q)\n"
    "  set q = null\n"
    "endfunction\n"
    "function cpo_mount_gone takes nothing returns nothing\n"
    "  call log_saw(\"p:N p:stop \", \"\", \"\")\n"
    "endfunction\n"
    /* A trigger of the Hippogryph's cast kills the Archer it has come to. */
    "function cpo_slay takes nothing returns nothing\n"
    "  if GetTriggerUnit() == q then\n"
    "    call KillUnit(p)\n"
    "  endif\n"
    "endfunction\n"
    "function cpo_trap takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), ConvertPlayerUnitEvent(275), null)\n"
    "  call TriggerAddAction(t, function cpo_slay)\n"
    "  call cpo_come()\n"
    "endfunction\n"
    "function cpo_trapped takes nothing returns nothing\n"
    "  call log_saw(\"q:Hp p:dead0 q:Cp q:Ep q:N \", \"\", \"\")\n"
    "  call BJassAssert(not IsUnitHidden(q) and GetWidgetLife(q) > 0.0, \"the Hippogryph stays\")\n"
    "endfunction\n"
    /* A removed Archer tells of its cast's end and of no stop (what the Hippogryph tells is not measured). */
    "function cpo_remove takes nothing returns nothing\n"
    "  call RemoveUnit(p)\n"
    "  call log_saw(\"p:N \", \"\", \"coupletarget\")\n"
    "  set p = null\n"
    "endfunction\n"
    "function cpo_removed takes nothing returns nothing\n"
    "  call log_saw(\"\", \"\", \"\")\n"
    "endfunction\n"
    "function cpo_second takes nothing returns nothing\n"
    "  call log_at(r, \"smart\", q)\n"
    "  call log_saw(\"r:smart>q \", \"coupleinstant\", \"coupletarget\")\n"
    "endfunction\n"
    "function cpo_follow takes nothing returns nothing\n"
    "  call BJassAssert(not IssueImmediateOrder(p, \"coupleinstant\"), \"coupleinstant refused\")\n"
    "  call BJassAssert(not IssueTargetOrder(p, \"coupletarget\", q), \"coupletarget refused\")\n"
    "  call log_at(p, \"smart\", q)\n"
    "  call log_saw(\"p:smart>q \", \"smart\", \"\")\n"
    "endfunction\n"
    "function cpo_part takes nothing returns nothing\n"
    "  call log_now(p, \"decouple\")\n"
    "  call log_saw(\"p:decouple p:Hp p:Cp p:Ep archer:in mount:in p:N p:dead0 \", \"\", \"\")\n"
    "  call BJassAssert(IsUnitHidden(p), \"hidden\")\n"
    "endfunction\n";

/* Aco2, Aco3 and Adec as 1.29.2 authors them, with the stand-in types: the mount a Rider parts into flies. */
static char const cpo_abilities[] =
    "ID;PWXL;N;EBB;Y4;X11\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs\"\nC;Y1;X5;K\"Cost1\"\n"
    "C;Y1;X6;K\"Cool1\"\nC;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataB1\"\nC;Y1;X10;K\"UnitID1\"\n"
    "C;Y1;X11;K\"Rng1\"\n"
    "C;Y2;X1;K\"Aco2\"\nC;Y2;X2;K\"Acoi\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"vuln,invu\"\nC;Y2;X5;K\"0\"\n"
    "C;Y2;X6;K\"30\"\nC;Y2;X7;K\"900\"\nC;Y2;X8;K\"ogru\"\nC;Y2;X9;K\"0\"\nC;Y2;X10;K\"hfoo\"\nC;Y2;X11;K\"99999\"\n"
    "C;Y3;X1;K\"Aco3\"\nC;Y3;X2;K\"Acoi\"\nC;Y3;X3;K\"1\"\nC;Y3;X4;K\"vuln,invu\"\nC;Y3;X5;K\"0\"\n"
    "C;Y3;X6;K\"30\"\nC;Y3;X7;K\"900\"\nC;Y3;X8;K\"hpea\"\nC;Y3;X9;K\"1\"\nC;Y3;X10;K\"hfoo\"\nC;Y3;X11;K\"0\"\n"
    "C;Y4;X1;K\"Adec\"\nC;Y4;X2;K\"Adec\"\nC;Y4;X3;K\"1\"\nC;Y4;X4;K\"_\"\nC;Y4;X5;K\"0\"\n"
    "C;Y4;X6;K\"30\"\nC;Y4;X8;K\"hpea\"\nC;Y4;X9;K\"hgry\"\nE\n";

/* Hippogryph Taming as the level requirement of both. */
static char const cpo_research[] =
    "ID;PWXL;N;E\nB;X13;Y3;D0\n"
    "C;X1;Y1;K\"upgradeid\"\nC;X3;K\"maxlevel\"\nC;X10;K\"effect1\"\nC;X13;K\"code1\"\n"
    "C;X1;Y2;K\"Reht\"\nC;X3;K1\nC;X10;K\"rlev\"\nC;X13;K\"Aco2\"\n"
    "C;X1;Y3;K\"Reht\"\nC;X3;K1\nC;X10;K\"rlev\"\nC;X13;K\"Aco3\"\nE\n";

static UnitAbilities_t const cpo_arch = { .abilList = "Aco2" }, cpo_hipp = { .abilList = "Aco3" }, cpo_ride = { .abilList = "Adec" };

typedef struct {
    slkTestData_t *rows, *old;
    UnitData_t data; /* the pair's, with a death time of 3 s as all five stock types have */
    UnitWeapons_t weapons;
    edict_t *p, *q;
} cpoFix_t;

static edict_t *cpo_unit(cpoFix_t *fix, uint32_t class_id, float x, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->data.UnitAbilities = abilities;
    fix->data = *unit->data.UnitData, fix->data.death = 3.0f;
    unit->data.UnitData = &fix->data;
    unit->s.player = 0, unit->targtype = TARG_GROUND, unit->svflags |= SVF_MONSTER;
    unit->movetype = MOVETYPE_STEP, unit->collision = 16.0f, unit->unitinfo.MoveSpeed = 400.0f;
    unit->stand = unit_stand, unit->die = unit_die, unit->think = monster_think;
    unit->facing = unit->s.angle = 0;
    unit->health.value = unit->health.max_value = 300;
    unit->old_origin = unit->s.origin2;
    gi.LinkEntity(unit);
    unit_stand(unit);
    return unit;
}

static void cpo_begin(cpoFix_t *fix) {
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 2) g_edicts[i].client = &game.clients[i], game.clients[i].ps.number = (uint32_t)i;
    currentplayer = NULL;
    fix->rows = parse_slk_string(cpo_abilities), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig("[Adec]\nOrder=decouple\n"));
}

static void cpo_run_script(void) {
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(cpo_script));
}

/* An Archer facing its Hippogryph 400 away. */
static void cpo_pair(cpoFix_t *fix) {
    cpo_begin(fix);
    fix->p = cpo_unit(fix, CPO_ARCH, 0, &cpo_arch);
    fix->q = cpo_unit(fix, CPO_HIPP, 400, &cpo_hipp);
    cpo_run_script();
}

static void cpo_end(cpoFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities();
}

/* `order` gives the pair its order, `met` holds what the log has once the two have met. */
static void cpo_meet(cstring_t order, cstring_t met) {
    cpoFix_t fix;
    edict_t *rider = NULL;
    cpo_pair(&fix);
    event_log_call(order);
    event_log_frames(CPO_FLIGHT);
    event_log_call(met);
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == CPO_RIDE) rider = ent;
    T_NOT_NULL(rider);
    if (rider) {
        T_FEQ(Vector2_distance(&rider->s.origin2, &fix.q->s.origin2), 0.0f, 0.1f);
        T_FEQ(rider->facing, fix.q->facing, 0.01f);
    }
    T_FEQ(fix.q->s.origin2.x, 54.0f, 15.0f);
    T_ASSERT((fix.p->s.renderfx & RF_HIDDEN) && (fix.p->aiflags & AI_CORPSE_UNRAISABLE));
    event_log_frames(26);
    T_ASSERT(fix.p->inuse && fix.q->inuse && M_IsDead(fix.p) && M_IsDead(fix.q)); /* a handle reads a dead unit */
    event_log_frames(6);
    T_ASSERT(!fix.p->inuse && !fix.q->inuse);
    cpo_end(&fix);
}

TEST(wc3_couple_orders, the_archer_calls_its_hippogryph) { cpo_meet("cpo_call", "cpo_called_met"); }

TEST(wc3_couple_orders, a_smart_order_at_the_hippogryph_calls_it) { cpo_meet("cpo_smart", "cpo_called_met"); }

TEST(wc3_couple_orders, the_hippogryph_comes_for_coupletarget) { cpo_meet("cpo_come", "cpo_met"); }

TEST(wc3_couple_orders, the_hippogryph_comes_for_a_smart_order) { cpo_meet("cpo_come_smart", "cpo_met"); }

TEST(wc3_couple_orders, the_hippogryph_comes_for_coupleinstant) { cpo_meet("cpo_come_now", "cpo_met"); }

/* `coupletarget` tells the Hippogryph nothing: the Archer waits until it gets another order. */
TEST(wc3_couple_orders, the_archers_coupletarget_waits_for_ever) {
    cpoFix_t fix;
    cpo_pair(&fix);
    event_log_call("cpo_wait");
    event_log_frames(20);
    event_log_call("cpo_waits");
    event_log_call("cpo_wait_stop");
    event_log_call("cpo_wait");
    event_log_call("cpo_lose");
    event_log_frames(40);
    T_EQ(G_GetCurrentOrderId(fix.p), G_OrderId("coupletarget"));
    cpo_end(&fix);
}

/* A called pair ends together, whichever of the two ends it. */
TEST(wc3_couple_orders, a_called_pair_is_bound) {
    static cstring_t const ends[] = { "cpo_move", "cpo_stop", "cpo_mount_stop", "cpo_mount_kill" };
    FOR_LOOP(i, sizeof(ends) / sizeof(*ends)) {
        cpoFix_t fix;
        cpo_pair(&fix);
        event_log_call("cpo_call");
        event_log_frames(2);
        event_log_call(ends[i]);
        T_ASSERT(!S_CoupleActive(fix.p) && !S_CoupleActive(fix.q));
        T_ASSERT(!G_GetCouple(fix.p) && !G_GetCouple(fix.q));
        cpo_end(&fix);
    }
}

TEST(wc3_couple_orders, a_removed_hippogryph_ends_the_wait) {
    cpoFix_t fix;
    cpo_pair(&fix);
    event_log_call("cpo_call");
    event_log_call("cpo_mount_remove");
    event_log_frames(2);
    event_log_call("cpo_mount_gone");
    T_ASSERT(!S_CoupleActive(fix.p));
    cpo_end(&fix);
}

/* No Rider comes of an Archer that is dead or gone by the time the two meet. */
TEST(wc3_couple_orders, a_lost_archer_makes_no_rider) {
    static cstring_t const ways[][2] = { { "cpo_trap", "cpo_trapped" }, { "cpo_call", "cpo_removed" } };
    FOR_LOOP(i, 2) {
        cpoFix_t fix;
        cpo_pair(&fix);
        event_log_call(ways[i][0]);
        event_log_frames(2);
        if (i) event_log_call("cpo_remove");
        event_log_frames(CPO_FLIGHT);
        event_log_call(ways[i][1]);
        T_ASSERT(!S_CoupleActive(fix.q) && !S_WorkCastActive(fix.q) && !M_IsDead(fix.q));
        FILTER_EDICTS(ent, ent->inuse) T_NE(ent->class_id, CPO_RIDE);
        cpo_end(&fix);
    }
}

/* A Hippogryph on its way to one Archer comes to no other: the second one only follows it. */
TEST(wc3_couple_orders, a_second_archer_only_follows) {
    cpoFix_t fix;
    cpo_begin(&fix);
    fix.p = cpo_unit(&fix, CPO_ARCH, 0, &cpo_arch);
    fix.q = cpo_unit(&fix, CPO_HIPP, 400, &cpo_hipp);
    edict_t *second = cpo_unit(&fix, CPO_ARCH, 800, &cpo_arch);
    cpo_run_script();
    event_log_call("cpo_call");
    event_log_call("cpo_second");
    T_ASSERT(!S_CoupleActive(second) && S_CoupleActive(fix.p));
    cpo_end(&fix);
}

/* The Archer turns to the one it calls before its spell events come. */
TEST(wc3_couple_orders, the_archer_turns_first) {
    cpoFix_t fix;
    cpo_pair(&fix);
    fix.p->unitinfo.TurnSpeed = 1.0f, fix.p->facing = fix.p->s.angle = (float)M_PI;
    event_log_call("cpo_call_turning");
    event_log_frames(6);
    event_log_call("cpo_turned");
    cpo_end(&fix);
}

/* Without Hippogryph Taming `smart` is a follow and the other two orders are refused. */
TEST(wc3_couple_orders, without_the_research_a_smart_order_follows) {
    UnitBalance_t const balance = { .upgrades = "Reht" };
    slkTestData_t *rows = parse_slk_string(cpo_research), *old = G_SetSLKRows("UpgradeData", rows);
    cpoFix_t fix;
    cpo_pair(&fix);
    ((AbilityData_t *)G_AbilityData(MAKEFOURCC('A','c','o','2')))->checkDep = true;
    ((AbilityData_t *)G_AbilityData(MAKEFOURCC('A','c','o','3')))->checkDep = true;
    fix.p->data.UnitBalance = fix.q->data.UnitBalance = &balance;
    G_SetPlayerTechMaxAllowed(&game.clients[0], CPO_REHT, 1);
    G_SetPlayerTechResearched(&game.clients[0], CPO_REHT, 0);
    event_log_call("cpo_follow");
    T_ASSERT(!S_CoupleActive(fix.p) && !S_CoupleActive(fix.q));
    G_SetSLKRows("UpgradeData", old);
    free_slk_rows(rows);
    cpo_end(&fix);
}

/* The Archer and the Hippogryph a Rider parts into stand where it flew. */
TEST(wc3_couple_orders, a_rider_parts_inside_its_order) {
    cpoFix_t fix;
    uint32_t found = 0;
    cpo_begin(&fix);
    fix.p = cpo_unit(&fix, CPO_RIDE, 100, &cpo_ride);
    fix.p->aiflags |= AI_FLYING, fix.p->facing = fix.p->s.angle = 1.0f;
    fix.weapons = *fix.p->data.UnitWeapons, fix.weapons.castPoint = 0.3f, fix.weapons.castBackSwing = 0.51f;
    fix.p->data.UnitWeapons = &fix.weapons;
    cpo_run_script();
    event_log_call("cpo_part");
    FILTER_EDICTS(ent, ent->inuse && (ent->class_id == CPO_ARCH || ent->class_id == MAKEFOURCC('h','g','r','y'))) {
        T_FEQ(ent->s.origin2.x, 100.0f, 0.1f);
        T_FEQ(ent->s.origin2.y, 0.0f, 0.1f);
        T_FEQ(ent->facing, 1.0f, 0.01f);
        found++;
    }
    T_EQ(found, 2);
    T_ASSERT(M_IsDead(fix.p));
    cpo_end(&fix);
}

/* Both sides of a pair on its way are kept in a save. */
TEST(wc3_couple_orders, a_pair_on_its_way_survives_a_save) {
    cstring_t const filename = Test_TempPath("couple-orders.bin");
    cpoFix_t fix;
    cpo_pair(&fix);
    event_log_call("cpo_call");
    event_log_frames(2);
    T_ASSERT(WriteGame(filename));
    G_FreeCouple(fix.p), G_FreeCouple(fix.q);
    T_ASSERT(ReadGame(filename));
    remove(filename);
    fix.p->data.UnitAbilities = &cpo_arch, fix.q->data.UnitAbilities = &cpo_hipp; /* a load binds the types' own rows */
    T_EQ((int)S_CoupleResult(fix.p), (int)CPO_RIDE);
    event_log_frames(CPO_FLIGHT);
    event_log_call("cpo_called_met");
    cpo_end(&fix);
}

#endif
