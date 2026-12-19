#ifdef BZ_TESTS

/* An attack at a unit inside the attacker's minimum range or of a kind no weapon of it hits (#3082, #3083). 1.29.2,
 * tools/parity/probes/attack-misfit.j, dead-zone.j, min-windup.j, ground-near.j and input-misfit.j: a script's order goes
 * to the unit's place, a player's click names the reason and walks up to it, a target that comes too near ends the
 * attack after the shot that has begun, and nobody steps back to fire. Ours backed off and shot, and refused the click
 * without a word. */

#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"
#include "shared/test.h"
#include "t_utils.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

/* nmer stands for a Mortar Team, hpea for a Siege Engine (buildings only), nzep for a Flying Machine (air only) and
 * Hpal for a Sorceress (a Magic attack): the fixture gives those types a speed. */
static char const atm_weapons[] =
    "ID;PWXL;N;EBB;Y6;X13\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
    "C;Y1;X10;K\"dmgpt1\"\nC;Y1;X11;K\"backSw1\"\nC;Y1;X12;K\"minRange\"\nC;Y1;X13;K\"dice1\"\n"
    "C;Y2;X1;K\"nmer\"\nC;Y2;X2;K1\nC;Y2;X3;K\"ground,structure,debris,tree,wall,item,ward\"\nC;Y2;X4;K\"siege\"\n"
    "C;Y2;X5;K\"artillery\"\nC;Y2;X6;K2\nC;Y2;X7;K1150\nC;Y2;X8;K3.5\nC;Y2;X9;K1150\nC;Y2;X10;K1\nC;Y2;X11;K1.1\n"
    "C;Y2;X12;K250\nC;Y2;X13;K1\n"
    "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K1\nC;Y3;X3;K\"ground,structure,debris,item,ward\"\nC;Y3;X4;K\"normal\"\n"
    "C;Y3;X5;K\"normal\"\nC;Y3;X6;K2\nC;Y3;X7;K90\nC;Y3;X8;K1.35\nC;Y3;X9;K500\nC;Y3;X10;K0.5\nC;Y3;X11;K0.5\n"
    "C;Y3;X12;K0\nC;Y3;X13;K1\n"
    "C;Y4;X1;K\"hpea\"\nC;Y4;X2;K1\nC;Y4;X3;K\"structure,debris,wall\"\nC;Y4;X4;K\"siege\"\n"
    "C;Y4;X5;K\"normal\"\nC;Y4;X6;K2\nC;Y4;X7;K192\nC;Y4;X8;K2.1\nC;Y4;X9;K500\nC;Y4;X10;K0.5\nC;Y4;X11;K0.5\n"
    "C;Y4;X12;K0\nC;Y4;X13;K1\n"
    "C;Y5;X1;K\"nzep\"\nC;Y5;X2;K1\nC;Y5;X3;K\"air\"\nC;Y5;X4;K\"pierce\"\n"
    "C;Y5;X5;K\"instant\"\nC;Y5;X6;K2\nC;Y5;X7;K500\nC;Y5;X8;K2\nC;Y5;X9;K600\nC;Y5;X10;K0.5\nC;Y5;X11;K0.5\n"
    "C;Y5;X12;K0\nC;Y5;X13;K1\n"
    "C;Y6;X1;K\"Hpal\"\nC;Y6;X2;K1\nC;Y6;X3;K\"air,ground,structure,debris,item,ward\"\nC;Y6;X4;K\"magic\"\n"
    "C;Y6;X5;K\"missile\"\nC;Y6;X6;K2\nC;Y6;X7;K600\nC;Y6;X8;K1.7\nC;Y6;X9;K600\nC;Y6;X10;K0.5\nC;Y6;X11;K0.5\n"
    "C;Y6;X12;K0\nC;Y6;X13;K1\nE\n";
static char const atm_data[] =
    "ID;PWXL;N;EBB;Y8;X6\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\nC;Y1;X4;K\"propWin\"\nC;Y1;X5;K\"turnRate\"\n"
    "C;Y1;X6;K\"canFlee\"\n"
    "C;Y2;X1;K\"nmer\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\nC;Y2;X4;K60\nC;Y2;X5;K0.6\nC;Y2;X6;K1\n"
    "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\nC;Y3;X4;K60\nC;Y3;X5;K0.6\nC;Y3;X6;K1\n"
    "C;Y4;X1;K\"hpea\"\nC;Y4;X2;K\"ground\"\nC;Y4;X3;K\"foot\"\nC;Y4;X4;K60\nC;Y4;X5;K0.6\nC;Y4;X6;K1\n"
    "C;Y5;X1;K\"nzep\"\nC;Y5;X2;K\"air\"\nC;Y5;X3;K\"fly\"\nC;Y5;X4;K60\nC;Y5;X5;K0.6\nC;Y5;X6;K1\n"
    "C;Y6;X1;K\"hgry\"\nC;Y6;X2;K\"air\"\nC;Y6;X3;K\"fly\"\n"
    "C;Y7;X1;K\"Hpal\"\nC;Y7;X2;K\"ground\"\nC;Y7;X3;K\"foot\"\nC;Y7;X4;K60\nC;Y7;X5;K0.6\nC;Y7;X6;K1\n"
    "C;Y8;X1;K\"hhou\"\nC;Y8;X2;K\"structure\"\nE\n";

/* A unit of player 0 at the origin, its target east of it, the orders heard and the hits dealt to each. */
static cstring_t const atm_jass =
    "globals\n"
    "  unit own\n"
    "  unit aim\n"
    "  unit other\n"
    "  string heard = \"\"\n"
    "  integer hits = 0\n"
    "  integer others = 0\n"
    "endglobals\n"
    "function atm_point takes nothing returns nothing\n"
    "  set heard = heard + \" p\" + I2S(GetIssuedOrderId())\n"
    "endfunction\n"
    "function atm_target takes nothing returns nothing\n"
    "  set heard = heard + \" t\" + I2S(GetIssuedOrderId())\n"
    "endfunction\n"
    "function atm_hurt takes nothing returns nothing\n"
    "  if GetTriggerUnit() == aim then\n"
    "    set hits = hits + 1\n"
    "  else\n"
    "    set others = others + 1\n"
    "  endif\n"
    "endfunction\n"
    "function atm_foe takes integer owner, integer id, real x, real y returns unit\n"
    "  local trigger t = CreateTrigger()\n"
    "  local unit u = CreateUnit(Player(owner), id, x, y, 180.0)\n"
    "  call PauseUnit(u, true)\n"
    "  call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_DAMAGED)\n"
    "  call TriggerAddAction(t, function atm_hurt)\n"
    "  return u\n"
    "endfunction\n"
    "function atm_is takes boolean ok, string want returns nothing\n"
    "  local string got = \"F\"\n"
    "  if ok then\n"
    "    set got = \"T\"\n"
    "  endif\n"
    "  set got = got + heard + \" \" + I2S(GetUnitCurrentOrder(own))\n"
    "  call BJassAssert(got == want, got + \", 1.29.2 \" + want)\n"
    "endfunction\n"
    "function atm_order takes string order, string want returns nothing\n"
    "  set heard = \"\"\n"
    "  call atm_is(IssueTargetOrder(own, order, aim), want)\n"
    "endfunction\n"
    "function atm_at takes real least, real most returns nothing\n"
    "  call BJassAssert(GetUnitX(own) >= least and GetUnitX(own) <= most, \"stands at \" + R2S(GetUnitX(own)))\n"
    "endfunction\n"
    "function atm_hits takes integer aimed, integer beside returns nothing\n"
    "  call BJassAssert(hits == aimed and others == beside, I2S(hits) + \" and \" + I2S(others) + \" hits\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger p = CreateTrigger()\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(p, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "  call TriggerAddAction(p, function atm_point)\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
    "  call TriggerAddAction(t, function atm_target)\n"
    "endfunction\n"
    "function near takes nothing returns nothing\n"
    "  set own = CreateUnit(Player(0), 'nmer', 0.0, 0.0, 0.0)\n"
    "  set aim = atm_foe(1, 'hfoo', 160.0, 0.0)\n"
    "endfunction\n"
    "function near_own takes nothing returns nothing\n"
    "  set own = CreateUnit(Player(0), 'nmer', 0.0, 0.0, 0.0)\n"
    "  set aim = atm_foe(0, 'hfoo', 160.0, 0.0)\n"
    "endfunction\n"
    "function far takes nothing returns nothing\n"
    "  set own = CreateUnit(Player(0), 'nmer', 0.0, 0.0, 0.0)\n"
    "  set aim = atm_foe(1, 'hfoo', 500.0, 0.0)\n"
    "endfunction\n"
    "function more takes nothing returns nothing\n"
    "  set other = atm_foe(1, 'hfoo', 700.0, 0.0)\n"
    "endfunction\n"
    "function engine takes nothing returns nothing\n"
    "  set own = CreateUnit(Player(0), 'hpea', 0.0, 0.0, 0.0)\n"
    "  set aim = atm_foe(1, 'hfoo', 160.0, 0.0)\n"
    "endfunction\n"
    "function flyer takes nothing returns nothing\n"
    "  set own = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
    "  set aim = atm_foe(1, 'hgry', 160.0, 0.0)\n"
    "endfunction\n"
    "function plane takes nothing returns nothing\n"
    "  set own = CreateUnit(Player(0), 'nzep', 0.0, 0.0, 0.0)\n"
    "  set aim = atm_foe(1, 'hfoo', 160.0, 0.0)\n"
    "endfunction\n"
    "function mage takes nothing returns nothing\n"
    "  set own = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
    "  set aim = atm_foe(1, 'hfoo', 160.0, 0.0)\n"
    "endfunction\n"
    "function guarded takes nothing returns nothing\n"
    "  set own = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
    "  set aim = atm_foe(1, 'hfoo', 160.0, 0.0)\n"
    "  call SetUnitInvulnerable(aim, true)\n"
    "endfunction\n"
    "function place takes nothing returns nothing\n"
    "  call atm_order(\"attackonce\", \"T p851985 851985\")\n"
    "  call atm_order(\"attack\", \"T p851983 851983\")\n"
    "endfunction\n"
    "function smart takes nothing returns nothing\n"
    "  call atm_order(\"smart\", \"F 0\")\n"
    "endfunction\n"
    "function attack takes nothing returns nothing\n"
    "  call atm_order(\"attack\", \"T t851983 851983\")\n"
    "endfunction\n"
    "function comes takes nothing returns nothing\n"
    "  call SetUnitX(aim, 200.0)\n"
    "endfunction\n"
    "function leaves takes nothing returns nothing\n"
    "  call SetUnitX(aim, 700.0)\n"
    "endfunction\n"
    "function past takes nothing returns nothing\n"
    "  call SetUnitPosition(aim, 110.0, 160.0)\n"
    "  call IssuePointOrder(own, \"attack\", 1500.0, 0.0)\n"
    "endfunction\n"
    "function struck takes nothing returns nothing\n"
    "  set heard = \"\"\n"
    "  call UnitDamageTarget(aim, own, 5.0, true, false, ConvertAttackType(1), ConvertDamageType(4), null)\n"
    "  call atm_is(true, \"T p851983 851983\")\n"
    "endfunction\n"
    "function ground takes nothing returns nothing\n"
    "  call atm_is(IssuePointOrder(own, \"attackground\", 100.0, 0.0), \"F 0\")\n"
    "  call atm_is(IssuePointOrder(own, \"attackground\", 275.0, 0.0), \"F 0\")\n"
    "  call atm_is(IssuePointOrder(own, \"attackground\", 290.0, 0.0), \"T p851984 851984\")\n"
    "endfunction\n"
    "function over takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitCurrentOrder(own) == 0, I2S(GetUnitCurrentOrder(own)) + \", 1.29.2 0\")\n"
    "endfunction\n"
    "function stands takes nothing returns nothing\n"
    "  call atm_at(-1.0, 1.0)\n"
    "endfunction\n"
    "function walked takes nothing returns nothing\n"
    "  call atm_at(60.0, 150.0)\n"
    "endfunction\n"
    "function walked_on takes nothing returns nothing\n"
    "  call atm_at(200.0, 1400.0)\n"
    "endfunction\n"
    "function half_way takes nothing returns nothing\n"
    "  call atm_at(20.0, 80.0)\n"
    "endfunction\n"
    "function fled takes nothing returns nothing\n"
    "  call atm_at(-310.0, -60.0)\n"
    "endfunction\n"
    "function no_hit takes nothing returns nothing\n"
    "  call atm_hits(0, 0)\n"
    "endfunction\n"
    "function one_hit takes nothing returns nothing\n"
    "  call atm_hits(1, 0)\n"
    "endfunction\n"
    "function some_hits takes nothing returns nothing\n"
    "  call BJassAssert(hits > 0, \"no hit\")\n"
    "endfunction\n"
    "function hits_other takes nothing returns nothing\n"
    "  call BJassAssert(hits == 0 and others > 0, I2S(hits) + \" and \" + I2S(others) + \" hits\")\n"
    "endfunction\n"
    "function under_smart takes nothing returns nothing\n"
    "  call atm_is(true, \"T t851971 851971\")\n"
    "endfunction\n"
    "function under_attack takes nothing returns nothing\n"
    "  call atm_is(true, \"T t851983 851983\")\n"
    "endfunction\n"
    "function unordered takes nothing returns nothing\n"
    "  call atm_is(true, \"T 0\")\n"
    "endfunction\n";

static slkTestData_t *atm_rows[2], *atm_old[2];
static char atm_text[256]; /* the last command error line shown to the player */
static bool atm_armed;     /* the last header byte was the command error's layer */

static void atm_write(pfWriteType_t type, void const *data) {
    if (type == PF_BYTE && data) atm_armed = *(int32_t const *)data == WC3_LAYER_COMMAND_ERROR;
    if (type != PF_UIFRAME || !data || !atm_armed) return;
    uiFrame_t const *frame = data;
    if (frame->text && frame->text[0]) snprintf(atm_text, sizeof(atm_text), "%s", frame->text), atm_armed = false;
}

static bool atm_call(cstring_t fn) {
    jass_callbyname(level.vm, fn, true);
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) {
        fprintf(stderr, "attack misfit, %s: %s\n", fn, jass_rterror_message(level.vm));
        jass_rterror_clear(level.vm);
        return false;
    }
    return true;
}

static void (*atm_old_write)(pfWriteType_t, void const *);

/* A world with a connected player 0 at war with player 1 and the units `make` creates. */
static void atm_begin(cstring_t make) {
    atm_old[0] = G_SetSLKRows("UnitWeapons", atm_rows[0] = parse_slk_string(atm_weapons));
    atm_old[1] = G_SetSLKRows("UnitData", atm_rows[1] = parse_slk_string(atm_data));
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = i ? kPlayerTypeComputer : kPlayerTypeHuman;
    g_edicts[0].client->ps.number = 0;
    G_SetClientConnected(&g_edicts[0], true);
    memset(&g_edicts[0].client->menu, 0, sizeof(g_edicts[0].client->menu));
    atm_old_write = gi.Write, gi.Write = atm_write;
    level.time = 5000;
    T_ASSERT(run_test_jass(atm_jass));
    level.started = level.scriptsStarted = true;
    T_ASSERT(atm_call(make));
}

static void atm_run(float seconds) {
    for (float t = 0; t < seconds; t += FRAMETIME / 1000.0f) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        G_RunEvents();
        jass_runevents(level.vm);
    }
}

static void atm_end(void) {
    gi.Write = atm_old_write;
    G_SetClientConnected(&g_edicts[0], false);
    G_CommandErrorReset();
    reset_entities();
    G_SetSLKRows("UnitWeapons", atm_old[0]);
    G_SetSLKRows("UnitData", atm_old[1]);
    FOR_LOOP(i, 2) free_slk_rows(atm_rows[i]);
}

/* The first unit of `owner`, in the order the script made them. */
static edict_t *atm_unit(uint32_t owner) {
    FILTER_EDICTS(ent, (ent->svflags & SVF_MONSTER) && ent->s.player == owner) return ent;
    return NULL;
}

/* Every unit of player 0 selected, the click at the first unit of `owner`: with the right button, or with `button`
 * armed. Returns the error line, "" for none. */
static cstring_t atm_click(cstring_t button, uint32_t owner) {
    edict_t *clent = &g_edicts[0], *aim = atm_unit(owner);
    char number[16];
    FILTER_EDICTS(ent, (ent->svflags & SVF_MONSTER) && ent->s.player == 0) G_SelectEntity(clent->client, ent);
    snprintf(number, sizeof(number), "%u", (unsigned)aim->s.number);
    atm_text[0] = 0, atm_armed = false;
    if (button) G_ClientCommand(clent, 2, (cstring_t[]){ "button", button });
    G_ClientCommand(clent, 2, (cstring_t[]){ button ? "select" : "smart", number });
    return atm_text;
}

/* The order goes to the place, and the walk there ends on contact with whoever stands on it. */
static void atm_goes_to_the_place(cstring_t make) {
    atm_begin(make);
    T_ASSERT(atm_call("place"));
    atm_run(4.0f);
    T_ASSERT(atm_call("no_hit"));
    T_ASSERT(atm_call("walked"));
    T_ASSERT(atm_call("over"));
    atm_end();
}

TEST(wc3_attack_misfit, a_script_s_attack_inside_the_minimum_range_goes_to_the_place) { atm_goes_to_the_place("near"); }
TEST(wc3_attack_misfit, so_does_one_at_an_own_unit) { atm_goes_to_the_place("near_own"); }
/* 1.29.2's Siege Engine stops against the Footman it cannot hit; ours circled the place for good. */
TEST(wc3_attack_misfit, the_walk_to_a_unit_it_cannot_hit_ends_on_contact) { atm_goes_to_the_place("engine"); }

TEST(wc3_attack_misfit, a_script_s_smart_inside_the_minimum_range_is_refused) {
    atm_begin("near");
    T_ASSERT(atm_call("smart"));
    atm_end();
}

/* The shot that has begun goes off at a target which is too near by then (min-windup.j), and it is the last one. */
TEST(wc3_attack_misfit, a_target_that_comes_too_near_ends_the_order_after_the_shot) {
    atm_begin("far");
    T_ASSERT(atm_call("attack"));
    atm_run(0.7f);
    T_ASSERT(atm_call("comes"));
    atm_run(6.0f);
    T_ASSERT(atm_call("one_hit"));
    T_ASSERT(atm_call("over"));
    T_ASSERT(atm_call("stands"));
    atm_end();
}

TEST(wc3_attack_misfit, an_idle_unit_leaves_the_one_too_near_for_one_it_can_hit) {
    atm_begin("near");
    atm_run(3.0f);
    T_ASSERT(atm_call("no_hit"));
    T_ASSERT(atm_call("more"));
    atm_run(4.0f);
    T_ASSERT(atm_call("hits_other"));
    T_ASSERT(atm_call("stands"));
    atm_end();
}

TEST(wc3_attack_misfit, an_attack_move_goes_on_past_one_too_near_and_fires_from_afar) {
    atm_begin("near");
    T_ASSERT(atm_call("past"));
    atm_run(6.0f);
    T_ASSERT(atm_call("walked_on"));
    T_ASSERT(atm_call("some_hits"));
    atm_end();
}

TEST(wc3_attack_misfit, a_hit_from_too_near_makes_it_flee) {
    atm_begin("near");
    T_ASSERT(atm_call("struck"));
    atm_run(2.0f);
    T_ASSERT(atm_call("fled"));
    atm_end();
}

TEST(wc3_attack_misfit, a_right_click_names_the_reason_and_walks_up_to_it) {
    atm_begin("near");
    T_STREQ(atm_click(NULL, 1), "Target is inside minimum range.");
    atm_run(2.0f);
    T_ASSERT(atm_call("under_smart"));
    T_ASSERT(atm_call("half_way"));
    T_ASSERT(atm_call("no_hit"));
    T_ASSERT(atm_call("leaves")); /* out of the minimum range the same order fires */
    atm_run(3.0f);
    T_ASSERT(atm_call("some_hits"));
    T_ASSERT(atm_call("under_smart"));
    atm_end();
}

static void atm_right_click(cstring_t make, cstring_t line) {
    atm_begin(make);
    T_STREQ(atm_click(NULL, 1), line);
    atm_run(2.0f);
    T_ASSERT(atm_call("under_smart"));
    T_ASSERT(atm_call("half_way"));
    T_ASSERT(atm_call("no_hit"));
    atm_end();
}

TEST(wc3_attack_misfit, a_right_click_on_a_flyer) { atm_right_click("flyer", "Unable to target air units."); }
TEST(wc3_attack_misfit, a_right_click_on_an_invulnerable_unit) { atm_right_click("guarded", "That target is invulnerable."); }

/* The button keeps its cursor and orders nothing when no selected unit can hit the target. */
static void atm_attack_button(cstring_t make, cstring_t line) {
    static UnitAbilities_t const immune = { .abilList = "Amim" };
    atm_begin(make);
    if (!strcmp(make, "mage")) atm_unit(1)->data.UnitAbilities = &immune;
    T_STREQ(atm_click("CmdAttack", 1), line);
    T_NOT_NULL(g_edicts[0].client->menu.on_entity_selected);
    atm_run(0.2f);
    T_ASSERT(atm_call("unordered"));
    atm_end();
}

TEST(wc3_attack_misfit, the_button_too_near) { atm_attack_button("near", "Target is inside minimum range."); }
TEST(wc3_attack_misfit, the_button_on_a_flyer) { atm_attack_button("flyer", "Unable to target air units."); }
TEST(wc3_attack_misfit, the_button_of_a_siege_engine) { atm_attack_button("engine", "Unable to target units."); }
TEST(wc3_attack_misfit, the_button_of_a_flying_machine) { atm_attack_button("plane", "Must target an air unit."); }
TEST(wc3_attack_misfit, the_button_on_an_immune_unit) { atm_attack_button("mage", "That unit is immune to magic."); }
TEST(wc3_attack_misfit, the_button_on_an_invulnerable_unit) { atm_attack_button("guarded", "That target is invulnerable."); }

/* With one that can hit it, all of them take the order, and the one that cannot walks up to the target under it. */
TEST(wc3_attack_misfit, the_attack_button_orders_the_whole_group) {
    atm_begin("near");
    edict_t *mortar = atm_unit(0), *second;
    T_ASSERT(atm_call("far")); /* a second Mortar Team and Footman on the same spot */
    FILTER_EDICTS(ent, (ent->svflags & SVF_MONSTER) && ent->s.player == 0 && ent != mortar) {
        second = ent;
        second->s.origin.x = second->s.origin2.x = -300.0f;
        gi.LinkEntity(second);
    }
    T_STREQ(atm_click("CmdAttack", 1), "");
    T_NULL(g_edicts[0].client->menu.on_entity_selected);
    atm_run(2.0f);
    FILTER_EDICTS(ent, (ent->svflags & SVF_MONSTER) && ent->s.player == 0) {
        T_EQ(G_ScriptCurrentOrderId(ent), G_OrderId("attack"));
        T_ASSERT(G_GetIssuedOrderTarget(ent) == atm_unit(1));
    }
    T_ASSERT(mortar->s.origin2.x > 20.0f && mortar->s.origin2.x < 80.0f);
    atm_end();
}

/* The minimum range runs from the unit's collision edge: 275 is refused and 290 taken by a Mortar Team (32 + 250). */
TEST(wc3_attack_misfit, attack_ground_inside_the_minimum_range_is_refused) {
    atm_begin("near");
    atm_unit(0)->collision = 32.0f;
    T_ASSERT(atm_call("ground"));
    atm_run(3.0f);
    T_ASSERT(atm_call("stands"));
    atm_end();
}

TEST(wc3_attack_misfit, the_attack_ground_button_names_the_minimum_range) {
    atm_begin("near");
    edict_t *clent = &g_edicts[0];
    G_SelectEntity(clent->client, atm_unit(0));
    atm_text[0] = 0, atm_armed = false;
    G_ClientCommand(clent, 2, (cstring_t[]){ "button", "CmdAttackGround" });
    T_NOT_NULL(clent->client->menu.on_location_selected);
    G_ClientCommand(clent, 3, (cstring_t[]){ "point", "150", "0" });
    T_STREQ(atm_text, "Target is inside minimum range.");
    T_NOT_NULL(clent->client->menu.on_location_selected);
    atm_run(0.2f);
    T_ASSERT(atm_call("unordered"));
    atm_end();
}

#endif
