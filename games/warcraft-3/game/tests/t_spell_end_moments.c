#ifdef BZ_TESTS
/* #3293: when the spell events of a spell without a target fall, and the order they read. 1.29.2, measured with
 * tools/parity/probes/spell-end-moments.j and autocast-pending-order.j: every event of a cast reads the cast's order, a
 * takeoff keeps its order for its Dur, a Mana Flare keeps it until `stop` or its buff's end, and an order for the form a
 * unit is already in is refused. Ours ended many of these orders first, so the events read 0.
 * The script logs the unit's events: o an issued order without a target, p one at a point, c CHANNEL, s CAST, e EFFECT,
 * f FINISH, n ENDCAST, d its death; then the order the unit reads as its current one, after the issued order and a slash
 * where the two differ. A frame that raised something begins with its number since the last order and a bar.
 * See docs/games/warcraft-3/spell-cast-phases.md. */
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "../units/script_order.h"
#include "jass/jass.h"

#define SEF_X 512.0f // world x; the unit's place, well inside the test world
#define SEF_Y 512.0f // world y; the unit's place
#define SEF_SLOT 852008u // order id; the first inventory slot's

/* The rows as 1.29.2 has them, Mana Flare's Dur cut to 3 s: cost, cooldown, Dur, normal form or DataA, DataC and DataD
 * (a landing's delay, Mirror Image's), the other form and the buff. */
#define SEF_ROW(y, alias, code, cost, cool, dur, a, c, d, form, buff) \
    "C;X1;Y" #y ";K\"" alias "\"\nC;X2;K\"" code "\"\nC;X3;K1\nC;X4;K" #cost "\nC;X5;K" #cool "\nC;X6;K" #dur \
    "\nC;X7;K" #dur "\nC;X8;K" a "\nC;X9;K" #c "\nC;X10;K" #d "\nC;X11;K\"" form "\"\nC;X12;K\"" buff "\"\n"
static char const sef_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataC1\"\nC;X10;K\"DataD1\"\nC;X11;K\"UnitID1\"\nC;X12;K\"BuffID1\"\n"
    "C;X13;K\"checkDep\"\n"
    SEF_ROW(2, "Abur", "Abur", 0, 0, 1.45, "\"ucry\"", 0, 0, "ucrm", "")
    SEF_ROW(3, "Arav", "Arav", 50, 0, 0.6, "\"edot\"", 1, 1, "edtm", "")
    SEF_ROW(4, "Astn", "Astn", 0, 30, 0.5, "\"ugar\"", 0.5, 0.5, "ugrm", "")
    SEF_ROW(5, "Asb1", "ANsu", 0, 0, 0.67, "\"nmyr\"", 0, 0, "nmys", "")
    SEF_ROW(6, "Amfl", "Amfl", 50, 1, 3, "3", 90, 50, "", "Bmfl")
    SEF_ROW(7, "AOww", "AOww", 200, 180, 5, "85", 0, 0, "", "BOww")
    SEF_ROW(8, "AOmi", "AOmi", 80, 3, 60, "1", 2, 0.5, "", "BOmi")
    SEF_ROW(9, "ANav", "AHav", 150, 180, 60, "5", 20, 0, "", "BHav")
    SEF_ROW(10, "AIxs", "Aami", 0, 30, 15, "0", 0, 0, "", "Bams")
    SEF_ROW(11, "AInv", "AInv", 0, 0, 0, "6", 1, 1, "", "")
    SEF_ROW(12, "Aweb", "Aweb", 0, 12, 12, "0", 0, 0, "", "Bweb") "C;X13;K1\n"
    SEF_ROW(13, "Afae", "Afae", 45, 1, 90, "4", 0, 0, "", "Bfae")
    SEF_ROW(14, "Aetf", "Aetf", 0, 30, 0.7, "\"ospw\"", 0, 0, "ospm", "")
    SEF_ROW(15, "Acpf", "Acpf", 0, 30, 0.7, "\"ospm\"", 0, 0, "ospw", "")
    "E\n";
#define SEF_UI(y, id) "C;X1;Y" #y ";K\"" id "\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
static char const sef_ui_slk[] =
    "ID;PWXL;N;E\nC;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\n"
    SEF_UI(2, "ucry") SEF_UI(3, "ucrm") SEF_UI(4, "edot") SEF_UI(5, "edtm") SEF_UI(6, "ugar") SEF_UI(7, "ugrm")
    SEF_UI(8, "efdr") SEF_UI(9, "Obla") SEF_UI(10, "Hpal") SEF_UI(11, "nmyr") SEF_UI(12, "nmys") SEF_UI(13, "ospw")
    SEF_UI(14, "ospm") "E\n";
#define SEF_DATA(y, id, targ, move) "C;X1;Y" #y ";K\"" id "\"\nC;X2;K\"" targ "\"\nC;X3;K\"" move "\"\n"
static char const sef_data_slk[] =
    "ID;PWXL;N;E\nC;X1;Y1;K\"unitID\"\nC;X2;K\"targType\"\nC;X3;K\"movetp\"\n"
    SEF_DATA(2, "ucry", "ground", "foot") SEF_DATA(3, "ucrm", "ground", "") SEF_DATA(4, "edot", "ground", "foot")
    SEF_DATA(5, "edtm", "air", "fly") SEF_DATA(6, "ugar", "air", "fly") SEF_DATA(7, "ugrm", "ground", "")
    SEF_DATA(8, "efdr", "air", "fly") SEF_DATA(9, "Obla", "ground", "foot") SEF_DATA(10, "Hpal", "ground", "foot")
    SEF_DATA(11, "nmyr", "ground", "amph") SEF_DATA(12, "nmys", "ground", "amph") SEF_DATA(13, "ospw", "ground", "foot")
    SEF_DATA(14, "ospm", "ground", "foot") "E\n";
#define SEF_BALANCE(y, id) "C;X1;Y" #y ";K\"" id "\"\nC;X2;K500\nC;X3;K1000\nC;X4;K270\n"
static char const sef_balance_slk[] =
    "ID;PWXL;N;E\nC;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"realHP\"\nC;X3;K\"realM\"\nC;X4;K\"spd\"\n"
    SEF_BALANCE(2, "ucry") SEF_BALANCE(3, "ucrm") SEF_BALANCE(4, "edot") SEF_BALANCE(5, "edtm") SEF_BALANCE(6, "ugar")
    SEF_BALANCE(7, "ugrm") SEF_BALANCE(8, "efdr") SEF_BALANCE(9, "Obla") SEF_BALANCE(10, "Hpal") SEF_BALANCE(11, "nmyr")
    SEF_BALANCE(12, "nmys") SEF_BALANCE(13, "ospw") SEF_BALANCE(14, "ospm") "E\n";
#define SEF_LIST(y, id, list, own) "C;X1;Y" #y ";K\"" id "\"\nC;X2;K\"" list "\"\nC;X3;K\"" own "\"\n"
static char const sef_list_slk[] =
    "ID;PWXL;N;E\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\nC;X3;K\"auto\"\n"
    SEF_LIST(2, "ucry", "Abur,Aweb", "Aweb") SEF_LIST(3, "ucrm", "Abur", "_") SEF_LIST(4, "edot", "Arav,Afae", "Afae")
    SEF_LIST(5, "edtm", "Arav", "_") SEF_LIST(6, "ugar", "Astn", "_") SEF_LIST(7, "ugrm", "Astn", "_")
    SEF_LIST(8, "efdr", "Amfl", "_") SEF_LIST(9, "Obla", "AOww,AOmi,ANav", "_") SEF_LIST(10, "Hpal", "AInv", "_")
    SEF_LIST(11, "nmyr", "Asb1", "_") SEF_LIST(12, "nmys", "Asb1", "_") SEF_LIST(13, "ospw", "Acpf", "_")
    SEF_LIST(14, "ospm", "Acpf", "_") "E\n";
/* The cast points and backswings; the Stone Form Gargoyle's 0.5 s cast point delays nothing. */
#define SEF_CAST(y, id, point, back) "C;X1;Y" #y ";K\"" id "\"\nC;X2;K" #point "\nC;X3;K" #back "\n"
static char const sef_weapon_slk[] =
    "ID;PWXL;N;E\nC;X1;Y1;K\"unitWeapID\"\nC;X2;K\"castpt\"\nC;X3;K\"castbsw\"\n"
    SEF_CAST(2, "ucry", 0, 0.51) SEF_CAST(3, "ucrm", 0, 0.51) SEF_CAST(4, "edot", 0.5, 1.17) SEF_CAST(5, "edtm", 0.3, 0.51)
    SEF_CAST(6, "ugar", 0, 0.51) SEF_CAST(7, "ugrm", 0.5, 0.51) SEF_CAST(8, "efdr", 0.3, 0.51)
    SEF_CAST(9, "Obla", 0.3, 0.51) SEF_CAST(10, "Hpal", 0.3, 0.51) SEF_CAST(11, "nmyr", 0.55, 0.51)
    SEF_CAST(12, "nmys", 0.56, 0.51) SEF_CAST(13, "ospw", 0.3, 0.51) SEF_CAST(14, "ospm", 0.3, 0.51) "E\n";
static char const sef_item_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"abilList\"\nC;X4;K\"uses\"\nC;X5;K\"usable\"\nC;X6;K\"perishable\"\n"
    "C;X1;Y2;K\"I0am\"\nC;X2;K\"item.mdl\"\nC;X3;K\"AIxs\"\nC;X4;K1\nC;X5;K1\nC;X6;K1\nE\n";
static char const sef_profile[] =
    "[Abur]\nOrder=burrow\nUnorder=unburrow\n[Arav]\nOrder=ravenform\nUnorder=unravenform\n"
    "[Astn]\nOrder=stoneform\nUnorder=unstoneform\n[Asb1]\nOrder=submerge\nUnorder=unsubmerge\n"
    "[Amfl]\nOrder=manaflareon\nUnorder=manaflareoff\n[AOww]\nOrder=whirlwind\n"
    "[AOmi]\nOrder=mirrorimage\nMissilespeed=1000\n[ANav]\nOrder=avatar\n"
    "[Aweb]\nOrder=web\nOrderon=webon\nOrderoff=weboff\nRequires=Ruwb\n"
    "[Afae]\nOrder=faeriefire\nOrderon=faeriefireon\nOrderoff=faeriefireoff\n"
    "[Acpf]\nOrder=corporealform\nUnorder=uncorporealform\n";

static char const sef_script[] =
    "globals\n unit a = null\n string told = \"\"\n string act = \"\"\nendglobals\n"
    "function name takes integer id returns string\n"
    " if id == 0 then\n  return \"none\"\n elseif id == 852008 then\n  return \"slot\"\n endif\n"
    " return OrderId2String(id)\n"
    "endfunction\n"
    "function log takes string s returns nothing\n"
    " set told = told + \" \" + s + \":\" + name(GetUnitCurrentOrder(a))\n"
    " if act == \"walk_\" + s then\n  set act = \"\"\n  call IssuePointOrder(a, \"move\", 900.0, 512.0)\n"
    " elseif act == \"kill_\" + s then\n  set act = \"\"\n  call KillUnit(a)\n"
    " elseif act == \"again_\" + s then\n  set act = \"\"\n"
    "  if IssueImmediateOrder(a, \"manaflareon\") then\n   set told = told + \" again\"\n  endif\n endif\n"
    "endfunction\n"
    "function on_order takes nothing returns nothing\n"
    " local string s = \"o\"\n"
    " if GetTriggerUnit() != a then\n  return\n endif\n"
    " if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then\n  set s = \"p\"\n endif\n"
    " if GetIssuedOrderId() != GetUnitCurrentOrder(a) then\n  set s = s + \":\" + name(GetIssuedOrderId()) + \"/\"\n"
    "  set told = told + \" \" + s + name(GetUnitCurrentOrder(a))\n  return\n endif\n"
    " call log(s)\n"
    "endfunction\n"
    "function on_spell takes nothing returns nothing\n"
    " if GetTriggerUnit() != a then\n  return\n endif\n"
    " if GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_CHANNEL then\n  call log(\"c\")\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_CAST then\n  call log(\"s\")\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_EFFECT then\n  call log(\"e\")\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_FINISH then\n  call log(\"f\")\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_DEATH then\n  call log(\"d\")\n"
    " else\n  call log(\"n\")\n endif\n"
    "endfunction\n"
    "function kill takes nothing returns nothing\n call KillUnit(a)\nendfunction\n"
    "function walk_n takes nothing returns nothing\n set act = \"walk_n\"\nendfunction\n"
    "function kill_f takes nothing returns nothing\n set act = \"kill_f\"\nendfunction\n"
    "function again_f takes nothing returns nothing\n set act = \"again_f\"\nendfunction\n"
    "function show takes nothing returns nothing\n call SetPlayerName(Player(0), told)\n set told = \"\"\nendfunction\n"
    "function drink takes nothing returns nothing\n"
    " call UnitUseItem(a, UnitItemInSlot(a, 0))\n"
    "endfunction\n"
    "function potion takes nothing returns nothing\n call UnitAddItemById(a, 'I0am')\nendfunction\n"
    "function on takes playerunitevent e, code c returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)\n call TriggerAddAction(t, c)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " local group g = CreateGroup()\n"
    " call GroupEnumUnitsOfPlayer(g, Player(0), null)\n set a = FirstOfGroup(g)\n"
    " call on(EVENT_PLAYER_UNIT_ISSUED_ORDER, function on_order)\n"
    " call on(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function on_order)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_CAST, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_EFFECT, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_FINISH, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_DEATH, function on_spell)\n"
    "endfunction\n";

static char const sef_upgrade_slk[] =
    "ID;PWXL;N;E\nC;X1;Y1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\nC;X1;Y2;K\"Ruwb\"\nC;X2;K1\nE\n";

#define SEF_TABLES 8 // the SLK tables the scenes read
static cstring_t const sef_tables[SEF_TABLES] = {
    "AbilityData", "UnitUI", "UnitData", "UnitBalance", "UnitAbilities", "UnitWeapons", "ItemData", "UpgradeData"
};
#define SEF_TECHS 5 // the researches the forms ask for
static uint32_t const sef_techs[SEF_TECHS] = {
    MAKEFOURCC('R','u','b','u'), MAKEFOURCC('R','e','d','t'), MAKEFOURCC('R','u','s','f'), MAKEFOURCC('R','n','s','b'),
    MAKEFOURCC('R','u','w','b')
};
typedef struct {
    slkTestData_t *rows[SEF_TABLES], *old[SEF_TABLES];
    cstring_t (*cvar)(cstring_t, cstring_t);
    edict_t *unit;
    char log[1024];
    uint32_t frame; /* since the last order */
} sefFix_t;

static cstring_t sef_cvar(cstring_t name, cstring_t fallback) { return !strcmp(name, "fs_expansion") ? "1" : fallback; }

/* Runs the script's function `name`. */
static void sef_do(cstring_t name) {
    jass_callbyname(level.vm, name, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_spell_end_moments: %s: %s\n", name, jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static uint8_t sef_deep[1] = { CM_PATHING_UNWALKABLE }; /* the Naga's cell; submerge needs deep water both ways */

/* Player 0's unit of `type`, created and standing, a Naga in deep water; `web` researches Web too. */
static void sef_begin(sefFix_t *fix, uint32_t type, bool web) {
    char const *const texts[SEF_TABLES] = {
        sef_ability_slk, sef_ui_slk, sef_data_slk, sef_balance_slk, sef_list_slk, sef_weapon_slk, sef_item_slk,
        sef_upgrade_slk
    };
    gameClient_t *const owner = &game.clients[0];
    bool const naga = type == MAKEFOURCC('n','m','y','r') || type == MAKEFOURCC('n','m','y','s');
    memset(fix, 0, sizeof(*fix));
    reset_test_state(); /* a script of its own for each scene */
    reset_entities();
    setup_test_world();
    if (naga) CM_SetupTestPathmap(1, 1, sef_deep);
    level.time = 5000;
    g_edicts[0].client = owner, owner->ps.number = 0;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, SEF_TABLES) fix->rows[i] = parse_slk_string(texts[i]), fix->old[i] = G_SetSLKRows(sef_tables[i], fix->rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(sef_profile));
    fix->cvar = gi.CvarString, gi.CvarString = sef_cvar;
    FOR_LOOP(i, SEF_TECHS) {
        G_SetPlayerTechMaxAllowed(owner, sef_techs[i], 1);
        G_SetPlayerTechResearched(owner, sef_techs[i], i + 1 < SEF_TECHS || web);
    }
    edict_t *unit = fix->unit = alloc_test_unit(type, naga ? 0.5f : SEF_X, naga ? 0.5f : SEF_Y);
    unit->svflags |= SVF_MONSTER, unit->s.player = 0, unit->targtype = TARG_GROUND, unit->spawn_time = G_Time();
    unit->stand = unit_stand, unit->die = unit_die, unit->think = monster_think, unit->movetype = MOVETYPE_STEP;
    unit->data.UnitWeapons = G_UnitWeapons(type); /* alloc_test_unit's own row has no cast point */
    SP_SpawnUnit(unit);
    unit->mana.value = unit->mana.max_value = 1000.0f;
    gi.LinkEntity(unit);
    unit_stand(unit);
    level.events.read = level.events.write; /* its creation is not part of the scene */
    level.started = level.scriptsStarted = true; /* the frames run the world and its events, so a script must be there */
    T_ASSERT(run_test_jass_reforged(sef_script));
}

static void sef_end(sefFix_t *fix) {
    FOR_LOOP(i, SEF_TECHS) {
        G_SetPlayerTechResearched(&game.clients[0], sef_techs[i], 0);
        G_SetPlayerTechMaxAllowed(&game.clients[0], sef_techs[i], -1);
    }
    gi.CvarString = fix->cvar;
    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, SEF_TABLES) G_SetSLKRows(sef_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

/* Takes over what the script told, with the frame's number in front when frames ran since the last order. */
static void sef_look(sefFix_t *fix) {
    sef_do("show");
    cstring_t const told = game.clients[0].jass.name;
    size_t const used = strlen(fix->log);
    if (!*told) return;
    if (fix->frame) snprintf(fix->log + used, sizeof(fix->log) - used, "%s%u|%s", used ? " " : "", (unsigned)fix->frame, told);
    else snprintf(fix->log + used, sizeof(fix->log) - used, "%s", told + !used);
}

static void sef_run(sefFix_t *fix, uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        fix->frame++;
        globals.RunFrame();
        sef_look(fix);
    }
}

/* The log so far, and a new one from here on. */
static cstring_t sef_log(sefFix_t *fix) {
    static char out[sizeof(fix->log)];
    snprintf(out, sizeof(out), "%s", fix->log);
    fix->log[0] = 0;
    return out;
}

/* IssueImmediateOrder's answer; the frames count from here. */
static bool sef_order(sefFix_t *fix, cstring_t order) {
    bool const taken = G_ScriptImmediateOrder(fix->unit, G_OrderId(order));
    G_RunEventsNow();
    fix->frame = 0;
    sef_look(fix);
    return taken;
}

static cstring_t sef_now(sefFix_t *fix) {
    uint32_t const id = G_ScriptCurrentOrderId(fix->unit);
    return id ? G_OrderId2String(id) : "none";
}

/* IssuePointOrder's answer to a move 600 east. */
static bool sef_walk(sefFix_t *fix) {
    vec2_t const away = { SEF_X + 600.0f, SEF_Y };
    bool held = false;
    return G_ScriptPointOrder(fix->unit, G_OrderId("move"), &away, &held);
}

/* A form change: the order that asks for it, the unit's type before and after, whether it turns at the order, and the
 * frame its hold ends in. */
typedef struct {
    uint32_t from, to;
    cstring_t order;
    bool at_once;
    uint32_t frames;
} sefForm_t;
static sefForm_t const sef_forms[] = {
    { MAKEFOURCC('u','c','r','y'), MAKEFOURCC('u','c','r','m'), "burrow", false, 15 },
    { MAKEFOURCC('u','c','r','m'), MAKEFOURCC('u','c','r','y'), "unburrow", false, 15 },
    { MAKEFOURCC('e','d','o','t'), MAKEFOURCC('e','d','t','m'), "ravenform", true, 6 },
    { MAKEFOURCC('u','g','a','r'), MAKEFOURCC('u','g','r','m'), "stoneform", false, 10 },
    { MAKEFOURCC('u','g','r','m'), MAKEFOURCC('u','g','a','r'), "unstoneform", true, 5 },
    { MAKEFOURCC('n','m','y','s'), MAKEFOURCC('n','m','y','r'), "unsubmerge", false, 7 },
    { MAKEFOURCC('o','s','p','w'), MAKEFOURCC('o','s','p','m'), "uncorporealform", false, 7 },
};

/* Both ways out and back: the five events of the cast read the form's order, FINISH and ENDCAST at the end of its
 * hold, after which the unit has none. Burrow's own event was lost and its EFFECT ran twice; the takeoffs ended inside
 * the call. */
TEST(wc3_spell_end_moments, a_form_keeps_its_order_from_its_event_to_its_end) {
    FOR_LOOP(i, sizeof(sef_forms) / sizeof(*sef_forms)) {
        sefForm_t const *f = sef_forms + i;
        char want[256];
        sefFix_t fix;
        sef_begin(&fix, f->from, false);
        T_ASSERT(sef_order(&fix, f->order));
        snprintf(want, sizeof(want), "o:%s c:%s s:%s e:%s", f->order, f->order, f->order, f->order);
        T_STREQ(sef_log(&fix), want);
        T_EQ(fix.unit->class_id, f->at_once ? f->to : f->from);
        sef_run(&fix, f->frames - 1);
        T_STREQ(sef_log(&fix), "");
        T_STREQ(sef_now(&fix), f->order);
        T_EQ(fix.unit->class_id, f->at_once ? f->to : f->from);
        sef_run(&fix, 1);
        snprintf(want, sizeof(want), "%u| f:%s n:%s", (unsigned)f->frames, f->order, f->order);
        T_STREQ(sef_log(&fix), want);
        T_STREQ(sef_now(&fix), "none");
        T_EQ(fix.unit->class_id, f->to);
        sef_run(&fix, 20); /* and nothing more */
        T_STREQ(sef_log(&fix), "");
        T_EQ(fix.unit->class_id, f->to);
        sef_end(&fix);
    }
}

/* A unit that turns into a type with a default autocast issues that autocast's order as it turns, under the form's
 * order: the landing Druid of the Talon, and the rising Crypt Fiend once Web is researched. Ours ended the form's order
 * there, and issued `webon` without the research. */
TEST(wc3_spell_end_moments, the_new_forms_autocast_order_leaves_the_forms_order_alone) {
    sefFix_t fix;
    sef_begin(&fix, MAKEFOURCC('e','d','o','t'), false);
    T_ASSERT(sef_order(&fix, "ravenform"));
    sef_run(&fix, 20);
    T_ASSERT(sef_order(&fix, "unravenform"));
    (void)sef_log(&fix);
    sef_run(&fix, 20);
    T_STREQ(sef_log(&fix), "16| o:faeriefireon/unravenform f:unravenform n:unravenform");
    T_STREQ(sef_now(&fix), "none");
    T_EQ(fix.unit->class_id, MAKEFOURCC('e','d','o','t'));
    sef_end(&fix);
    sef_begin(&fix, MAKEFOURCC('u','c','r','y'), true);
    T_ASSERT(sef_order(&fix, "burrow"));
    sef_run(&fix, 20);
    T_ASSERT(sef_order(&fix, "unburrow"));
    (void)sef_log(&fix);
    sef_run(&fix, 20);
    T_STREQ(sef_log(&fix), "15| o:webon/unburrow f:unburrow n:unburrow");
    sef_end(&fix);
}

/* An order for the form the unit has is refused and changes nothing. Ours cast unburrow's and unstoneform's kind, which
 * turned the unit, and took unravenform as done. */
TEST(wc3_spell_end_moments, an_order_for_the_form_a_unit_has_is_refused) {
    static struct { uint32_t type; cstring_t order; } const rows[] = {
        { MAKEFOURCC('u','c','r','y'), "unburrow" }, { MAKEFOURCC('u','c','r','m'), "burrow" },
        { MAKEFOURCC('e','d','o','t'), "unravenform" }, { MAKEFOURCC('e','d','t','m'), "ravenform" },
        { MAKEFOURCC('u','g','a','r'), "unstoneform" }, { MAKEFOURCC('u','g','r','m'), "stoneform" },
        { MAKEFOURCC('n','m','y','r'), "unsubmerge" }, { MAKEFOURCC('n','m','y','s'), "submerge" },
        { MAKEFOURCC('e','f','d','r'), "manaflareoff" },
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        sefFix_t fix;
        sef_begin(&fix, rows[i].type, false);
        T_ASSERT(!sef_order(&fix, rows[i].order));
        T_STREQ(sef_now(&fix), "none");
        sef_run(&fix, 20);
        T_STREQ(sef_log(&fix), "");
        T_EQ(fix.unit->class_id, rows[i].type);
        sef_end(&fix);
    }
}

/* An order given while a takeoff keeps its own waits for the end of it, a stop too. Ours had ended the takeoff. */
TEST(wc3_spell_end_moments, an_order_given_during_a_takeoff_waits_for_its_end) {
    FOR_LOOP(stop, 2) {
        sefFix_t fix;
        sef_begin(&fix, MAKEFOURCC('e','d','o','t'), false);
        T_ASSERT(sef_order(&fix, "ravenform"));
        sef_run(&fix, 3);
        (void)sef_log(&fix);
        T_ASSERT(stop ? G_ScriptImmediateOrder(fix.unit, G_OrderId("stop")) : sef_walk(&fix));
        T_STREQ(sef_now(&fix), "ravenform");
        sef_run(&fix, 2);
        T_STREQ(sef_log(&fix), "");
        sef_run(&fix, 1);
        T_STREQ(sef_log(&fix), stop ? "6| f:ravenform n:ravenform o:stop" : "6| f:ravenform n:ravenform p:move");
        T_STREQ(sef_now(&fix), stop ? "none" : "move");
        T_ASSERT((fix.unit->currentmove->think == ai_stand) == (stop != 0));
        sef_end(&fix);
    }
}

/* The unit's button gives the order the unit's form asks for, with the same events. Burrow's and Stone Form's cast
 * without one. */
TEST(wc3_spell_end_moments, a_forms_button_gives_its_order) {
    static struct { uint32_t type, code; cstring_t want; } const rows[] = {
        { MAKEFOURCC('u','c','r','y'), MAKEFOURCC('A','b','u','r'), "o:burrow c:burrow s:burrow e:burrow" },
        { MAKEFOURCC('u','c','r','m'), MAKEFOURCC('A','b','u','r'), "o:unburrow c:unburrow s:unburrow e:unburrow" },
        { MAKEFOURCC('u','g','r','m'), MAKEFOURCC('A','s','t','n'), "o:unstoneform c:unstoneform s:unstoneform e:unstoneform" },
        { MAKEFOURCC('n','m','y','s'), MAKEFOURCC('A','s','b','1'), "o:unsubmerge c:unsubmerge s:unsubmerge e:unsubmerge" },
        /* Both forms of a Spirit Walker hold Acpf; the card shows Aetf for the one in the flesh (#3313). */
        { MAKEFOURCC('o','s','p','w'), MAKEFOURCC('A','e','t','f'),
          "o:uncorporealform c:uncorporealform s:uncorporealform e:uncorporealform" },
        { MAKEFOURCC('o','s','p','m'), MAKEFOURCC('A','c','p','f'),
          "o:corporealform c:corporealform s:corporealform e:corporealform" },
        { MAKEFOURCC('e','d','t','m'), MAKEFOURCC('A','r','a','v'),
          "o:unravenform c:unravenform s:unravenform e:unravenform" },
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        edict_t *const clent = &g_edicts[0];
        sefFix_t fix;
        sef_begin(&fix, rows[i].type, false);
        abilityitem_t const item = S_AbilityItem(rows[i].code);
        clent->client->menu.ability_code = rows[i].code;
        G_SelectEntity(clent->client, fix.unit);
        T_ASSERT(S_AbilityMessage(fix.unit, A_COMMAND, &MAKE(abilityCall_t, .item = &item, .entity = clent)));
        G_RunEventsNow();
        sef_look(&fix);
        T_STREQ(sef_log(&fix), rows[i].want);
        sef_end(&fix);
    }
}

/* Bladestorm, the campaign's Avatar and Mirror Image: the end reads the order. Avatar and Mirror Image have no FINISH;
 * the campaign's Avatar is as instant as the Mountain King's. */
TEST(wc3_spell_end_moments, a_heros_spell_ends_under_its_order) {
    sefFix_t fix;
    sef_begin(&fix, MAKEFOURCC('O','b','l','a'), false);
    T_ASSERT(sef_order(&fix, "whirlwind"));
    T_STREQ(sef_log(&fix), "o:whirlwind c:whirlwind s:whirlwind e:whirlwind f:whirlwind n:whirlwind");
    T_STREQ(sef_now(&fix), "none");
    T_ASSERT(G_UnitStatusLevel(fix.unit, MAKEFOURCC('B','O','w','w')));
    sef_end(&fix);
    sef_begin(&fix, MAKEFOURCC('O','b','l','a'), false);
    T_ASSERT(sef_order(&fix, "avatar"));
    T_STREQ(sef_log(&fix), "o:avatar c:avatar s:avatar e:avatar n:avatar");
    T_STREQ(sef_now(&fix), "none");
    sef_run(&fix, 15);
    T_STREQ(sef_log(&fix), "");
    sef_end(&fix);
}

/* The Blademaster reads the order at ENDCAST, no order while he is away, and `stop` as he lands. */
TEST(wc3_spell_end_moments, mirror_image_ends_under_its_order_and_lands_on_a_stop) {
    sefFix_t fix;
    sef_begin(&fix, MAKEFOURCC('O','b','l','a'), false);
    T_ASSERT(sef_order(&fix, "mirrorimage"));
    T_STREQ(sef_log(&fix), "o:mirrorimage c:mirrorimage s:mirrorimage");
    sef_run(&fix, 3);
    T_STREQ(sef_log(&fix), "3| e:mirrorimage n:mirrorimage");
    T_STREQ(sef_now(&fix), "none");
    T_ASSERT(fix.unit->s.renderfx & RF_HIDDEN);
    sef_run(&fix, 12);
    T_ASSERT(!(fix.unit->s.renderfx & RF_HIDDEN));
    cstring_t const landed = sef_log(&fix);
    T_ASSERT(strstr(landed, "| o:stop") && strlen(strstr(landed, "| o:stop")) == strlen("| o:stop"));
    T_STREQ(sef_now(&fix), "none");
    sef_end(&fix);
}

/* An Anti-magic Potion is used like any item without a target, under its slot's order (#3291). */
TEST(wc3_spell_end_moments, an_anti_magic_potion_is_used_under_its_slots_order) {
    sefFix_t fix;
    sef_begin(&fix, MAKEFOURCC('H','p','a','l'), false);
    sef_do("potion");
    G_RunEventsNow();
    sef_look(&fix), (void)sef_log(&fix);
    sef_do("drink");
    G_RunEventsNow();
    sef_look(&fix);
    T_STREQ(sef_log(&fix), "o:slot c:slot s:slot e:slot f:slot n:slot");
    T_STREQ(sef_now(&fix), "none");
    T_ASSERT(G_UnitStatusLevel(fix.unit, MAKEFOURCC('B','a','m','s')));
    T_ASSERT(!G_InventoryItem(fix.unit, 0));
    sef_end(&fix);
}

/* A Faerie Dragon 0.4 s into its Mana Flare, its order still current. */
static void sef_flare(sefFix_t *fix) {
    sef_begin(fix, MAKEFOURCC('e','f','d','r'), false);
    T_ASSERT(sef_order(fix, "manaflareon"));
    T_STREQ(sef_log(fix), "o:manaflareon c:manaflareon s:manaflareon");
    sef_run(fix, 4);
    T_STREQ(sef_log(fix), "3| e:manaflareon");
    T_STREQ(sef_now(fix), "manaflareon");
    T_ASSERT(S_ManaFlareActive(fix->unit));
}

/* The flare's order lasts as long as its buff, 3 s here; FINISH and ENDCAST come at the buff's end. Ours raised
 * ENDCAST alone right after the effect, reading 0. */
TEST(wc3_spell_end_moments, a_mana_flare_keeps_its_order_to_the_buffs_end) {
    sefFix_t fix;
    sef_flare(&fix);
    sef_run(&fix, 28);
    T_ASSERT(S_ManaFlareActive(fix.unit));
    T_STREQ(sef_log(&fix), "");
    T_STREQ(sef_now(&fix), "manaflareon");
    sef_run(&fix, 1);
    T_ASSERT(!S_ManaFlareActive(fix.unit));
    T_STREQ(sef_log(&fix), "33| f:manaflareon n:manaflareon");
    T_STREQ(sef_now(&fix), "none");
    sef_run(&fix, 10);
    T_STREQ(sef_log(&fix), "");
    sef_end(&fix);
}

/* A stop ends the order, not the flare: ENDCAST ahead of the stop. The dragon still takes no other order and FINISH
 * comes with the buff's end, now with no order. Ours refused the stop. */
TEST(wc3_spell_end_moments, a_stop_ends_a_mana_flares_order_and_leaves_the_flare) {
    static cstring_t const refused[] = { "manaflareon", "holdposition" };
    sefFix_t fix;
    sef_flare(&fix);
    FOR_LOOP(i, 2) T_ASSERT(!sef_order(&fix, refused[i]));
    T_ASSERT(!sef_walk(&fix));
    T_STREQ(sef_now(&fix), "manaflareon");
    T_ASSERT(sef_order(&fix, "stop"));
    T_STREQ(sef_log(&fix), "n:manaflareon o:stop");
    T_STREQ(sef_now(&fix), "none");
    T_ASSERT(S_ManaFlareActive(fix.unit));
    FOR_LOOP(i, 2) T_ASSERT(!sef_order(&fix, refused[i]));
    T_ASSERT(!sef_walk(&fix));
    T_STREQ(sef_log(&fix), "");
    sef_run(&fix, 40);
    T_ASSERT(!S_ManaFlareActive(fix.unit));
    T_STREQ(sef_log(&fix), "29| f:none");
    sef_end(&fix);
}

/* manaflareoff ends both: ENDCAST under the old order, its own order's event, FINISH under it. */
TEST(wc3_spell_end_moments, manaflareoff_ends_the_order_and_the_flare) {
    FOR_LOOP(stopped, 2) {
        sefFix_t fix;
        sef_flare(&fix);
        if (stopped) T_ASSERT(sef_order(&fix, "stop"));
        (void)sef_log(&fix);
        T_ASSERT(sef_order(&fix, "manaflareoff"));
        T_STREQ(sef_log(&fix), stopped ? "o:manaflareoff f:manaflareoff" : "n:manaflareon o:manaflareoff f:manaflareoff");
        T_STREQ(sef_now(&fix), "none");
        T_ASSERT(!S_ManaFlareActive(fix.unit));
        T_ASSERT(fix.unit->currentmove->think == ai_stand);
        sef_run(&fix, 40);
        T_STREQ(sef_log(&fix), "");
        T_ASSERT(!sef_order(&fix, "manaflareoff"));
        T_ASSERT(sef_order(&fix, "manaflareon")); /* off its cooldown by now */
        sef_end(&fix);
    }
}

/* A death: ENDCAST under the order if it still stands, FINISH without one, then the death's own event. */
TEST(wc3_spell_end_moments, a_dying_dragons_flare_finishes_before_its_death) {
    FOR_LOOP(stopped, 2) {
        sefFix_t fix;
        sef_flare(&fix);
        if (stopped) T_ASSERT(sef_order(&fix, "stop"));
        (void)sef_log(&fix);
        fix.frame = 0;
        sef_do("kill");
        G_RunEventsNow();
        sef_look(&fix);
        T_STREQ(sef_log(&fix), stopped ? "f:none d:none" : "n:manaflareon f:none d:none");
        sef_run(&fix, 40);
        T_STREQ(sef_log(&fix), "");
        sef_end(&fix);
    }
}

/* What a trigger does at the end stands: a move given at ENDCAST, a death at FINISH, and a new flare at FINISH, for the
 * buff is gone by then. */
TEST(wc3_spell_end_moments, a_trigger_at_the_flares_end_has_the_last_word) {
    sefFix_t fix;
    sef_flare(&fix);
    sef_do("walk_n");
    sef_run(&fix, 29);
    T_STREQ(sef_log(&fix), "33| f:manaflareon n:manaflareon p:move");
    T_STREQ(sef_now(&fix), "move");
    T_ASSERT(fix.unit->currentmove->think != ai_stand);
    sef_end(&fix);
    sef_flare(&fix);
    sef_do("kill_f");
    sef_run(&fix, 29);
    T_ASSERT(M_IsDead(fix.unit));
    sef_end(&fix);
    sef_flare(&fix);
    T_ASSERT(sef_order(&fix, "stop"));
    sef_do("again_f");
    sef_run(&fix, 40);
    T_ASSERT(strstr(sef_log(&fix), "| f:none o:manaflareon c:manaflareon s:manaflareon again"));
    T_ASSERT(S_ManaFlareActive(fix.unit));
    sef_end(&fix);
}

/* Saves the scene, spoils `unit`'s cast and order and loads it back. */
static void sef_reload(sefFix_t *fix) {
    cstring_t const path = Test_TempPath("spell-end-moments.bin");
    uint32_t const number = fix->unit->s.number;
    T_ASSERT(WriteGame(path));
    S_SpellCancelChannel(fix->unit);
    G_EndCurrentOrder(fix->unit);
    T_ASSERT(ReadGame(path));
    remove(path);
    fix->unit = g_edicts + number;
}

/* A takeoff's hold with the stop that waits for it, and a flare's order, go on after a load where they were. */
TEST(wc3_spell_end_moments, a_save_keeps_a_takeoffs_hold_and_a_flares_order) {
    sefFix_t fix;
    sef_begin(&fix, MAKEFOURCC('e','d','o','t'), false);
    T_ASSERT(sef_order(&fix, "ravenform"));
    sef_run(&fix, 3);
    T_ASSERT(G_ScriptImmediateOrder(fix.unit, G_OrderId("stop")));
    (void)sef_log(&fix);
    sef_reload(&fix);
    T_STREQ(sef_now(&fix), "ravenform");
    sef_run(&fix, 3);
    T_STREQ(sef_log(&fix), "6| f:ravenform n:ravenform o:stop");
    sef_end(&fix);
    sef_flare(&fix);
    sef_reload(&fix);
    T_STREQ(sef_now(&fix), "manaflareon");
    T_ASSERT(S_ManaFlareActive(fix.unit));
    sef_run(&fix, 29);
    T_STREQ(sef_log(&fix), "33| f:manaflareon n:manaflareon");
    T_STREQ(sef_now(&fix), "none");
    sef_end(&fix);
}

#undef SEF_ROW
#undef SEF_UI
#undef SEF_DATA
#undef SEF_BALANCE
#undef SEF_LIST
#undef SEF_CAST
#endif
