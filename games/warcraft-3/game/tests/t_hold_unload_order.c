#ifdef BZ_TESTS
/* #3286: a script's "unload" at one unit in a hold, and a click on its icon in the info panel. 1.29.2, measured with
 * tools/parity/probes/hold-unload-order.j and input-cargo-slot.j: the order is over inside the call, a Burrow's as much as
 * a Zeppelin's, and the unit is out a step later, whatever the holder does by then, but for a `stop`. Several units leave
 * the hold's Dur apart, 0.5 s from a Zeppelin and at once from a Burrow. A click raises the same event at the unit and
 * leaves the holder's own order alone. Ours refused a Burrow's order, let only the last unit named out and raised nothing
 * for a click.
 * The script logs each order event of the holder (h) and its two passengers (0 and 1): who, the order, "@" and whom it
 * names, and after the slash the order the unit reads as its current one. A frame that raised something begins with its
 * number since the last order and a bar. See docs/games/warcraft-3/transport-script-orders.md. */
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "../units/script_order.h"
#include "jass/jass.h"

#define HUO_BURROW MAKEFOURCC('o','t','r','b')
#define HUO_ZEP MAKEFOURCC('n','z','e','p')
#define HUO_X 512.0f // world x; the holder's place, well inside the test world
#define HUO_Y 512.0f // world y; the holder's place

#define HUO_ROW(y, alias, code, rng, a, dur) \
    "C;X1;Y" #y ";K\"" alias "\"\nC;X2;K\"" code "\"\nC;X3;K\"ground,air,player,friend,vuln,invu\"\nC;X4;K" #rng \
    "\nC;X5;K" #a "\nC;X6;K" #dur "\n"
static char const huo_abilities[] =
    "ID;PWXL;N;E\nC;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Rng1\"\nC;X5;K\"DataA1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"DataB1\"\nC;X8;K\"Area1\"\nC;X9;K\"UnitID1\"\n"
    HUO_ROW(2, "Abun", "Abun", 120, 4, 0) HUO_ROW(3, "Sch3", "Acar", 160, 8, 0.5) HUO_ROW(4, "Aloa", "Aloa", 80, 0, 0)
    HUO_ROW(5, "Adro", "Adro", 80, 0, 0) HUO_ROW(6, "Astd", "Astd", 0, 0, 0)
    HUO_ROW(7, "Abtl", "Abtl", 0, 0, 0) "C;X7;K1\nC;X8;K2000\nC;X9;K\"opeo\"\nE\n";

static char const huo_script[] =
    "globals\n unit h = null\n unit u0 = null\n unit u1 = null\n unit foe = null\n string told = \"\"\nendglobals\n"
    "function who takes unit u returns string\n"
    " if u == h then\n  return \"h\"\n elseif u == u0 then\n  return \"0\"\n elseif u == u1 then\n  return \"1\"\n endif\n"
    " return \"foe\"\n"
    "endfunction\n"
    "function name takes integer id returns string\n"
    " if id == 0 then\n  return \"none\"\n endif\n return OrderId2String(id)\n"
    "endfunction\n"
    "function on_order takes nothing returns nothing\n"
    " local string s = \" \" + who(GetTriggerUnit()) + \":\" + name(GetIssuedOrderId())\n"
    " if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then\n"
    "  set s = s + \"@\" + who(GetOrderTargetUnit())\n endif\n"
    " set told = told + s + \"/\" + name(GetUnitCurrentOrder(GetTriggerUnit()))\n"
    "endfunction\n"
    "function back takes boolean ok returns nothing\n"
    " if ok then\n  set told = told + \" yes/\"\n else\n  set told = told + \" no/\"\n endif\n"
    " set told = told + name(GetUnitCurrentOrder(h))\n"
    "endfunction\n"
    "function out0 takes nothing returns nothing\n call back(IssueTargetOrder(h, \"unload\", u0))\nendfunction\n"
    "function out1 takes nothing returns nothing\n call back(IssueTargetOrder(h, \"unload\", u1))\nendfunction\n"
    "function stop takes nothing returns nothing\n call back(IssueImmediateOrder(h, \"stop\"))\nendfunction\n"
    "function move takes nothing returns nothing\n call back(IssuePointOrder(h, \"move\", 1012.0, 512.0))\nendfunction\n"
    "function attack takes nothing returns nothing\n call back(IssueTargetOrder(h, \"attack\", foe))\nendfunction\n"
    "function down takes nothing returns nothing\n call back(IssueImmediateOrder(h, \"standdown\"))\nendfunction\n"
    "function battle takes nothing returns nothing\n call back(IssueImmediateOrder(h, \"battlestations\"))\nendfunction\n"
    "function kill takes nothing returns nothing\n call KillUnit(h)\nendfunction\n"
    "function pause takes nothing returns nothing\n call PauseUnit(h, true)\nendfunction\n"
    "function unpause takes nothing returns nothing\n call PauseUnit(h, false)\nendfunction\n"
    "function show takes nothing returns nothing\n call SetPlayerName(Player(0), told)\n set told = \"\"\nendfunction\n"
    "function meet takes unit a, unit b, unit c, unit d returns nothing\n"
    " set h = a\n set u0 = b\n set u1 = c\n set foe = d\n"
    "endfunction\n"
    "function on takes playerunitevent e returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)\n call TriggerAddAction(t, function on_order)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " call on(EVENT_PLAYER_UNIT_ISSUED_ORDER)\n call on(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER)\n"
    " call on(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER)\n"
    "endfunction\n";

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *holder, *unit[2], *foe;
    char log[1024];
    uint32_t frame; /* since the last order */
} huoFix_t;

static edict_t *huo_unit(uint32_t type, float dx, uint32_t player, UnitAbilities_t const *abilities) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1, .castBackSwing = 0.51f };
    edict_t *unit = alloc_test_unit(type, HUO_X + dx, HUO_Y);
    unit->data.UnitAbilities = abilities, unit->data.UnitWeapons = &weapons;
    unit->s.player = player, unit->targtype = TARG_GROUND, unit->svflags |= SVF_MONSTER;
    unit->movetype = MOVETYPE_STEP, unit->collision = 16.0f, unit->animation_speed = 1.0f;
    unit->stand = unit_stand, unit->die = unit_die, unit->think = monster_think;
    unit->health.value = unit->health.max_value = 600.0f;
    unit->unitinfo.MoveSpeed = 270;
    unit->unit_state->attack1 = unit->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    gi.LinkEntity(unit);
    unit_stand(unit);
    return unit;
}

static void huo_call(cstring_t name) {
    jass_callbyname(level.vm, name, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_hold_unload_order: %s: %s\n", name, jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    G_RunEventsNow();
}

/* Runs the script's function `name`, if any, and takes over what the script told since, with the frame's number in front
 * when frames ran. */
static void huo_do(huoFix_t *fix, cstring_t name) {
    size_t const used = strlen(fix->log);
    if (name) huo_call(name);
    huo_call("show");
    cstring_t const told = game.clients[0].jass.name;
    if (!*told) return;
    if (fix->frame) snprintf(fix->log + used, sizeof(fix->log) - used, "%s%u|%s", used ? " " : "", (unsigned)fix->frame, told);
    else snprintf(fix->log + used, sizeof(fix->log) - used, "%s", told + !used);
}

/* Player 0's holder of `type` with both units aboard, an enemy of its beside it. A Burrow's shots reach it. */
static void huo_begin(huoFix_t *fix, uint32_t type) {
    static UnitAbilities_t const burrow = { .abilList = "Abun,Abtl,Astd" }, zep = { .abilList = "Sch3,Aloa,Adro" };
    static UnitAbilities_t const none = { .abilList = "_" };
    gameClient_t *const owner = &game.clients[0];
    memset(fix, 0, sizeof(*fix));
    reset_test_state();
    reset_entities();
    setup_test_world();
    level.time = 5000;
    g_edicts[0].client = owner, owner->ps.number = 0;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    fix->rows = parse_slk_string(huo_abilities), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    fix->holder = huo_unit(type, 0.0f, 0, type == HUO_BURROW ? &burrow : &zep);
    FOR_LOOP(i, 2) {
        fix->unit[i] = huo_unit(MAKEFOURCC('o','p','e','o'), 40.0f + 40.0f * i, 0, &none);
        T_ASSERT(S_CargoTryLoad(fix->holder, fix->unit[i]));
    }
    fix->foe = huo_unit(MAKEFOURCC('h','f','o','o'), -300.0f, 1, &none);
    if (type == HUO_BURROW) {
        fix->holder->aiflags |= AI_IMMOBILE;
        fix->holder->runtime.acquisition_range = 700.0f;
        fix->holder->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_PIERCE, .weapon = WPN_INSTANT, .damageBase = 1.0f, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 2.0f, .damagePoint = 0.1f, .range = 700.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    }
    level.events.read = level.events.write;
    level.started = level.scriptsStarted = true; /* the frames run the world and its events, so a script must be there */
    T_ASSERT(run_test_jass_reforged(huo_script));
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "meet"));
    edict_t *const cast[] = { fix->holder, fix->unit[0], fix->unit[1], fix->foe };
    FOR_LOOP(i, 4) jass_pushlighthandle(level.vm, cast[i], "unit");
    jass_call(level.vm, 4);
}

static void huo_end(huoFix_t *fix) {
    reset_entities();
    G_SetSLKRows("AbilityData", fix->old), free_slk_rows(fix->rows);
}

/* The script's orders `names`, given in one call; the frames count from here. */
static void huo_give(huoFix_t *fix, cstring_t const *names) {
    fix->frame = 0;
    for (; *names; names++) huo_do(fix, *names);
}
#define HUO_GIVE(fix, ...) huo_give(fix, (cstring_t const[]){ __VA_ARGS__, NULL })

static void huo_run(huoFix_t *fix, uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME, level.framenum++;
        fix->frame++;
        globals.RunFrame();
        huo_do(fix, NULL);
    }
}

/* The log so far, and a new one from here on. */
static cstring_t huo_log(huoFix_t *fix) {
    static char out[sizeof(fix->log)];
    snprintf(out, sizeof(out), "%s", fix->log);
    fix->log[0] = 0;
    return out;
}

static bool huo_aboard(huoFix_t const *fix, uint32_t i) { return S_CargoTransportForUnit(fix->unit[i]) == fix->holder; }

#define HUO_OUT0 "h:unload@0/unload yes/none" // the log; an accepted order at the first unit, over inside the call
#define HUO_OUT1 "h:unload@1/unload yes/none" // the log; the same at the second

/* The order's event reads it, the call returns with none, and a step later the Peon has its `stop` and is out. */
TEST(wc3_hold_unload_order, a_burrow_lets_out_the_peon_a_script_names) {
    huoFix_t fix;
    huo_begin(&fix, HUO_BURROW);
    HUO_GIVE(&fix, "out0");
    T_STREQ(huo_log(&fix), HUO_OUT0);
    T_ASSERT(huo_aboard(&fix, 0));
    huo_run(&fix, 1);
    T_STREQ(huo_log(&fix), "1| 0:stop/stop");
    T_ASSERT(!huo_aboard(&fix, 0) && huo_aboard(&fix, 1));
    T_ASSERT(!(fix.unit[0]->s.renderfx & RF_HIDDEN));
    T_EQ(G_ScriptCurrentOrderId(fix.unit[0]), 0u);
    huo_run(&fix, 20);
    T_STREQ(huo_log(&fix), "");
    T_ASSERT(huo_aboard(&fix, 1));
    huo_end(&fix);
}

/* The `stop` is read whatever the unit does in the same frame: one whose slot comes after its thinker's stood anew there,
 * which ended the order before the event ran, as for a Wisp let out of a mine by a click. */
TEST(wc3_hold_unload_order, a_unit_that_stands_anew_as_it_leaves_reads_its_stop) {
    static animation_t anim = { .name = "stand", .interval = { 0, 600 } };
    static UnitAbilities_t const none = { .abilList = "_" };
    huoFix_t fix;
    huo_begin(&fix, HUO_ZEP);
    edict_t *last = huo_unit(MAKEFOURCC('o','p','e','o'), 120.0f, 0, &none);
    G_FreeEdict(fix.foe); /* the slot before it, for the thinker once a second has passed */
    huo_run(&fix, 12);
    T_ASSERT(S_CargoTryLoad(fix.holder, last));
    (void)huo_log(&fix);
    last->animation = &anim, last->s.frame = anim.interval[1] - 1;
    T_ASSERT(G_ScriptTargetOrder(fix.holder, G_OrderId("unload"), last));
    fix.frame = 0;
    huo_run(&fix, 1);
    T_ASSERT(!S_CargoTransportForUnit(last));
    T_ASSERT(strstr(huo_log(&fix), " foe:stop/stop")); /* the script's name for any other unit */
    huo_end(&fix);
}

/* An attack the Burrow was ordered to make ends with the order, and it attacks nobody by itself; one it took on itself
 * goes on. An attack ordered right after goes on too, and the Peon still leaves. */
TEST(wc3_hold_unload_order, the_order_ends_an_ordered_attack) {
    huoFix_t fix;
    huo_begin(&fix, HUO_BURROW);
    HUO_GIVE(&fix, "attack");
    huo_run(&fix, 5);
    T_ASSERT(fix.holder->currentmove && fix.holder->currentmove->proc == CAbilityAttack);
    (void)huo_log(&fix);
    HUO_GIVE(&fix, "out0");
    T_STREQ(huo_log(&fix), HUO_OUT0);
    huo_run(&fix, 40);
    T_ASSERT(!huo_aboard(&fix, 0));
    T_ASSERT(fix.holder->currentmove && fix.holder->currentmove->proc != CAbilityAttack);
    huo_end(&fix);
    huo_begin(&fix, HUO_BURROW);
    huo_run(&fix, 20);
    T_ASSERT(fix.holder->currentmove && fix.holder->currentmove->proc == CAbilityAttack);
    HUO_GIVE(&fix, "out0");
    huo_run(&fix, 20);
    T_ASSERT(fix.holder->currentmove && fix.holder->currentmove->proc == CAbilityAttack);
    huo_end(&fix);
    huo_begin(&fix, HUO_BURROW);
    HUO_GIVE(&fix, "out0", "attack");
    T_STREQ(huo_log(&fix), HUO_OUT0 " h:attack@foe/attack yes/attack");
    huo_run(&fix, 5);
    T_STREQ(huo_log(&fix), "1| 0:stop/stop");
    T_ASSERT(!huo_aboard(&fix, 0));
    T_EQ(G_ScriptCurrentOrderId(fix.holder), G_OrderId("attack"));
    huo_end(&fix);
}

/* Two units named in one call both leave: at once from a Burrow, whose hold has no Dur, and 0.5 s apart from a Zeppelin,
 * the first one named first. Only the last one named left. */
TEST(wc3_hold_unload_order, every_unit_named_leaves_the_holds_dur_apart) {
    huoFix_t fix;
    huo_begin(&fix, HUO_BURROW);
    HUO_GIVE(&fix, "out1", "out0");
    huo_run(&fix, 1);
    T_STREQ(huo_log(&fix), HUO_OUT1 " " HUO_OUT0 " 1| 1:stop/stop 0:stop/stop");
    T_EQ(G_GetCargo(fix.holder)->count, 0u);
    huo_end(&fix);
    huo_begin(&fix, HUO_ZEP);
    HUO_GIVE(&fix, "out1", "out0");
    huo_run(&fix, 1);
    T_STREQ(huo_log(&fix), HUO_OUT1 " " HUO_OUT0 " 1| 1:stop/stop");
    T_ASSERT(huo_aboard(&fix, 0));
    huo_run(&fix, 3);
    T_STREQ(huo_log(&fix), "");
    huo_run(&fix, 1); /* 1.29.2's came 0.01 and 0.51 s after the order */
    T_STREQ(huo_log(&fix), "5| 0:stop/stop");
    T_ASSERT(!huo_aboard(&fix, 0));
    huo_end(&fix);
}

/* The wait is between two that are due. A second order given once the first unit is out lets the next out at once. */
TEST(wc3_hold_unload_order, a_later_order_does_not_wait) {
    huoFix_t fix;
    huo_begin(&fix, HUO_ZEP);
    HUO_GIVE(&fix, "out0");
    huo_run(&fix, 3);
    T_STREQ(huo_log(&fix), HUO_OUT0 " 1| 0:stop/stop");
    HUO_GIVE(&fix, "out1");
    huo_run(&fix, 1);
    T_STREQ(huo_log(&fix), HUO_OUT1 " 1| 1:stop/stop");
    huo_end(&fix);
}

/* A move goes on while they leave, each at the Zeppelin's place of that moment; a `stop` keeps them aboard. */
TEST(wc3_hold_unload_order, a_move_lets_them_leave_and_a_stop_does_not) {
    huoFix_t fix;
    huo_begin(&fix, HUO_ZEP);
    HUO_GIVE(&fix, "out0", "out1", "move");
    T_STREQ(huo_log(&fix), HUO_OUT0 " " HUO_OUT1 " h:move/move yes/move");
    huo_run(&fix, 10);
    T_STREQ(huo_log(&fix), "1| 0:stop/stop 5| 1:stop/stop");
    T_EQ(G_ScriptCurrentOrderId(fix.holder), G_OrderId("move"));
    T_ASSERT(fix.unit[1]->s.origin2.x > fix.unit[0]->s.origin2.x + 60.0f);
    huo_end(&fix);
    huo_begin(&fix, HUO_ZEP);
    HUO_GIVE(&fix, "out0", "out1", "stop");
    T_STREQ(huo_log(&fix), HUO_OUT0 " " HUO_OUT1 " h:stop/stop yes/none");
    huo_run(&fix, 20);
    T_STREQ(huo_log(&fix), "");
    T_ASSERT(huo_aboard(&fix, 0) && huo_aboard(&fix, 1));
    huo_end(&fix);
}

/* PauseUnit keeps the units still waiting in a Zeppelin aboard, past the unpause too. A Burrow's leave all the same
 * (hold-unload-pause.j), but not after a `stop`. */
TEST(wc3_hold_unload_order, a_pause_keeps_a_zeppelins_units_aboard) {
    huoFix_t fix;
    huo_begin(&fix, HUO_ZEP);
    HUO_GIVE(&fix, "out0", "out1");
    huo_run(&fix, 2);
    huo_do(&fix, "pause");
    huo_run(&fix, 10);
    huo_do(&fix, "unpause");
    huo_run(&fix, 10);
    T_ASSERT(!huo_aboard(&fix, 0) && huo_aboard(&fix, 1));
    HUO_GIVE(&fix, "out1");
    huo_run(&fix, 1);
    T_ASSERT(!huo_aboard(&fix, 1));
    huo_end(&fix);
    huo_begin(&fix, HUO_BURROW);
    HUO_GIVE(&fix, "out0", "out1", "pause");
    huo_run(&fix, 1);
    T_EQ(G_GetCargo(fix.holder)->count, 0u);
    huo_end(&fix);
    huo_begin(&fix, HUO_BURROW);
    HUO_GIVE(&fix, "out0", "out1", "stop");
    huo_run(&fix, 10);
    T_EQ(G_GetCargo(fix.holder)->count, 2u);
    huo_end(&fix);
}

/* A second order at the same unit before it is out is refused and raises nothing. */
TEST(wc3_hold_unload_order, a_unit_on_its_way_out_is_refused) {
    huoFix_t fix;
    huo_begin(&fix, HUO_ZEP);
    HUO_GIVE(&fix, "out0", "out0");
    T_STREQ(huo_log(&fix), HUO_OUT0 " no/none");
    huo_run(&fix, 10);
    T_STREQ(huo_log(&fix), "1| 0:stop/stop");
    huo_end(&fix);
}

/* What empties the hold first takes the waiting units along, with the events it gives any unit: Stand Down a `stop` for
 * one on its way out and two for the others, the holder's death one each. */
TEST(wc3_hold_unload_order, a_hold_emptied_first_lets_nobody_out_twice) {
    huoFix_t fix;
    huo_begin(&fix, HUO_BURROW);
    HUO_GIVE(&fix, "out0", "down");
    T_STREQ(huo_log(&fix), HUO_OUT0 " h:standdown/standdown 0:stop/stop 1:stop/stop 1:stop/stop yes/standdown");
    T_EQ(G_GetCargo(fix.holder)->count, 0u);
    huo_run(&fix, 10);
    T_STREQ(huo_log(&fix), "");
    huo_end(&fix);
    huo_begin(&fix, HUO_ZEP);
    HUO_GIVE(&fix, "out0", "out1", "kill");
    huo_run(&fix, 10);
    cstring_t const log = huo_log(&fix);
    T_ASSERT(strstr(log, "0:stop/stop") && strstr(log, "1:stop/stop"));
    T_ASSERT(!strstr(strstr(log, "0:stop/stop") + 1, "0:stop/stop"));
    huo_end(&fix);
}

/* Battle Stations gives each Peon a `stop` and a `board`; the first read the second's order (burrow-spell-events.j). */
TEST(wc3_hold_unload_order, a_peon_called_in_reads_its_stop_first) {
    huoFix_t fix;
    huo_begin(&fix, HUO_BURROW);
    HUO_GIVE(&fix, "down");
    huo_run(&fix, 20);
    (void)huo_log(&fix);
    HUO_GIVE(&fix, "battle");
    cstring_t const log = huo_log(&fix);
    T_ASSERT(strstr(log, " 0:stop/stop 0:board@h/board"));
    T_ASSERT(strstr(log, " 1:stop/stop 1:board@h/board"));
    huo_end(&fix);
}

/* A click on the first icon: the event names the unit, the holder reads and keeps its own order. */
TEST(wc3_hold_unload_order, a_click_on_the_icon_keeps_the_holders_order) {
    huoFix_t fix;
    huo_begin(&fix, HUO_ZEP);
    HUO_GIVE(&fix, "move");
    (void)huo_log(&fix);
    G_SelectEntity(g_edicts[0].client, fix.holder);
    FOR_LOOP(i, 2) G_ClientCommand(&g_edicts[0], 2, (cstring_t[]){ "cargounload", "0" }); /* the second finds it leaving */
    G_RunEventsNow();
    fix.frame = 0;
    huo_do(&fix, NULL);
    T_STREQ(huo_log(&fix), "h:unload@0/move");
    huo_run(&fix, 2);
    T_STREQ(huo_log(&fix), "1| 0:stop/stop");
    T_EQ(G_ScriptCurrentOrderId(fix.holder), G_OrderId("move"));
    T_ASSERT(!huo_aboard(&fix, 0) && huo_aboard(&fix, 1));
    huo_end(&fix);
}

/* A saved game keeps who is on the way out, and when. */
TEST(wc3_hold_unload_order, a_save_keeps_the_units_on_their_way_out) {
    cstring_t const path = Test_TempPath("hold-unload-order.bin");
    huoFix_t fix;
    huo_begin(&fix, HUO_ZEP);
    HUO_GIVE(&fix, "out0", "out1");
    huo_run(&fix, 2);
    T_ASSERT(WriteGame(path));
    HUO_GIVE(&fix, "stop");
    T_ASSERT(ReadGame(path));
    remove(path);
    T_ASSERT(huo_aboard(&fix, 1));
    FOR_LOOP(i, 2) level.time += FRAMETIME, globals.RunFrame();
    T_ASSERT(huo_aboard(&fix, 1));
    level.time += FRAMETIME, globals.RunFrame();
    T_ASSERT(!huo_aboard(&fix, 1));
    huo_end(&fix);
}

#undef HUO_ROW
#endif
