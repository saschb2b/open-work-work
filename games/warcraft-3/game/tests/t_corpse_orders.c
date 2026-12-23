#ifdef BZ_TESTS
/* #3215: the Meat Wagon's Get Corpse and Drop All Corpses are casts in 1.29.2, with the unit's cast point and backswing,
 * spell events and an order that lasts as long (tools/parity/probes/corpse-orders.j, corpse-orders-late.j,
 * corpse-orders-reach.j, input-corpse-buttons.j). Ours refused "loadcorpse", did nothing on "unloadallcorpses", and its
 * buttons loaded and dropped at once without an event.
 * The log holds what the wagon and its corpses did, each group behind the frame it came in (frame 0 is the order):
 *   o, p, t and an id: an order without a target, at a point, at a corpse
 *   c CHANNEL, s CAST, e EFFECT, f FINISH, n ENDCAST, with the corpse's number and @x when the event names a point
 *   L a corpse's loaded event, + a corpse aboard, - a corpse let out
 * See docs/games/warcraft-3/exhume-corpses.md. */
#include "t_utils.h"
#include "../skills/s_channel_end.h"
#include "../skills/s_skills.h"
#include "../units/corpse_decay.h"
#include "../units/script_order.h"

#define MWC_AMEL MAKEFOURCC('A','m','e','l') // rawcode; Get Corpse
#define MWC_LOAD 852050 // order id; loadcorpse
#define MWC_AUTO 852051 // order id; switches Get Corpse's autocast on
#define MWC_INSTANT 852053 // order id; loadcorpseinstant, Get Corpse's button
#define MWC_DROP 852054 // order id; unloadallcorpses
#define MWC_UNLOAD 852047 // order id; unload
#define MWC_MOVE 851986 // order id; move
#define MWC_STOP 851972 // order id; stop
#define MWC_MAX 9 // corpses of a test; one more than the wagon holds

/* The stock rows' numbers: Sch2's Dur1 is the time between two corpses let out, DataA1 how many it holds. */
static char const mwc_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"Rng1\"\nC;Y1;X5;K\"DataA1\"\n"
    "C;Y1;X6;K\"Dur1\"\nC;Y1;X7;K\"levels\"\nC;Y1;X8;K\"Area1\"\n"
    "C;Y2;X1;K\"Sch2\"\nC;Y2;X2;K\"Amtc\"\nC;Y2;X3;K\"dead\"\nC;Y2;X4;K160\nC;Y2;X5;K8\nC;Y2;X6;K0.5\nC;Y2;X7;K1\nC;Y2;X8;K250\n"
    "C;Y3;X1;K\"Amel\"\nC;Y3;X2;K\"Amel\"\nC;Y3;X3;K\"ground,dead,nonhero\"\nC;Y3;X4;K100\nC;Y3;X6;K0\nC;Y3;X7;K1\nC;Y3;X8;K600\n"
    "C;Y4;X1;K\"Amed\"\nC;Y4;X2;K\"Amed\"\nC;Y4;X6;K0\nC;Y4;X7;K1\nE\n";

static char const mwc_types[] =
    "ID;PWXL;N;EBB;Y2;X4\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"deathType\"\nC;Y1;X3;K\"targType\"\nC;Y1;X4;K\"cargoSize\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K3\nC;Y2;X3;K\"ground\"\nC;Y2;X4;K1\nE\n";

typedef struct {
    slkTestData_t *rows, *old, *types, *old_types;
    edict_t *wagon, *corpse[MWC_MAX];
    uint32_t corpses, mark, frame, shown;
    bool aboard[MWC_MAX];
    char log[512];
} mwcFix_t;

/* One entry of the log, `text` and the corpse's number, behind its frame's number when it is the frame's first. */
static void mwc_add(mwcFix_t *fix, cstring_t text, edict_t const *corpse, gameEvent_t const *event) {
    size_t len = strlen(fix->log);
    if (fix->shown != fix->frame) len += (size_t)snprintf(fix->log + len, sizeof(fix->log) - len, " %u:", (unsigned)fix->frame);
    fix->shown = fix->frame;
    len += (size_t)snprintf(fix->log + len, sizeof(fix->log) - len, " %s", text);
    FOR_LOOP(i, fix->corpses)
        if (corpse && fix->corpse[i] == corpse) len += (size_t)snprintf(fix->log + len, sizeof(fix->log) - len, "%d", (int)i);
    if (corpse == fix->wagon) len += (size_t)snprintf(fix->log + len, sizeof(fix->log) - len, "w");
    if (event && event->has_point) snprintf(fix->log + len, sizeof(fix->log) - len, "@%d", (int)event->point.x);
}

/* What happened since the last look: the events in their order, then the corpses that came aboard or went out. */
static void mwc_look(mwcFix_t *fix) {
    static struct { EVENTTYPE type; cstring_t name; } const spells[] = {
        { EVENT_PLAYER_UNIT_SPELL_CHANNEL, "c" },
        { EVENT_PLAYER_UNIT_SPELL_CAST, "s" },
        { EVENT_PLAYER_UNIT_SPELL_EFFECT, "e" },
        { EVENT_PLAYER_UNIT_SPELL_FINISH, "f" },
        { EVENT_PLAYER_UNIT_SPELL_ENDCAST, "n" },
    };
    char text[16];
    for (; fix->mark < level.events.write; fix->mark++) {
        gameEvent_t const *event = G_QueuedEvent(fix->mark);
        char const kind = event->type == EVENT_PLAYER_UNIT_ISSUED_ORDER ? 'o' :
            event->type == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER ? 'p' :
            event->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER ? 't' : 0;
        if (event->type == EVENT_PLAYER_UNIT_LOADED) mwc_add(fix, "L", event->edict, NULL);
        if (event->edict != fix->wagon) continue;
        if (kind) snprintf(text, sizeof(text), "%c%d%s", kind, (int)event->value, kind == 't' ? "/" : "");
        if (kind) mwc_add(fix, text, event->source, NULL);
        FOR_LOOP(i, sizeof(spells) / sizeof(spells[0]))
            if (event->type == spells[i].type) mwc_add(fix, spells[i].name, event->source, event);
    }
    FOR_LOOP(i, fix->corpses) {
        bool const now = fix->corpse[i]->inuse && S_CorpseCargoIsStored(fix->corpse[i]);
        if (now != fix->aboard[i]) mwc_add(fix, now ? "+" : "-", fix->corpse[i], NULL);
        fix->aboard[i] = now;
    }
}

/* A cut cast's ENDCAST runs inside the order and never enters the queue (#3278). */
static mwcFix_t *mwc_fix;
static void mwc_heard(gameEvent_t const *event) {
    if (event->type != EVENT_PLAYER_UNIT_SPELL_ENDCAST) return;
    mwc_look(mwc_fix);
    mwc_add(mwc_fix, "n", event->source, event);
}

static void mwc_run(mwcFix_t *fix, uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        fix->frame++;
        globals.RunFrame();
        mwc_look(fix);
    }
}

/* The log so far, without its leading space, and a new one from here on. */
static cstring_t mwc_log(mwcFix_t *fix) {
    static char out[sizeof(fix->log)];
    snprintf(out, sizeof(out), "%s", fix->log + (fix->log[0] == ' '));
    fix->log[0] = 0;
    return out;
}

static void mwc_corpse(mwcFix_t *fix, float x, float y) {
    edict_t *corpse = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    corpse->s.player = 0, corpse->targtype = TARG_GROUND, corpse->collision = 31.0f;
    corpse->svflags |= SVF_MONSTER | SVF_DEADMONSTER;
    corpse->health.value = 0.0f;
    gi.LinkEntity(corpse);
    fix->corpse[fix->corpses++] = corpse;
}

/* Player 0's wagon at the origin, looking along +x, with the stock cast point, backswing and collision. */
static void mwc_begin(mwcFix_t *fix) {
    static UnitAbilities_t const abilities = { .abilList = "Sch2,Amel,Amed" };
    static UnitWeapons_t const weapons = { .castPoint = 0.5f, .castBackSwing = 0.51f };
    memset(fix, 0, sizeof(*fix));
    reset_entities();
    setup_test_world();
    level.time = 5000;
    FOR_LOOP(i, 2) g_edicts[i].client = &game.clients[i], game.clients[i].ps.number = (uint32_t)i;
    fix->rows = parse_slk_string(mwc_abilities), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    fix->types = parse_slk_string(mwc_types), fix->old_types = G_SetSLKRows("UnitData", fix->types);
    T_ASSERT(G_TestPushAbilityConfig("[Amel]\nArt=BTNGetCorpse.blp\nButtonpos=0,2\nOrder=loadcorpse\n"
                                     "[Amed]\nArt=BTNDropCorpse.blp\nButtonpos=1,2\nOrder=unloadcorpse\n"));
    edict_t *wagon = fix->wagon = alloc_test_unit(MAKEFOURCC('u','m','t','w'), 0, 0);
    wagon->spawn_time = G_Time();
    wagon->data.UnitAbilities = &abilities, wagon->data.UnitWeapons = &weapons;
    wagon->s.player = 0, wagon->targtype = TARG_GROUND, wagon->svflags |= SVF_MONSTER;
    wagon->movetype = MOVETYPE_STEP, wagon->collision = 48.0f, wagon->unitinfo.MoveSpeed = 220.0f;
    wagon->unitinfo.TurnSpeed = 0.4f;
    wagon->runtime.acquisition_range = 1150.0f;
    wagon->stand = unit_stand, wagon->die = unit_die, wagon->think = monster_think;
    gi.LinkEntity(wagon);
    unit_stand(wagon);
    level.started = level.scriptsStarted = true; /* the frames run the world and its events, so a script must be there */
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    fix->mark = level.events.write;
    mwc_fix = fix, S_TestChannelEnd = mwc_heard;
}

static void mwc_end(mwcFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old), G_SetSLKRows("UnitData", fix->old_types);
    free_slk_rows(fix->rows), free_slk_rows(fix->types);
    reset_entities();
}

/* One corpse at (x, y) and the wagon. */
static void mwc_begin_at(mwcFix_t *fix, float x, float y) {
    mwc_begin(fix);
    mwc_corpse(fix, x, y);
}

/* `count` corpses aboard, unheard. */
static void mwc_begin_full(mwcFix_t *fix, uint32_t count) {
    mwc_begin(fix);
    FOR_LOOP(i, count) {
        mwc_corpse(fix, 60.0f, 0.0f);
        T_ASSERT(S_CorpseCargoTryLoad(fix->wagon, fix->corpse[i]));
        fix->aboard[i] = true;
    }
    fix->mark = level.events.write;
}

static bool mwc_at(mwcFix_t *fix, uint32_t id, edict_t *target) {
    bool const taken = G_ScriptTargetOrder(fix->wagon, id, target);
    mwc_look(fix);
    return taken;
}

static bool mwc_bare(mwcFix_t *fix, uint32_t id) {
    bool const taken = G_ScriptImmediateOrder(fix->wagon, id);
    mwc_look(fix);
    return taken;
}

static bool mwc_point(mwcFix_t *fix, uint32_t id, float x, float y) {
    bool held;
    bool const taken = G_ScriptPointOrder(fix->wagon, id, &MAKE(vec2_t, x, y), &held);
    mwc_look(fix);
    return taken;
}

static bool mwc_button(mwcFix_t *fix, uint32_t code) {
    edict_t *clent = &g_edicts[0];
    abilityitem_t const item = S_AbilityItem(code);
    abilityCall_t const call = MAKE(abilityCall_t, .item = &item, .entity = clent);
    clent->client->menu.ability_code = code;
    G_SelectEntity(clent->client, fix->wagon);
    bool const taken = S_AbilityMessage(fix->wagon, A_COMMAND, &call);
    mwc_look(fix);
    return taken;
}

#define MWC_NOW(fix) ((int)G_ScriptCurrentOrderId((fix)->wagon))

/* The log of a cast that an order cut: ENDCAST and then the order's event (`end`), without FINISH, and nothing loaded or
 * let out after it. */
static void mwc_cut(mwcFix_t *fix, cstring_t end) {
    cstring_t const log = mwc_log(fix), cut = strstr(log, end);
    T_ASSERT(!strstr(log, " f") && !strstr(log, " L") && !strstr(log, " +"));
    T_ASSERT(cut && !strstr(cut, " -"));
}

TEST(wc3_corpse_orders, loadcorpse_takes_the_corpse_after_the_cast_point) {
    mwcFix_t fix;
    mwc_begin_at(&fix, 100.0f, 0.0f);
    T_ASSERT(mwc_at(&fix, MWC_LOAD, fix.corpse[0]));
    T_STREQ(mwc_log(&fix), "t852050/0 c0@100 s0@100");
    mwc_run(&fix, 10);
    T_STREQ(mwc_log(&fix), "5: e0@100 L0 +0");
    T_EQ(MWC_NOW(&fix), MWC_LOAD);
    mwc_run(&fix, 1);
    T_STREQ(mwc_log(&fix), "11: f n");
    T_EQ(MWC_NOW(&fix), 0);
    mwc_end(&fix);
}

/* 1.29.2 stopped 177 short of the corpse: Get Corpse's range beyond both collisions. */
TEST(wc3_corpse_orders, loadcorpse_walks_into_range_under_its_order) {
    mwcFix_t fix;
    mwc_begin_at(&fix, 500.0f, 0.0f);
    T_ASSERT(mwc_at(&fix, MWC_LOAD, fix.corpse[0]));
    T_STREQ(mwc_log(&fix), "t852050/0");
    for (int i = 0; i < 40 && !fix.log[0]; i++) {
        T_EQ(MWC_NOW(&fix), MWC_LOAD);
        mwc_run(&fix, 1);
    }
    T_ASSERT(strstr(mwc_log(&fix), "c0@500 s0@500"));
    float const x = fix.wagon->s.origin2.x;
    T_ASSERT(x >= 321.0f && x < 345.0f);
    mwc_run(&fix, 5);
    T_ASSERT(strstr(mwc_log(&fix), "e0@500 L0 +0"));
    T_FEQ(fix.wagon->s.origin2.x, x, 0.01f);
    mwc_run(&fix, 6);
    T_EQ(MWC_NOW(&fix), 0);
    mwc_end(&fix);
}

static gameCommandButton_t mwc_card_button(mwcFix_t *fix, cstring_t code) {
    gameCommandButton_t button = { 0 };
    T_ASSERT(G_BuildCommandButton(fix->wagon, code, false, 0, &button));
    return button;
}

/* #3277: 1.29.2 frames Get Corpse, not Move, on the walk its button starts and during the cast (input-corpse-buttons.j,
 * shots s5 and s1c). */
TEST(wc3_corpse_orders, the_button_is_lit_on_the_walk_and_in_the_cast) {
    mwcFix_t fix;
    mwc_begin_at(&fix, 700.0f, 0.0f);
    T_ASSERT(!mwc_card_button(&fix, "Amel").engaged);
    T_ASSERT(mwc_button(&fix, MWC_AMEL));
    bool cast = false;
    for (int i = 0; i < 80 && MWC_NOW(&fix); i++) {
        T_ASSERT(mwc_card_button(&fix, "Amel").engaged);
        T_ASSERT(!mwc_card_button(&fix, STR_CmdStop).engaged);
        T_EQ(mwc_card_button(&fix, STR_CmdMove).active, UINT8_MAX); /* the client would light a walk's Move by it */
        mwc_run(&fix, 1);
        cast |= strstr(fix.log, "c0") != NULL;
    }
    T_ASSERT(cast && S_CorpseCargoIsStored(fix.corpse[0]));
    T_ASSERT(!mwc_card_button(&fix, "Amel").engaged);
    mwc_end(&fix);
}

TEST(wc3_corpse_orders, the_wagon_turns_to_the_corpse_before_it_begins) {
    mwcFix_t fix;
    mwc_begin_at(&fix, -100.0f, 0.0f);
    T_ASSERT(mwc_at(&fix, MWC_LOAD, fix.corpse[0]));
    T_STREQ(mwc_log(&fix), "t852050/0");
    mwc_run(&fix, 20);
    T_ASSERT(S_CorpseCargoIsStored(fix.corpse[0]));
    mwc_end(&fix);
}

/* 1.29.2 names the corpse and no point here, as when the wagon orders itself. */
TEST(wc3_corpse_orders, loadcorpseinstant_names_no_point) {
    mwcFix_t fix;
    mwc_begin_at(&fix, 100.0f, 0.0f);
    T_ASSERT(mwc_at(&fix, MWC_INSTANT, fix.corpse[0]));
    mwc_run(&fix, 11);
    T_STREQ(mwc_log(&fix), "t852053/0 c0 s0 5: e0 L0 +0 11: f n");
    mwc_end(&fix);
}

TEST(wc3_corpse_orders, the_autocast_orders_the_wagon_to_the_corpse) {
    mwcFix_t fix;
    mwc_begin_at(&fix, 100.0f, 0.0f);
    T_ASSERT(mwc_bare(&fix, MWC_AUTO));
    T_STREQ(mwc_log(&fix), "o852051");
    for (int i = 0; i < 40 && !fix.log[0]; i++) mwc_run(&fix, 1);
    T_ASSERT(strstr(mwc_log(&fix), "t852050/0 c0 s0"));
    T_EQ(MWC_NOW(&fix), MWC_LOAD);
    mwc_run(&fix, 5);
    T_ASSERT(strstr(mwc_log(&fix), "e0 L0 +0"));
    mwc_end(&fix);
}

/* 1.29.2's wagon ordered to attack a Farm left a corpse 280 away alone for the 9 s it was watched. */
TEST(wc3_corpse_orders, the_autocast_leaves_an_ordered_wagon_alone) {
    mwcFix_t fix;
    mwc_begin_at(&fix, 200.0f, 200.0f);
    T_ASSERT(mwc_bare(&fix, MWC_AUTO));
    T_ASSERT(mwc_point(&fix, MWC_MOVE, -900.0f, 0.0f));
    mwc_log(&fix);
    mwc_run(&fix, 35);
    T_STREQ(mwc_log(&fix), "");
    T_EQ(MWC_NOW(&fix), MWC_MOVE);
    mwc_end(&fix);
}

/* An enemy's corpse is taken like one's own; its loaded event goes to its owner. */
TEST(wc3_corpse_orders, loadcorpse_takes_an_enemys_corpse) {
    mwcFix_t fix;
    mwc_begin_at(&fix, 100.0f, 0.0f);
    fix.corpse[0]->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    T_ASSERT(mwc_at(&fix, MWC_LOAD, fix.corpse[0]));
    mwc_run(&fix, 11);
    T_STREQ(mwc_log(&fix), "t852050/0 c0@100 s0@100 5: e0@100 L0 +0 11: f n");
    mwc_end(&fix);
}

/* Each is refused without an event in 1.29.2. */
TEST(wc3_corpse_orders, what_is_no_order_for_a_corpse_is_refused) {
    mwcFix_t fix;
    mwc_begin_at(&fix, 100.0f, 0.0f);
    edict_t *living = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 100.0f, 100.0f);
    living->svflags |= SVF_MONSTER, living->targtype = TARG_GROUND;
    gi.LinkEntity(living);
    T_ASSERT(!mwc_at(&fix, MWC_LOAD, living));
    T_ASSERT(!mwc_at(&fix, MWC_INSTANT, living));
    T_ASSERT(!mwc_at(&fix, G_OrderId("smart"), fix.corpse[0]));
    T_ASSERT(!mwc_bare(&fix, MWC_LOAD));
    T_ASSERT(!mwc_point(&fix, MWC_LOAD, 100.0f, 0.0f));
    T_ASSERT(!mwc_point(&fix, MWC_DROP, 100.0f, 0.0f));
    mwc_run(&fix, 3);
    T_STREQ(mwc_log(&fix), "");
    mwc_end(&fix);
}

/* 1.29.2 refused a Footman killed 2 s before, whose death time is 3 s, and took one killed 3.5 s before. */
TEST(wc3_corpse_orders, a_unit_in_its_death_time_is_no_corpse_yet) {
    mwcFix_t fix;
    mwc_begin_at(&fix, 100.0f, 0.0f);
    umove_t *const lies = fix.corpse[0]->currentmove;
    unit_setmove(fix.corpse[0], &unit_move_death);
    T_ASSERT(!mwc_at(&fix, MWC_LOAD, fix.corpse[0]));
    T_ASSERT(!mwc_button(&fix, MWC_AMEL));
    T_STREQ(mwc_log(&fix), "");
    fix.corpse[0]->currentmove = lies;
    T_ASSERT(mwc_at(&fix, MWC_LOAD, fix.corpse[0]));
    mwc_end(&fix);
}

TEST(wc3_corpse_orders, a_full_wagon_refuses_another_corpse) {
    mwcFix_t fix;
    mwc_begin_full(&fix, 8);
    mwc_corpse(&fix, 100.0f, 0.0f);
    T_ASSERT(!mwc_at(&fix, MWC_LOAD, fix.corpse[8]));
    T_ASSERT(!mwc_button(&fix, MWC_AMEL));
    T_STREQ(mwc_log(&fix), "");
    mwc_end(&fix);
}

TEST(wc3_corpse_orders, a_stop_in_the_effect_trigger_leaves_the_corpse) {
    mwcFix_t fix;
    mwc_begin_at(&fix, 100.0f, 0.0f);
    T_ASSERT(run_test_jass(
        "function cut takes nothing returns nothing\n"
        "  call IssueImmediateOrder(GetTriggerUnit(), \"stop\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)\n"
        "  call TriggerAddAction(t, function cut)\n"
        "endfunction\n"));
    fix.mark = level.events.write;
    T_ASSERT(mwc_at(&fix, MWC_LOAD, fix.corpse[0]));
    mwc_run(&fix, 12);
    mwc_cut(&fix, " n0@100 o851972");
    T_ASSERT(!S_CorpseCargoIsStored(fix.corpse[0]));
    mwc_end(&fix);
}

/* The first corpse goes with the effect, the others one at a time while the order ends. */
TEST(wc3_corpse_orders, unloadallcorpses_lets_them_out_one_by_one) {
    mwcFix_t fix;
    mwc_begin_full(&fix, 3);
    T_ASSERT(mwc_bare(&fix, MWC_DROP));
    T_STREQ(mwc_log(&fix), "o852054 c s");
    mwc_run(&fix, 10);
    T_STREQ(mwc_log(&fix), "5: e -0 10: -1");
    T_EQ(MWC_NOW(&fix), MWC_DROP);
    mwc_run(&fix, 20);
    T_STREQ(mwc_log(&fix), "11: f n 15: -2");
    T_EQ(MWC_NOW(&fix), 0);
    T_ASSERT(!(fix.corpse[2]->s.renderfx & RF_HIDDEN));
    mwc_end(&fix);
}

TEST(wc3_corpse_orders, an_empty_wagon_casts_unloadallcorpses_too) {
    mwcFix_t fix;
    mwc_begin(&fix);
    T_ASSERT(mwc_bare(&fix, MWC_DROP));
    mwc_run(&fix, 10);
    T_EQ(MWC_NOW(&fix), MWC_DROP);
    mwc_run(&fix, 1);
    T_STREQ(mwc_log(&fix), "o852054 c s 5: e 11: f n");
    T_EQ(MWC_NOW(&fix), 0);
    mwc_end(&fix);
}

TEST(wc3_corpse_orders, an_order_during_the_cast_keeps_the_rest_aboard) {
    mwcFix_t fix;
    mwc_begin_full(&fix, 3);
    T_ASSERT(mwc_bare(&fix, MWC_DROP));
    mwc_run(&fix, 7);
    mwc_log(&fix);
    T_ASSERT(mwc_bare(&fix, MWC_STOP));
    mwc_run(&fix, 20);
    mwc_cut(&fix, " n o851972");
    T_ASSERT(mwc_bare(&fix, MWC_DROP));
    mwc_run(&fix, 7);
    mwc_log(&fix);
    T_ASSERT(mwc_point(&fix, MWC_MOVE, 0.0f, 300.0f));
    mwc_run(&fix, 20);
    mwc_cut(&fix, " n p851986");
    T_EQ(G_GetCargo(fix.wagon)->count, 1);
    mwc_end(&fix);
}

/* Once the cast is over the wagon may drive on and still lets the last one out; a stop keeps it. */
TEST(wc3_corpse_orders, after_the_cast_only_a_stop_ends_the_unloading) {
    mwcFix_t fix;
    mwc_begin_full(&fix, 3);
    T_ASSERT(mwc_bare(&fix, MWC_DROP));
    mwc_run(&fix, 13);
    mwc_log(&fix);
    T_ASSERT(mwc_point(&fix, MWC_MOVE, 0.0f, 300.0f));
    mwc_run(&fix, 4);
    T_STREQ(mwc_log(&fix), "13: p851986 15: -2");
    T_EQ(MWC_NOW(&fix), MWC_MOVE);
    mwc_end(&fix);

    mwc_begin_full(&fix, 3);
    T_ASSERT(mwc_bare(&fix, MWC_DROP));
    mwc_run(&fix, 13);
    mwc_log(&fix);
    T_ASSERT(mwc_bare(&fix, MWC_STOP));
    mwc_run(&fix, 20);
    T_STREQ(mwc_log(&fix), "13: o851972");
    T_ASSERT(S_CorpseCargoIsStored(fix.corpse[2]));
    mwc_end(&fix);
}

/* 1.29.2 answers true, raises nothing and goes on with the first. */
TEST(wc3_corpse_orders, unloadallcorpses_again_changes_nothing) {
    mwcFix_t fix;
    mwc_begin_full(&fix, 3);
    T_ASSERT(mwc_bare(&fix, MWC_DROP));
    mwc_run(&fix, 7);
    mwc_log(&fix);
    T_ASSERT(mwc_bare(&fix, MWC_DROP));
    mwc_run(&fix, 13);
    T_STREQ(mwc_log(&fix), "10: -1 11: f n 15: -2");
    mwc_end(&fix);
}

TEST(wc3_corpse_orders, a_wagon_that_dies_lets_all_of_them_out) {
    mwcFix_t fix;
    mwc_begin_full(&fix, 3);
    T_ASSERT(mwc_bare(&fix, MWC_DROP));
    mwc_run(&fix, 13);
    fix.wagon->health.value = 0.0f;
    fix.wagon->die(fix.wagon, fix.wagon);
    mwc_run(&fix, 5);
    FOR_LOOP(i, 3) T_ASSERT(!S_CorpseCargoIsStored(fix.corpse[i]));
    mwc_end(&fix);
}

/* The corpses still to come out are in the save: the loaded wagon goes on letting them out. */
TEST(wc3_corpse_orders, a_begun_unloading_survives_a_save) {
    cstring_t const filename = Test_TempPath("corpse-orders.bin");
    mwcFix_t fix;
    mwc_begin_full(&fix, 3);
    T_ASSERT(mwc_bare(&fix, MWC_DROP));
    mwc_run(&fix, 13); /* the cast is over, one corpse is left */
    mwc_log(&fix);
    T_ASSERT(WriteGame(filename));
    T_ASSERT(mwc_bare(&fix, MWC_STOP));
    T_ASSERT(ReadGame(filename));
    remove(filename);
    T_ASSERT(S_CorpseCargoIsStored(fix.corpse[2]));
    FOR_LOOP(i, 5) level.time += FRAMETIME, globals.RunFrame();
    T_ASSERT(!S_CorpseCargoIsStored(fix.corpse[2]));
    mwc_end(&fix);
}

/* "unload" at one of them: no spell, and that one is out on the next step. */
TEST(wc3_corpse_orders, unload_lets_out_the_corpse_it_names) {
    mwcFix_t fix;
    mwc_begin_full(&fix, 3);
    T_ASSERT(mwc_at(&fix, MWC_UNLOAD, fix.corpse[1]));
    mwc_run(&fix, 10);
    T_STREQ(mwc_log(&fix), "t852047/1 1: -1");
    T_EQ(MWC_NOW(&fix), 0);
    mwc_end(&fix);
}

/* Get Corpse's button takes the nearest corpse without a cursor: an order without a target, then the cast. */
TEST(wc3_corpse_orders, the_get_corpse_button_orders_the_nearest) {
    mwcFix_t fix;
    mwc_begin_at(&fix, 170.0f, 0.0f);
    mwc_corpse(&fix, 100.0f, 0.0f);
    T_ASSERT(mwc_button(&fix, MWC_AMEL));
    T_ASSERT(!g_edicts[0].client->menu.on_entity_selected);
    mwc_run(&fix, 20);
    T_STREQ(mwc_log(&fix), "o852053 c1 s1 5: e1 L1 +1 11: f n");
    mwc_end(&fix);
}

/* A script's "loadcorpseinstant" without a target is the button's order. Both look as far as the autocast, 1150 between
 * the edges: a corpse 1200 away is taken, one 1300 away is not (corpse-orders-reach.j). */
TEST(wc3_corpse_orders, the_button_looks_as_far_as_the_autocast) {
    static struct { float far; bool taken; } const rows[] = { { 100.0f, true }, { 1200.0f, true }, { 1300.0f, false } };
    FOR_LOOP(i, sizeof(rows) / sizeof(rows[0])) {
        FOR_LOOP(button, 2) {
            mwcFix_t fix;
            mwc_begin_at(&fix, rows[i].far, 0.0f);
            T_EQ(button ? mwc_button(&fix, MWC_AMEL) : mwc_bare(&fix, MWC_INSTANT), rows[i].taken);
            T_EQ(!strncmp(mwc_log(&fix), "o852053", 7), rows[i].taken);
            T_EQ(MWC_NOW(&fix), rows[i].taken ? MWC_INSTANT : 0);
            mwc_end(&fix);
        }
    }
    mwcFix_t fix;
    mwc_begin(&fix);
    T_ASSERT(!mwc_bare(&fix, MWC_INSTANT)); /* no corpse at all */
    T_STREQ(mwc_log(&fix), "");
    mwc_end(&fix);
}

/* Whether the wagon's command card shows the button of `code`. */
static bool mwc_shows(mwcFix_t *fix, cstring_t code) {
    gameCommandButton_t buttons[12];
    uint8_t const count = G_GetCommandButtons(fix->wagon, buttons, 12);
    FOR_LOOP(i, count) if (!strcmp(buttons[i].command, code)) return true;
    return false;
}

/* 1.29.2's card has Drop All Corpses only while there is one aboard (input-corpse-buttons.j, s1 and s2). */
TEST(wc3_corpse_orders, an_empty_wagon_shows_no_drop_button) {
    mwcFix_t fix;
    mwc_begin_at(&fix, 100.0f, 0.0f);
    T_ASSERT(mwc_shows(&fix, "Amel"));
    T_ASSERT(!mwc_shows(&fix, "Amed"));
    T_ASSERT(S_CorpseCargoTryLoad(fix.wagon, fix.corpse[0]));
    T_ASSERT(mwc_shows(&fix, "Amel"));
    T_ASSERT(mwc_shows(&fix, "Amed"));
    mwc_end(&fix);
}

TEST(wc3_corpse_orders, the_drop_button_gives_the_scripts_order) {
    mwcFix_t fix;
    mwc_begin_full(&fix, 2);
    T_ASSERT(mwc_button(&fix, MAKEFOURCC('A','m','e','d')));
    mwc_run(&fix, 20);
    T_STREQ(mwc_log(&fix), "o852054 c s 5: e -0 10: -1 11: f n");
    mwc_end(&fix);
}
#endif
