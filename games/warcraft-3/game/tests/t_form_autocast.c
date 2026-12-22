#ifdef BZ_TESTS
/* #3324, #3296: the autocast of a unit that has two forms, and of one whose research comes late. 1.29.2, measured with
 * tools/parity/probes/crow-landing-autocast.j and autocast-at-research.j: each form keeps its own switch. The flown or
 * buried form starts with its type's default on, the other one only in a unit that was made in it. A unit that turns
 * issues the on order of a switch that is on. The research of a default switches it on, with the order, in the form
 * the unit has at that time. Ours gave the new form its default at every turn and issued nothing at the research.
 * See docs/games/warcraft-3/form-autocast.md. */
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "../units/script_order.h"

#define FAC_STEP 25 // frames; a step of the probe, longer than any form's hold (16 frames)

/* The rows as 1.29.2 has them: cost, cooldown, Dur, normal form, DataC and DataD (the rise and the landing's delay). */
#define FAC_ROW(y, alias, code, cost, dur, a, c, d, form) \
    "C;X1;Y" #y ";K\"" alias "\"\nC;X2;K\"" code "\"\nC;X3;K1\nC;X4;K" #cost "\nC;X5;K" #dur "\nC;X6;K" a \
    "\nC;X7;K" #c "\nC;X8;K" #d "\nC;X9;K\"" form "\"\nC;X10;K1\n"
static char const fac_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Dur1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataC1\"\nC;X8;K\"DataD1\"\nC;X9;K\"UnitID1\"\nC;X10;K\"checkDep\"\n"
    FAC_ROW(2, "Abur", "Abur", 0, 1.45, "\"ucry\"", 0, 0, "ucrm")
    FAC_ROW(3, "Arav", "Arav", 50, 0.6, "\"edot\"", 1, 1, "edtm")
    FAC_ROW(4, "Afae", "Afae", 45, 90, "4", 0, 0, "")
    FAC_ROW(5, "Afa2", "Afae", 45, 90, "4", 0, 0, "")
    FAC_ROW(6, "Aweb", "Aweb", 0, 12, "0", 0, 0, "")
    FAC_ROW(7, "Ablo", "Ablo", 40, 60, "0.4", 0, 0, "") "E\n";
#define FAC_UNIT(y, id, move) \
    "C;X1;Y" #y ";K\"" id "\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K\"" move "\"\nC;X4;K500\nC;X5;K1000\nC;X6;K270\n"
#define FAC_UNITS FAC_UNIT(2, "ucry", "foot") FAC_UNIT(3, "ucrm", "") FAC_UNIT(4, "edot", "foot") \
    FAC_UNIT(5, "edtm", "fly") FAC_UNIT(6, "oshm", "foot") "E\n"
static char const fac_ui_slk[] = "ID;PWXL;N;E\nC;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\n" FAC_UNITS;
static char const fac_data_slk[] = "ID;PWXL;N;E\nC;X1;Y1;K\"unitID\"\nC;X3;K\"movetp\"\n" FAC_UNITS;
static char const fac_balance_slk[] =
    "ID;PWXL;N;E\nC;X1;Y1;K\"unitBalanceID\"\nC;X4;K\"realHP\"\nC;X5;K\"realM\"\nC;X6;K\"spd\"\n" FAC_UNITS;
#define FAC_LIST(y, id, list, own) "C;X1;Y" #y ";K\"" id "\"\nC;X2;K\"" list "\"\nC;X3;K\"" own "\"\n"
static char const fac_list_slk[] =
    "ID;PWXL;N;E\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\nC;X3;K\"auto\"\n"
    FAC_LIST(2, "ucry", "Aweb,Abur", "Aweb") FAC_LIST(3, "ucrm", "Abur", "_") FAC_LIST(4, "edot", "Arav,Afae", "Afae")
    FAC_LIST(5, "edtm", "Arav,Afa2", "Afae") FAC_LIST(6, "oshm", "Ablo", "Ablo") "E\n";
static char const fac_upgrade_slk[] =
    "ID;PWXL;N;E\nC;X1;Y1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\nC;X1;Y2;K\"Ruwb\"\nC;X2;K1\nC;X1;Y3;K\"Reec\"\nC;X2;K1\n"
    "C;X1;Y4;K\"Rost\"\nC;X2;K2\nC;X1;Y5;K\"Redt\"\nC;X2;K2\nC;X1;Y6;K\"Rubu\"\nC;X2;K1\nE\n";
static char const fac_profile[] =
    "[Abur]\nOrder=burrow\nUnorder=unburrow\nRequires=Rubu\n[Arav]\nOrder=ravenform\nUnorder=unravenform\nRequires=Redt\n"
    "[Afae]\nOrder=faeriefire\nOrderon=faeriefireon\nOrderoff=faeriefireoff\n"
    "[Afa2]\nOrder=faeriefire\nOrderon=faeriefireon\nOrderoff=faeriefireoff\nRequires=Reec\n"
    "[Aweb]\nOrder=web\nOrderon=webon\nOrderoff=weboff\nRequires=Ruwb\n"
    "[Ablo]\nOrder=bloodlust\nOrderon=bloodluston\nOrderoff=bloodlustoff\nRequires=Rost\nRequiresamount=2\n";

#define FAC_TABLES 6 // the SLK tables the scenes read
static cstring_t const fac_tables[FAC_TABLES] = {
    "AbilityData", "UnitUI", "UnitData", "UnitBalance", "UnitAbilities", "UpgradeData"
};
#define FAC_TECHS 5 // the researches the forms and autocasts ask for; the first two are there from the start
static uint32_t const fac_techs[FAC_TECHS] = {
    MAKEFOURCC('R','e','d','t'), MAKEFOURCC('R','u','b','u'), MAKEFOURCC('R','e','e','c'), MAKEFOURCC('R','u','w','b'),
    MAKEFOURCC('R','o','s','t')
};
/* Burrow and the crow's Faerie Fire are the expansion's: a run on Reign of Chaos data plays it too. */
static cstring_t fac_tft(cstring_t key, cstring_t def) { return !strcmp(key, "fs_expansion") ? "1" : def; }
typedef struct {
    slkTestData_t *rows[FAC_TABLES], *old[FAC_TABLES];
    cstring_t (*cvar)(cstring_t, cstring_t);
    edict_t *unit;
    uint32_t seen; /* events read so far */
} facFix_t;

#define FAC_DRUID MAKEFOURCC('e','d','o','t')
#define FAC_CROW MAKEFOURCC('e','d','t','m')
#define FAC_FIEND MAKEFOURCC('u','c','r','y')
#define FAC_BURROWED MAKEFOURCC('u','c','r','m')
#define FAC_SHAMAN MAKEFOURCC('o','s','h','m')

/* A step is a letter, as in the probe: an order, or a research at its level. */
typedef struct { char key; cstring_t order; uint32_t tech; int32_t level; } facStep_t;
static facStep_t const fac_steps[] = {
    { 'u', "ravenform" }, { 'd', "unravenform" }, { 'n', "faeriefireon" }, { 'f', "faeriefireoff" },
    { 'b', "burrow" }, { 'r', "unburrow" }, { 'w', "webon" }, { 'x', "weboff" },
    { 'k', NULL, MAKEFOURCC('R','e','e','c'), 1 }, { 'j', NULL, MAKEFOURCC('R','u','w','b'), 1 },
    { 'q', NULL, MAKEFOURCC('R','o','s','t'), 1 }, { 'o', NULL, MAKEFOURCC('R','o','s','t'), 2 },
};

/* Player 0's unit of `type`, with (`known`) or without the research its autocasts wait for. */
static void fac_begin(facFix_t *fix, uint32_t type, bool known) {
    char const *const texts[FAC_TABLES] = {
        fac_ability_slk, fac_ui_slk, fac_data_slk, fac_balance_slk, fac_list_slk, fac_upgrade_slk
    };
    gameClient_t *const owner = &game.clients[0];
    memset(fix, 0, sizeof(*fix));
    reset_test_state(); /* a script of its own for each scene */
    reset_entities();
    setup_test_world();
    fix->cvar = gi.CvarString, gi.CvarString = fac_tft;
    level.time = 5000;
    g_edicts[0].client = owner, owner->ps.number = 0;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, FAC_TABLES) fix->rows[i] = parse_slk_string(texts[i]), fix->old[i] = G_SetSLKRows(fac_tables[i], fix->rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(fac_profile));
    FOR_LOOP(i, FAC_TECHS) {
        G_SetPlayerTechMaxAllowed(owner, fac_techs[i], 2);
        G_SetPlayerTechResearched(owner, fac_techs[i], i < 2 || known ? 2 : 0);
    }
    level.started = level.scriptsStarted = true; /* the frames run the world and its events, so a script must be there */
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    fix->seen = level.events.write;
    edict_t *unit = fix->unit = alloc_test_unit(type, 512.0f, 512.0f);
    unit->svflags |= SVF_MONSTER, unit->s.player = 0, unit->targtype = TARG_GROUND, unit->spawn_time = G_Time();
    unit->stand = unit_stand, unit->die = unit_die, unit->think = monster_think, unit->movetype = MOVETYPE_STEP;
    SP_SpawnUnit(unit);
    unit->mana.value = unit->mana.max_value = 1000.0f;
    gi.LinkEntity(unit);
    unit_stand(unit);
}

static void fac_end(facFix_t *fix) {
    FOR_LOOP(i, FAC_TECHS) {
        G_SetPlayerTechResearched(&game.clients[0], fac_techs[i], 0);
        G_SetPlayerTechMaxAllowed(&game.clients[0], fac_techs[i], -1);
    }
    G_TestPopAbilityConfig();
    reset_entities();
    gi.CvarString = fix->cvar;
    FOR_LOOP(i, FAC_TABLES) G_SetSLKRows(fac_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

/* How many on orders of an autocast the unit issued since the last call. */
static uint32_t fac_switched(facFix_t *fix) {
    uint32_t n = 0;
    for (; fix->seen < level.events.write; fix->seen++) {
        gameEvent_t const *event = G_QueuedEvent(fix->seen);
        cstring_t const name = event->type == EVENT_PLAYER_UNIT_ISSUED_ORDER && event->edict == fix->unit
            ? G_OrderId2String((uint32_t)event->value) : NULL;
        n += name && (!strcmp(name, "faeriefireon") || !strcmp(name, "webon") || !strcmp(name, "bloodluston"));
    }
    return n;
}

/* Runs `steps` and answers what came of each: its letter, "!" when the order was refused, "+" for an autocast's on
 * order the unit issued by itself. The "." in front is its creation. */
static cstring_t fac_run(uint32_t type, bool known, cstring_t steps) {
    static char out[128];
    facFix_t fix;
    fac_begin(&fix, type, known);
    snprintf(out, sizeof(out), ".%s", fac_switched(&fix) ? "+" : "");
    for (; *steps; steps++) {
        facStep_t const *step = fac_steps;
        bool taken = true;
        while (step->key != *steps) step++;
        if (step->order) taken = G_ScriptImmediateOrder(fix.unit, G_OrderId(step->order));
        else G_SetPlayerTechResearched(&game.clients[0], step->tech, step->level);
        uint32_t own = taken && (step->key == 'n' || step->key == 'w');
        FOR_LOOP(i, FAC_STEP) level.time += FRAMETIME, globals.RunFrame();
        uint32_t const count = fac_switched(&fix);
        size_t const used = strlen(out);
        snprintf(out + used, sizeof(out) - used, " %c%s%s", step->key, taken ? "" : "!", count == own ? "" : count == own + 1 ? "+" : "?");
    }
    fac_end(&fix);
    return out;
}

/* A Druid of the Talon keeps the switch of its Faerie Fire over a flight, on or off; what it does as a crow is another
 * one's. Without Reec the crow has none. */
TEST(wc3_form_autocast, a_druid_lands_with_the_switch_it_took_off_with) {
    T_STREQ(fac_run(FAC_DRUID, false, "ududf"), ".+ u d+ u d+ f");
    T_STREQ(fac_run(FAC_DRUID, false, "fudf"), ".+ f u d f!");
    T_STREQ(fac_run(FAC_DRUID, false, "ufduf"), ".+ u f! d+ u f!");
}

/* The crow's own Faerie Fire starts on, whatever the druid's was, and keeps its switch from then on. */
TEST(wc3_form_autocast, a_crow_takes_off_with_its_own_switch) {
    T_STREQ(fac_run(FAC_DRUID, true, "ududf"), ".+ u+ d+ u+ d+ f");
    T_STREQ(fac_run(FAC_DRUID, true, "fudf"), ".+ f u+ d f!");
    T_STREQ(fac_run(FAC_DRUID, true, "ufduf"), ".+ u+ f d+ u f!");
}

/* A unit made as a crow lands with Faerie Fire off, until its player switches it on. */
TEST(wc3_form_autocast, a_unit_made_as_a_crow_lands_switched_off) {
    T_STREQ(fac_run(FAC_CROW, false, "dudf"), ". d u d f!");
    T_STREQ(fac_run(FAC_CROW, false, "fduf"), ". f! d u f!");
    T_STREQ(fac_run(FAC_CROW, false, "dnudf"), ". d n u d+ f");
    T_STREQ(fac_run(FAC_CROW, true, "dudf"), ".+ d u+ d f!");
    T_STREQ(fac_run(FAC_CROW, true, "fduf"), ".+ f d u f!");
    T_STREQ(fac_run(FAC_CROW, true, "dnudf"), ".+ d n u+ d+ f");
}

/* The Crypt Fiend's Web is the same with a burrow, which has no autocast of its own. */
TEST(wc3_form_autocast, a_crypt_fiend_rises_with_the_switch_it_dug_in_with) {
    T_STREQ(fac_run(FAC_FIEND, false, "brx"), ". b r x!");
    T_STREQ(fac_run(FAC_FIEND, true, "brx"), ".+ b r+ x");
    T_STREQ(fac_run(FAC_FIEND, true, "xbrx"), ".+ x b r x!");
    T_STREQ(fac_run(FAC_BURROWED, false, "rwbrx"), ". r w! b r x!");
    T_STREQ(fac_run(FAC_BURROWED, true, "rbrx"), ". r b r x!");
    T_STREQ(fac_run(FAC_BURROWED, true, "rwbrx"), ". r w b r+ x");
}

/* The research switches the default on in the units that have it then, with its order. */
TEST(wc3_form_autocast, a_late_research_switches_the_default_on) {
    T_STREQ(fac_run(FAC_CROW, false, "kdud"), ". k+ d u+ d");
    T_STREQ(fac_run(FAC_DRUID, false, "ukd"), ".+ u k+ d+");
    T_STREQ(fac_run(FAC_FIEND, false, "jbr"), ". j+ b r+");
    T_STREQ(fac_run(FAC_BURROWED, false, "rjx"), ". r j+ x");
    T_STREQ(fac_run(FAC_SHAMAN, false, "qo"), ". q o+");
}

static void fac_frames(uint32_t count) { FOR_LOOP(i, count) level.time += FRAMETIME, globals.RunFrame(); }

/* The crow's order comes at the end of its takeoff's 0.6 s, ahead of the cast's FINISH and still under `ravenform`. */
TEST(wc3_form_autocast, a_crows_order_comes_as_its_takeoff_ends) {
    facFix_t fix;
    uint32_t order = 0, finish = 0;
    fac_begin(&fix, FAC_DRUID, true);
    T_ASSERT(G_ScriptImmediateOrder(fix.unit, G_OrderId("ravenform")));
    (void)fac_switched(&fix);
    fac_frames(5);
    T_EQ(fac_switched(&fix), 0u);
    T_EQ(G_GetCurrentOrderId(fix.unit), G_OrderId("ravenform"));
    for (uint32_t i = fix.seen, end = (fac_frames(1), level.events.write); i < end; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->edict != fix.unit) continue;
        if (event->type == EVENT_PLAYER_UNIT_ISSUED_ORDER) order = i;
        if (event->type == EVENT_PLAYER_UNIT_SPELL_FINISH) finish = i;
    }
    T_EQ(fac_switched(&fix), 1u);
    T_ASSERT(order && finish && order < finish);
    fac_end(&fix);
}

/* A walking unit goes on walking. */
TEST(wc3_form_autocast, a_walking_unit_keeps_its_order_at_its_research) {
    vec2_t const away = { 1500.0f, 512.0f };
    facFix_t fix;
    fac_begin(&fix, FAC_SHAMAN, false);
    T_ASSERT(unit_issueorder(fix.unit, "move", &away));
    fac_frames(5);
    (void)fac_switched(&fix);
    G_SetPlayerTechResearched(&game.clients[0], MAKEFOURCC('R','o','s','t'), 2);
    T_EQ(fac_switched(&fix), 1u);
    T_EQ(level.events.read, level.events.write); /* its triggers ran inside the call */
    fac_frames(5);
    T_EQ(G_GetCurrentOrderId(fix.unit), G_OrderId("move"));
    T_ASSERT(move_is_active_order_walk(fix.unit));
    fac_end(&fix);
}

/* A saved crow still knows what the druid had switched. */
TEST(wc3_form_autocast, a_save_keeps_the_other_forms_switch) {
    cstring_t const path = Test_TempPath("form-autocast.bin");
    FOR_LOOP(on, 2) {
        facFix_t fix;
        fac_begin(&fix, FAC_DRUID, true);
        if (!on) T_ASSERT(G_ScriptImmediateOrder(fix.unit, G_OrderId("faeriefireoff")));
        T_ASSERT(G_ScriptImmediateOrder(fix.unit, G_OrderId("ravenform")));
        fac_frames(FAC_STEP);
        T_ASSERT(WriteGame(path));
        fix.unit->unit_state->form_type = fix.unit->unit_state->form_autocast = 0;
        T_ASSERT(ReadGame(path));
        remove(path);
        T_ASSERT(G_ScriptImmediateOrder(fix.unit, G_OrderId("unravenform")));
        fac_frames(FAC_STEP);
        T_EQ(fix.unit->class_id, FAC_DRUID);
        T_EQ(G_UnitAutocastIsOn(fix.unit, MAKEFOURCC('A','f','a','e')), on != 0);
        fac_end(&fix);
    }
}

/* A unit in its other form when the research comes stays switched off. */
TEST(wc3_form_autocast, a_research_misses_the_form_a_unit_left) {
    T_STREQ(fac_run(FAC_CROW, false, "dkuf"), ". d k u f!");
    T_STREQ(fac_run(FAC_FIEND, false, "bjrx"), ". b j r x!");
    T_STREQ(fac_run(FAC_DRUID, false, "udkuf"), ".+ u d+ k u f!");
    T_STREQ(fac_run(FAC_FIEND, false, "brjx"), ". b r j+ x");
}

#endif
