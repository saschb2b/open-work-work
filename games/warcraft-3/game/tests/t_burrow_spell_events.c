#ifdef BZ_TESTS
/* #3272: a Burrow's Battle Stations and Stand Down are casts in 1.29.2, taking effect at the order and held for the
 * Burrow's backswing, 0.51 s, with their spell events and their order (tools/parity/probes/burrow-spell-events.j,
 * cargo-spell-events.j). Ours called the Peons in and let them out in silence and read the order for good.
 * The log holds what the Burrow and its Peons did, each group behind the frame it came in (frame 0 is the order):
 *   o or t and an id: an order the Burrow was given
 *   c CHANNEL, s CAST, e EFFECT, f FINISH, n ENDCAST, with a ? when the event names a target or another ability
 *   x a Peon's stop, b a Peon's board, + a Peon aboard, - a Peon let out, each with the Peon's number
 * See docs/games/warcraft-3/work-spell-events.md. */
#include "t_utils.h"
#include "../skills/s_channel_end.h"
#include "../skills/s_skills.h"
#include "../units/script_order.h"

#define BSE_BATTLE 852099 // order id; battlestations
#define BSE_DOWN 852113 // order id; standdown
#define BSE_ATTACK 851983 // order id; attack
#define BSE_STOP 851972 // order id; stop
#define BSE_BOARD 852043 // order id; board
#define BSE_END 6 // frames; the 0.51 s backswing on 0.1 s frames
#define BSE_PEONS 3 // Peons of a test

static char const bse_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Area1\"\n"
    "C;X5;K\"Rng1\"\nC;X6;K\"DataA1\"\nC;X7;K\"DataB1\"\nC;X8;K\"UnitID1\"\nC;X9;K\"levels\"\n"
    "C;X1;Y2;K\"Abun\"\nC;X2;K\"Abun\"\nC;X3;K\"ground,player,vuln,invu\"\nC;X4;K250\n"
    "C;X5;K120\nC;X6;K4\nC;X7;K0\nC;X8;K\"\"\nC;X9;K1\n"
    "C;X1;Y3;K\"Abtl\"\nC;X2;K\"Abtl\"\nC;X3;K\"ground,player,vuln,invu\"\nC;X4;K2000\n"
    "C;X5;K0\nC;X6;K0\nC;X7;K1\nC;X8;K\"opeo\"\nC;X9;K1\n"
    "C;X1;Y4;K\"Astd\"\nC;X2;K\"Astd\"\nC;X3;K\"\"\nC;X4;K0\n"
    "C;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K\"\"\nC;X9;K1\n"
    "E\n";

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *burrow, *peon[BSE_PEONS];
    uint32_t peons, mark, frame, shown, code, running; /* `running`: the ability of the cast an order may cut */
    bool aboard[BSE_PEONS];
    char log[512];
} bseFix_t;

static void bse_add(bseFix_t *fix, cstring_t text, int number) {
    size_t len = strlen(fix->log);
    if (fix->shown != fix->frame) len += (size_t)snprintf(fix->log + len, sizeof(fix->log) - len, " %u:", (unsigned)fix->frame);
    fix->shown = fix->frame;
    len += (size_t)snprintf(fix->log + len, sizeof(fix->log) - len, " %s", text);
    if (number >= 0) snprintf(fix->log + len, sizeof(fix->log) - len, "%d", number);
}

static void bse_event(bseFix_t *fix, gameEvent_t const *event) {
    static struct { EVENTTYPE type; char name; } const spells[] = {
        { EVENT_PLAYER_UNIT_SPELL_CHANNEL, 'c' },
        { EVENT_PLAYER_UNIT_SPELL_CAST, 's' },
        { EVENT_PLAYER_UNIT_SPELL_EFFECT, 'e' },
        { EVENT_PLAYER_UNIT_SPELL_FINISH, 'f' },
        { EVENT_PLAYER_UNIT_SPELL_ENDCAST, 'n' },
    };
    bool const bare = event->type == EVENT_PLAYER_UNIT_ISSUED_ORDER;
    if (event->edict == fix->burrow) {
        if (bare || event->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER) bse_add(fix, bare ? "o" : "t", (int)event->value);
        FOR_LOOP(i, sizeof(spells) / sizeof(spells[0])) {
            bool const wrong = event->source || event->has_point || (uint32_t)event->value != fix->code;
            if (event->type == spells[i].type) bse_add(fix, (char[]){ spells[i].name, wrong ? '?' : 0, 0 }, -1);
        }
        return;
    }
    FOR_LOOP(i, fix->peons) {
        if (event->edict != fix->peon[i]) continue;
        if (bare && event->value == BSE_STOP) bse_add(fix, "x", (int)i);
        if (event->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER && event->value == BSE_BOARD) bse_add(fix, "b", (int)i);
    }
}

/* What happened since the last look: the events in their order, then the Peons that came aboard or went out. */
static void bse_look(bseFix_t *fix) {
    for (; fix->mark < level.events.write; fix->mark++) bse_event(fix, G_QueuedEvent(fix->mark));
    FOR_LOOP(i, fix->peons) {
        bool const now = S_CargoTransportForUnit(fix->peon[i]) != NULL;
        if (now != fix->aboard[i]) bse_add(fix, now ? "+" : "-", (int)i);
        fix->aboard[i] = now;
    }
}

/* A cut cast's ENDCAST runs inside the order and never enters the queue (#3278). */
static bseFix_t *bse_fix;
static void bse_heard(gameEvent_t const *event) {
    if (event->type != EVENT_PLAYER_UNIT_SPELL_ENDCAST) return;
    bse_look(bse_fix);
    uint32_t const next = bse_fix->code;
    if (bse_fix->running) bse_fix->code = bse_fix->running;
    bse_event(bse_fix, event);
    bse_fix->code = next;
}

static void bse_run(bseFix_t *fix, uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        fix->frame++;
        globals.RunFrame();
        bse_look(fix);
    }
}

/* The log so far, without its leading space, and a new one from here on. */
static cstring_t bse_log(bseFix_t *fix) {
    static char out[sizeof(fix->log)];
    snprintf(out, sizeof(out), "%s", fix->log + (fix->log[0] == ' '));
    fix->log[0] = 0;
    return out;
}

/* A Peon `x` east of the Burrow; one aboard went in unheard. */
static void bse_peon(bseFix_t *fix, float x, bool aboard) {
    edict_t *peon = alloc_test_unit(MAKEFOURCC('o','p','e','o'), x, 0.0f);
    peon->s.player = 0, peon->targtype = TARG_GROUND, peon->stand = unit_stand, peon->svflags |= SVF_MONSTER;
    peon->movetype = MOVETYPE_STEP, peon->unitinfo.MoveSpeed = 190.0f, peon->unitinfo.TurnSpeed = 1.0f;
    peon->collision = 16.0f, peon->think = monster_think;
    peon->health.value = peon->health.max_value = 250.0f;
    gi.LinkEntity(peon);
    unit_stand(peon);
    if (aboard) T_ASSERT(S_CargoTryLoad(fix->burrow, peon));
    fix->aboard[fix->peons] = aboard;
    fix->peon[fix->peons++] = peon;
    fix->mark = level.events.write;
}

/* Player 0's finished Burrow at the origin with the stock backswing and no cast point. `cut` gives it a stop in every
 * EFFECT trigger. */
static void bse_begin(bseFix_t *fix, cstring_t abilities, bool cut) {
    static UnitWeapons_t const weapons = { .castBackSwing = 0.51f };
    static UnitAbilities_t list;
    memset(fix, 0, sizeof(*fix));
    reset_entities();
    setup_test_world();
    level.time = 5000;
    FOR_LOOP(i, 2) g_edicts[i].client = &game.clients[i], game.clients[i].ps.number = (uint32_t)i;
    fix->rows = parse_slk_string(bse_slk), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig("[Abtl]\nArt=BTNBattleStations.blp\nButtonpos=0,2\nOrder=battlestations\n"
                                     "[Astd]\nArt=BTNBacktoWork.blp\nButtonpos=1,2\nOrder=standdown\n"));
    edict_t *burrow = fix->burrow = alloc_test_unit(MAKEFOURCC('o','t','r','b'), 0.0f, 0.0f);
    list = (UnitAbilities_t){ .abilList = abilities };
    burrow->data.UnitAbilities = &list, burrow->data.UnitWeapons = &weapons;
    burrow->s.player = 0, burrow->stand = unit_stand, burrow->die = unit_die, burrow->think = monster_think;
    burrow->svflags |= SVF_MONSTER, burrow->aiflags |= AI_IMMOBILE, burrow->collision = 72.0f;
    burrow->health.value = burrow->health.max_value = 600.0f;
    gi.LinkEntity(burrow);
    unit_stand(burrow);
    level.started = level.scriptsStarted = true; /* the frames run the world and its events, so a script must be there */
    T_ASSERT(run_test_jass(cut ?
        "function bse_cut takes nothing returns nothing\n"
        "  call IssueImmediateOrder(GetTriggerUnit(), \"stop\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)\n"
        "  call TriggerAddAction(t, function bse_cut)\n"
        "endfunction\n" : "function main takes nothing returns nothing\nendfunction\n"));
    fix->mark = level.events.write;
    bse_fix = fix, S_TestChannelEnd = bse_heard;
}

static void bse_end(bseFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old), free_slk_rows(fix->rows);
    reset_entities();
}

static bool bse_order(bseFix_t *fix, uint32_t id) {
    if (id != BSE_STOP) fix->code = id == BSE_DOWN ? MAKEFOURCC('A','s','t','d') : MAKEFOURCC('A','b','t','l');
    bool const taken = G_ScriptImmediateOrder(fix->burrow, id);
    bse_look(fix);
    fix->running = fix->code;
    return taken;
}

static void bse_button(bseFix_t *fix, uint32_t code) {
    edict_t *clent = &g_edicts[0];
    abilityitem_t const item = S_AbilityItem(code);
    abilityCall_t const call = MAKE(abilityCall_t, .item = &item, .entity = clent);
    fix->code = clent->client->menu.ability_code = code;
    G_SelectEntity(clent->client, fix->burrow);
    S_AbilityMessage(fix->burrow, A_COMMAND, &call);
    bse_look(fix);
}

#define BSE_NOW(fix) ((int)G_ScriptCurrentOrderId((fix)->burrow))

/* Both end the same: the order stands for the backswing, then FINISH and ENDCAST. */
static void bse_ends(bseFix_t *fix, uint32_t id) {
    bse_run(fix, BSE_END - 1);
    T_STREQ(bse_log(fix), "");
    T_EQ(BSE_NOW(fix), (int)id);
    bse_run(fix, 1);
    T_ASSERT(strstr(bse_log(fix), "f n"));
    T_EQ(BSE_NOW(fix), 0);
}

TEST(wc3_burrow_spell_events, battlestations_is_a_cast_that_calls_the_peons) {
    bseFix_t fix;
    bse_begin(&fix, "Abun,Abtl,Astd", false);
    bse_peon(&fix, 900.0f, false), bse_peon(&fix, 1000.0f, false);
    T_ASSERT(bse_order(&fix, BSE_BATTLE));
    T_STREQ(bse_log(&fix), "o852099 c s e x0 b0 x1 b1");
    bse_ends(&fix, BSE_BATTLE);
    bse_run(&fix, 60);
    T_ASSERT(fix.aboard[0] && fix.aboard[1]);
    bse_end(&fix);
}

TEST(wc3_burrow_spell_events, standdown_is_a_cast_that_lets_the_peons_out) {
    bseFix_t fix;
    bse_begin(&fix, "Abun,Abtl,Astd", false);
    bse_peon(&fix, 150.0f, true), bse_peon(&fix, 150.0f, true);
    T_ASSERT(bse_order(&fix, BSE_DOWN));
    T_STREQ(bse_log(&fix), "o852113 c s e x0 x0 x1 x1 -0 -1");
    bse_ends(&fix, BSE_DOWN);
    bse_end(&fix);
}

/* 1.29.2's empty Burrow takes standdown all the same, and one with no Peon to call refuses battlestations unheard. */
TEST(wc3_burrow_spell_events, an_empty_burrow_stands_down_and_calls_nobody) {
    bseFix_t fix;
    bse_begin(&fix, "Abun,Abtl,Astd", false);
    T_ASSERT(!bse_order(&fix, BSE_BATTLE));
    T_STREQ(bse_log(&fix), "");
    T_EQ(BSE_NOW(&fix), 0);
    T_ASSERT(bse_order(&fix, BSE_DOWN));
    T_STREQ(bse_log(&fix), "o852113 c s e");
    bse_ends(&fix, BSE_DOWN);
    bse_end(&fix);
}

TEST(wc3_burrow_spell_events, a_stop_in_the_effect_trigger_leaves_the_peons_out) {
    bseFix_t fix;
    bse_begin(&fix, "Abun,Abtl,Astd", true);
    bse_peon(&fix, 900.0f, false);
    T_ASSERT(bse_order(&fix, BSE_BATTLE));
    bse_run(&fix, BSE_END + 1);
    cstring_t const log = bse_log(&fix);
    T_ASSERT(strstr(log, "o852099 c s e n o851972"));
    T_ASSERT(!strstr(log, " f") && !strstr(log, " b"));
    T_EQ(BSE_NOW(&fix), 0);
    bse_end(&fix);
}

TEST(wc3_burrow_spell_events, a_stop_in_the_effect_trigger_keeps_the_peons_in) {
    bseFix_t fix;
    bse_begin(&fix, "Abun,Abtl,Astd", true);
    bse_peon(&fix, 150.0f, true);
    T_ASSERT(bse_order(&fix, BSE_DOWN));
    bse_run(&fix, BSE_END + 1);
    cstring_t const log = bse_log(&fix);
    T_ASSERT(strstr(log, "o852113 c s e n o851972"));
    T_ASSERT(!strstr(log, " f") && !strstr(log, " x") && !strstr(log, " -"));
    T_ASSERT(fix.aboard[0]);
    bse_end(&fix);
}

/* The Peons are on their way: a stop ends the cast without FINISH, and they still come. */
TEST(wc3_burrow_spell_events, a_stop_in_the_backswing_ends_the_cast_alone) {
    bseFix_t fix;
    bse_begin(&fix, "Abun,Abtl,Astd", false);
    bse_peon(&fix, 900.0f, false);
    T_ASSERT(bse_order(&fix, BSE_BATTLE));
    bse_run(&fix, 2);
    bse_log(&fix);
    T_ASSERT(bse_order(&fix, BSE_STOP));
    bse_run(&fix, 1); /* the stop is the current order until its event ran */
    T_EQ(BSE_NOW(&fix), 0);
    bse_run(&fix, BSE_END);
    cstring_t const log = bse_log(&fix);
    T_ASSERT(strstr(log, "n o851972") && !strstr(log, " f"));
    bse_run(&fix, 60);
    T_ASSERT(fix.aboard[0]);
    bse_end(&fix);
}

/* 1.29.2 answers true to the order it is carrying out, raises nothing and calls no other Peon. */
TEST(wc3_burrow_spell_events, the_same_order_again_changes_nothing) {
    bseFix_t fix;
    bse_begin(&fix, "Abun,Abtl,Astd", false);
    bse_peon(&fix, 900.0f, false);
    T_ASSERT(bse_order(&fix, BSE_BATTLE));
    bse_run(&fix, 2);
    bse_log(&fix);
    bse_peon(&fix, 1000.0f, false);
    T_ASSERT(bse_order(&fix, BSE_BATTLE));
    T_STREQ(bse_log(&fix), "");
    bse_run(&fix, BSE_END - 2);
    T_STREQ(bse_log(&fix), "6: f n");
    T_ASSERT(bse_order(&fix, BSE_BATTLE)); /* and once it is over it calls that one */
    T_STREQ(bse_log(&fix), "o852099 c s e x1 b1");
    bse_run(&fix, BSE_END);
    bse_log(&fix);
    T_ASSERT(bse_order(&fix, BSE_DOWN));
    bse_log(&fix);
    T_ASSERT(bse_order(&fix, BSE_DOWN));
    T_STREQ(bse_log(&fix), "");
    bse_end(&fix);
}

/* The cut cast's ENDCAST comes before the new order's event (#3278). */
TEST(wc3_burrow_spell_events, each_cuts_the_others_cast) {
    bseFix_t fix;
    bse_begin(&fix, "Abun,Abtl,Astd", false);
    bse_peon(&fix, 150.0f, true), bse_peon(&fix, 900.0f, false);
    T_ASSERT(bse_order(&fix, BSE_BATTLE));
    bse_run(&fix, 2);
    T_STREQ(bse_log(&fix), "o852099 c s e x1 b1");
    T_ASSERT(bse_order(&fix, BSE_DOWN));
    T_ASSERT(strstr(bse_log(&fix), "n o852113 c s e x0 x0 -0"));
    T_EQ(BSE_NOW(&fix), BSE_DOWN);
    bse_run(&fix, 2);
    T_ASSERT(bse_order(&fix, BSE_BATTLE));
    T_ASSERT(strstr(bse_log(&fix), "n o852099 c s e x0 b0"));
    T_EQ(BSE_NOW(&fix), BSE_BATTLE);
    bse_end(&fix);
}

/* The Peons are out at once, so the Burrow has nothing to shoot with: the attack is refused and the cast goes on. */
TEST(wc3_burrow_spell_events, an_attack_refused_after_standdown_cuts_nothing) {
    bseFix_t fix;
    bse_begin(&fix, "Abun,Abtl,Astd", false);
    bse_peon(&fix, 150.0f, true);
    edict_t *foe = alloc_test_unit(MAKEFOURCC('h','f','o','o'), -300.0f, 0.0f);
    foe->s.player = 1, foe->targtype = TARG_GROUND, foe->svflags |= SVF_MONSTER;
    T_ASSERT(bse_order(&fix, BSE_DOWN));
    bse_log(&fix);
    bse_run(&fix, 2);
    T_ASSERT(!G_ScriptTargetOrder(fix.burrow, BSE_ATTACK, foe));
    T_EQ(BSE_NOW(&fix), BSE_DOWN);
    bse_run(&fix, BSE_END - 2);
    T_STREQ(bse_log(&fix), "6: f n");
    bse_end(&fix);
}

TEST(wc3_burrow_spell_events, the_burrows_death_ends_the_cast_without_finish) {
    bseFix_t fix;
    bse_begin(&fix, "Abun,Abtl,Astd", false);
    bse_peon(&fix, 900.0f, false);
    T_ASSERT(bse_order(&fix, BSE_BATTLE));
    bse_run(&fix, 2);
    bse_log(&fix);
    unit_die(fix.burrow, NULL);
    bse_run(&fix, BSE_END);
    cstring_t const log = bse_log(&fix);
    T_ASSERT(strstr(log, "n") && !strstr(log, " f"));
    bse_end(&fix);
}

/* Whether the Burrow's card shows `command` and it can be clicked. */
static bool bse_on_card(bseFix_t *fix, cstring_t command) {
    gameCommandButton_t buttons[16];
    uint8_t const count = G_GetCommandButtons(fix->burrow, buttons, (uint8_t)(sizeof(buttons) / sizeof(buttons[0])));
    FOR_LOOP(i, count) if (!strcmp(buttons[i].command, command)) return !buttons[i].disabled;
    return false;
}

TEST(wc3_burrow_spell_events, the_buttons_cast_with_the_orders_events) {
    bseFix_t fix;
    bse_begin(&fix, "Abun,Abtl,Astd", false);
    T_ASSERT(bse_on_card(&fix, "Abtl") && !bse_on_card(&fix, "Astd")); /* nobody to let out */
    bse_peon(&fix, 150.0f, true), bse_peon(&fix, 900.0f, false);
    T_ASSERT(bse_on_card(&fix, "Abtl") && bse_on_card(&fix, "Astd"));
    bse_button(&fix, MAKEFOURCC('A','b','t','l'));
    T_STREQ(bse_log(&fix), "o852099 c s e x1 b1");
    bse_button(&fix, MAKEFOURCC('A','b','t','l')); /* the same button again during the cast */
    T_STREQ(bse_log(&fix), "");
    bse_ends(&fix, BSE_BATTLE);
    bse_button(&fix, MAKEFOURCC('A','s','t','d'));
    T_ASSERT(strstr(bse_log(&fix), "o852113 c s e x0 x0"));
    bse_ends(&fix, BSE_DOWN);
    bse_end(&fix);
}

/* A map's Burrow without Stand Down still shows its button while occupied (hud_unit.c), which lets the Peons out. */
TEST(wc3_burrow_spell_events, the_button_works_on_a_burrow_without_stand_down) {
    bseFix_t fix;
    bse_begin(&fix, "Abun,Abtl", false);
    bse_peon(&fix, 150.0f, true);
    bse_button(&fix, MAKEFOURCC('A','s','t','d'));
    T_ASSERT(!fix.aboard[0]);
    bse_end(&fix);
}
#endif
