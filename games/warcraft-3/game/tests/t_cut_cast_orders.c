#ifdef BZ_TESTS
/* #3278: an order that cuts a begun cast. 1.29.2 raises the cast's ENDCAST inside the order, ahead of the order's own
 * event and with the spell's order still current (tools/parity/probes/cut-cast-orders.j). Ours raised it a frame later,
 * after that event and under the new order. The same spell ordered again changes nothing once its cast has begun, at
 * whatever target (recast-orders.j); ours cut the cast and began it anew.
 * The script logs every event of the caster:
 *   c CHANNEL, s CAST, e EFFECT, f FINISH, n ENDCAST, with the target and the caster's current order
 *   o, p, t: an order without a target, at a point and at a target
 *   d its death, and true or false: the answer of the native that gave the order
 * See docs/games/warcraft-3/spell-cast-phases.md. */
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

#define CUTO_X 512.0f // world x; the caster's place, which the script tells the units apart by
#define CUTO_Y 512.0f // world y; the caster's place
#define CUTO_POINT 2 // frames; into the 0.4 s cast point
#define CUTO_BACK 6 // frames; into the 0.5 s backswing that follows it
#define CUTO_CHAN 9 // frames; into Blizzard's channel, which begins at 0.4 s
#define CUTO_REST 12 // frames; past the end of any of these casts but the channel

/* The Mountain King's Storm Bolt and Thunder Clap, Blizzard without a cooldown, so that only its channel can refuse it
 * again, and Invisibility, which has none in the stock data. */
static char const cuto_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Rng1\"\nC;X5;K\"Area1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"Cool1\"\nC;X11;K\"BuffID1\"\nC;X12;K\"levels\"\n"
    "C;X13;K\"DataD1\"\nC;X14;K\"DataE1\"\n"
    "C;X1;Y2;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K\"air,ground,enemy,neutral,organic\"\nC;X4;K600\nC;X5;K0\nC;X6;K1\n"
    "C;X7;K1\nC;X8;K10\nC;X9;K0\nC;X10;K9\nC;X11;K\"BPSE\"\nC;X12;K1\n"
    "C;X1;Y3;K\"AHtc\"\nC;X2;K\"AHtc\"\nC;X3;K\"ground,enemy,neutral\"\nC;X4;K0\nC;X5;K100\nC;X6;K1\n"
    "C;X7;K1\nC;X8;K10\nC;X9;K0\nC;X10;K0\nC;X11;K\"BHtc\"\nC;X12;K1\n"
    "C;X1;Y4;K\"AHbz\"\nC;X2;K\"AHbz\"\nC;X3;K\"ground,enemy,neutral\"\nC;X4;K800\nC;X5;K200\nC;X6;K8\n"
    "C;X7;K8\nC;X8;K8\nC;X9;K1\nC;X10;K0\nC;X11;K\"BHbd\"\nC;X12;K1\n"
    "C;X1;Y5;K\"Aivs\"\nC;X2;K\"Aivs\"\nC;X3;K\"air,ground,friend,vuln,invu,organic\"\nC;X4;K600\nC;X5;K0\nC;X6;K60\n"
    "C;X7;K60\nC;X8;K0\nC;X9;K0\nC;X10;K0\nC;X11;K\"Binv\"\nC;X12;K1\n"
    "C;X1;Y6;K\"AInv\"\nC;X2;K\"AInv\"\nC;X8;K6\nC;X12;K1\nC;X13;K1\nC;X14;K1\n"
    "E\n";

static char const cuto_script[] =
    "globals\n"
    " unit a = null\n unit foe = null\n unit other = null\n unit friend = null\n"
    " string told = \"\"\n string mode = \"\"\n"
    "endglobals\n"
    "function tell takes string s returns nothing\n"
    " set told = told + \" \" + s\n"
    "endfunction\n"
    "function current takes nothing returns string\n"
    " if GetUnitCurrentOrder(a) == 0 then\n  return \"none\"\n endif\n"
    " return OrderId2String(GetUnitCurrentOrder(a))\n"
    "endfunction\n"
    "function called takes unit u returns string\n"
    " if u == null then\n  return \"none\"\n elseif u == a then\n  return \"self\"\n elseif u == foe then\n"
    "  return \"foe\"\n elseif u == other then\n  return \"other\"\n endif\n return \"friend\"\n"
    "endfunction\n"
    "function on_order takes nothing returns nothing\n"
    " local string s = \"o:\"\n"
    " if GetTriggerUnit() != a then\n  return\n endif\n"
    " if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then\n  set s = \"p:\"\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then\n  set s = \"t:\"\n endif\n"
    " call tell(s + OrderId2String(GetIssuedOrderId()))\n"
    "endfunction\n"
    "function on_death takes nothing returns nothing\n"
    " if GetTriggerUnit() == a then\n  call tell(\"d:\" + current())\n endif\n"
    "endfunction\n"
    "function on_spell takes nothing returns nothing\n"
    " local string s = \"n:\"\n"
    " if GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_CHANNEL then\n  set s = \"c:\"\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_CAST then\n  set s = \"s:\"\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_EFFECT then\n  set s = \"e:\"\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_FINISH then\n  set s = \"f:\"\n endif\n"
    " call tell(s + called(GetSpellTargetUnit()) + \":\" + current())\n"
    " if s == \"e:\" and mode == \"effectstop\" then\n  call IssueImmediateOrder(a, \"stop\")\n"
    " elseif s == \"n:\" and mode == \"endmove\" then\n  set mode = \"\"\n"
    "  call IssuePointOrder(a, \"move\", 100.0, 512.0)\n"
    " elseif s == \"n:\" and mode == \"endremove\" then\n  set mode = \"\"\n  call RemoveUnit(a)\n endif\n"
    "endfunction\n"
    "function back takes boolean ok returns nothing\n"
    " if ok then\n  call tell(\"true\")\n else\n  call tell(\"false\")\n endif\n"
    "endfunction\n"
    "function bolt takes nothing returns nothing\n call back(IssueTargetOrder(a, \"thunderbolt\", foe))\nendfunction\n"
    "function boltother takes nothing returns nothing\n call back(IssueTargetOrder(a, \"thunderbolt\", other))\nendfunction\n"
    "function boltbare takes nothing returns nothing\n call back(IssueImmediateOrder(a, \"thunderbolt\"))\nendfunction\n"
    "function clap takes nothing returns nothing\n call back(IssueImmediateOrder(a, \"thunderclap\"))\nendfunction\n"
    "function bliz takes nothing returns nothing\n call back(IssuePointOrder(a, \"blizzard\", 812.0, 512.0))\nendfunction\n"
    "function blizother takes nothing returns nothing\n call back(IssuePointOrder(a, \"blizzard\", 812.0, 700.0))\nendfunction\n"
    "function blizfar takes nothing returns nothing\n call back(IssuePointOrder(a, \"blizzard\", 1700.0, 512.0))\nendfunction\n"
    "function invis takes nothing returns nothing\n call back(IssueTargetOrder(a, \"invisibility\", friend))\nendfunction\n"
    "function invisself takes nothing returns nothing\n call back(IssueTargetOrder(a, \"invisibility\", a))\nendfunction\n"
    "function stop takes nothing returns nothing\n call back(IssueImmediateOrder(a, \"stop\"))\nendfunction\n"
    "function hold takes nothing returns nothing\n call back(IssueImmediateOrder(a, \"holdposition\"))\nendfunction\n"
    "function move takes nothing returns nothing\n call back(IssuePointOrder(a, \"move\", 100.0, 512.0))\nendfunction\n"
    "function strike takes nothing returns nothing\n call back(IssuePointOrder(a, \"attack\", 100.0, 512.0))\nendfunction\n"
    "function patrol takes nothing returns nothing\n call back(IssuePointOrder(a, \"patrol\", 100.0, 512.0))\nendfunction\n"
    "function fight takes nothing returns nothing\n call back(IssueTargetOrder(a, \"attack\", foe))\nendfunction\n"
    "function follow takes nothing returns nothing\n call back(IssueTargetOrder(a, \"move\", friend))\nendfunction\n"
    "function unknown takes nothing returns nothing\n call back(IssueImmediateOrder(a, \"divineshield\"))\nendfunction\n"
    "function kill takes nothing returns nothing\n call KillUnit(a)\n call tell(current())\nendfunction\n"
    "function remove takes nothing returns nothing\n call RemoveUnit(a)\n call tell(current())\nendfunction\n"
    "function effectstop takes nothing returns nothing\n set mode = \"effectstop\"\nendfunction\n"
    "function endmove takes nothing returns nothing\n set mode = \"endmove\"\nendfunction\n"
    "function endremove takes nothing returns nothing\n set mode = \"endremove\"\nendfunction\n"
    "function show takes nothing returns nothing\n call SetPlayerName(Player(0), told)\n set told = \"\"\nendfunction\n"
    "function on takes playerunitevent e, code c returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)\n"
    " call TriggerAddAction(t, c)\n"
    "endfunction\n"
    "function sort takes nothing returns nothing\n"
    " local unit u = GetEnumUnit()\n"
    " local boolean mine = GetOwningPlayer(u) == Player(0)\n"
    " if mine and GetUnitY(u) > 400.0 then\n  set a = u\n elseif mine then\n  set friend = u\n"
    " elseif GetUnitY(u) > 600.0 then\n  set other = u\n else\n  set foe = u\n endif\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " local group g = CreateGroup()\n"
    " call GroupEnumUnitsOfPlayer(g, Player(0), null)\n call ForGroup(g, function sort)\n"
    " call GroupEnumUnitsOfPlayer(g, Player(1), null)\n call ForGroup(g, function sort)\n"
    " call on(EVENT_PLAYER_UNIT_ISSUED_ORDER, function on_order)\n"
    " call on(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function on_order)\n"
    " call on(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function on_order)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_CAST, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_EFFECT, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_FINISH, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_DEATH, function on_death)\n"
    "endfunction\n";

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *caster, *foe, *other;
} cutoFix_t;

static edict_t *cuto_unit(uint32_t player, float x, float y) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1, .castPoint = 0.4f, .castBackSwing = 0.5f };
    static UnitAbilities_t const abilities = { .abilList = "AHtb,AHtc,AHbz,Aivs,AInv" };
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    ent->spawn_time = G_Time(), ent->s.player = player, ent->svflags |= SVF_MONSTER, ent->targtype = TARG_GROUND;
    ent->stand = unit_stand, ent->die = unit_die, ent->think = monster_think, ent->collision = 16.0f;
    ent->movetype = MOVETYPE_STEP, ent->unitinfo.MoveSpeed = 270.0f, ent->unitinfo.TurnSpeed = 0.6f;
    ent->health.value = ent->health.max_value = 1000.0f;
    ent->mana.value = ent->mana.max_value = 1000.0f;
    ent->data.UnitWeapons = &weapons, ent->data.UnitAbilities = &abilities;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 1, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.0f, .damagePoint = 0.3f, .range = 90.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(ent);
    unit_stand(ent);
    return ent;
}

/* Runs the script's function `name`. */
static void cuto_do(cstring_t name) {
    jass_callbyname(level.vm, name, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_cut_cast_orders: %s: %s\n", name, jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* The log since the last look, without its leading space. */
static cstring_t cuto_log(void) {
    cuto_do("show");
    cstring_t const told = game.clients[0].jass.name;
    return told + (told[0] == ' ');
}

static void cuto_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, globals.RunFrame();
}

/* Player 0's caster looking east at player 1's Footman 300 away; another stands 188 north of that one, a friend 300
 * south of the caster. */
static void cuto_begin(cutoFix_t *fix) {
    memset(fix, 0, sizeof(*fix));
    reset_test_state(); /* a script of its own for each scene */
    reset_entities();
    setup_test_world();
    level.time = 5000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) {
        g_edicts[i].client = &game.clients[i], game.clients[i].ps.number = (uint32_t)i;
        ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    }
    fix->rows = parse_slk_string(cuto_slk), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig("[AHtb]\nOrder=thunderbolt\n[AHtc]\nOrder=thunderclap\n[AHbz]\nOrder=blizzard\n"
                                     "[Aivs]\nOrder=invisibility\n"));
    fix->caster = cuto_unit(0, CUTO_X, CUTO_Y);
    fix->foe = cuto_unit(1, CUTO_X + 300.0f, CUTO_Y);
    fix->other = cuto_unit(1, CUTO_X + 300.0f, CUTO_Y + 188.0f);
    cuto_unit(0, CUTO_X, CUTO_Y - 300.0f);
    G_SetUnitFlag(fix->foe, UNIT_FLAG_PAUSED, true), G_SetUnitFlag(fix->other, UNIT_FLAG_PAUSED, true);
    level.started = level.scriptsStarted = true; /* the frames run the world and its events, so a script must be there */
    T_ASSERT(run_test_jass_reforged(cuto_script));
}

static void cuto_end(cutoFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old), free_slk_rows(fix->rows);
    reset_entities();
}

/* Orders `spell` and runs `frames` into its cast; what came until then is not looked at. */
static void cuto_cast(cstring_t spell, uint32_t frames) {
    cuto_do(spell);
    cuto_run(frames);
    cuto_log();
}

static struct { cstring_t give, log; } const cuto_orders[] = {
    { "stop", "o:stop true" },
    { "hold", "o:holdposition true" },
    { "move", "p:move true" },
    { "strike", "p:attack true" },
    { "patrol", "p:patrol true" },
    { "fight", "t:attack true" },
    { "follow", "t:move true" },
    { "clap", "o:thunderclap c:self:thunderclap s:self:thunderclap true" },
};

/* Every order against one phase of one cast: ENDCAST alone under the old order, the order's event, nothing after. */
static void cuto_every_order(cstring_t spell, uint32_t frames, cstring_t cut) {
    FOR_LOOP(i, sizeof(cuto_orders) / sizeof(cuto_orders[0])) {
        cutoFix_t fix;
        char want[160];
        cuto_begin(&fix);
        cuto_cast(spell, frames);
        cuto_do(cuto_orders[i].give);
        snprintf(want, sizeof(want), "%s %s", cut, cuto_orders[i].log);
        T_STREQ(cuto_log(), want);
        cuto_run(CUTO_REST);
        T_ASSERT(!strstr(cuto_log(), strrchr(cut, ':')));
        cuto_end(&fix);
    }
}

TEST(wc3_cut_cast_orders, an_order_in_the_cast_point_ends_the_cast_first) {
    cuto_every_order("bolt", CUTO_POINT, "n:foe:thunderbolt");
}

TEST(wc3_cut_cast_orders, an_order_in_the_backswing_ends_the_cast_first) {
    cuto_every_order("bolt", CUTO_BACK, "n:foe:thunderbolt");
}

TEST(wc3_cut_cast_orders, an_order_in_a_channel_ends_it_first) {
    cuto_every_order("bliz", CUTO_CHAN, "n:none:blizzard");
}

/* The spell the caster must walk to first ends the running cast at the order, not when it gets there. */
TEST(wc3_cut_cast_orders, a_spell_out_of_reach_ends_the_cast_first) {
    cutoFix_t fix;
    cuto_begin(&fix);
    cuto_cast("bolt", CUTO_POINT);
    cuto_do("blizfar");
    T_STREQ(cuto_log(), "n:foe:thunderbolt p:blizzard true");
    cuto_run(3);
    T_STREQ(cuto_log(), "");
    cuto_end(&fix);
}

TEST(wc3_cut_cast_orders, a_refused_order_cuts_nothing) {
    cutoFix_t fix;
    cuto_begin(&fix);
    cuto_cast("bolt", CUTO_POINT);
    cuto_do("unknown");
    T_STREQ(cuto_log(), "false");
    cuto_run(CUTO_REST);
    T_STREQ(cuto_log(), "e:foe:thunderbolt f:none:thunderbolt n:none:thunderbolt");
    cuto_end(&fix);
}

/* 1.29.2's cast point does not begin anew, whoever the second order names, so clicking twice loses no time. */
TEST(wc3_cut_cast_orders, the_same_spell_again_leaves_its_cast_alone) {
    static cstring_t const again[] = { "bolt", "boltother", "boltbare" };
    FOR_LOOP(i, sizeof(again) / sizeof(again[0])) {
        cutoFix_t fix;
        cuto_begin(&fix);
        cuto_cast("bolt", CUTO_POINT);
        cuto_do(again[i]);
        T_STREQ(cuto_log(), "true");
        cuto_run(4 - CUTO_POINT);
        T_STREQ(cuto_log(), "e:foe:thunderbolt");
        cuto_run(1);
        cuto_do(again[i]); /* in the backswing: refused for its cooldown */
        T_STREQ(cuto_log(), "false");
        cuto_run(4);
        T_STREQ(cuto_log(), "f:none:thunderbolt n:none:thunderbolt");
        cuto_end(&fix);
    }
}

TEST(wc3_cut_cast_orders, a_spell_without_a_cooldown_again_in_its_backswing_changes_nothing) {
    cutoFix_t fix;
    cuto_begin(&fix);
    cuto_do("invis");
    cuto_run(7); /* the turn to the friend in the south and the cast point */
    T_STREQ(cuto_log(), "t:invisibility true c:friend:invisibility s:friend:invisibility e:friend:invisibility");
    cuto_do("invisself");
    T_STREQ(cuto_log(), "true");
    cuto_run(6);
    T_STREQ(cuto_log(), "f:none:invisibility n:none:invisibility");
    cuto_end(&fix);
}

/* 1.29.2 answers false to a second Thunder Clap in its cast point and to a Blizzard in its channel, and goes on. */
TEST(wc3_cut_cast_orders, thunder_clap_and_a_channel_refuse_their_own_order) {
    cutoFix_t fix;
    cuto_begin(&fix);
    cuto_cast("clap", CUTO_POINT);
    cuto_do("clap");
    T_STREQ(cuto_log(), "false");
    cuto_run(4 - CUTO_POINT);
    T_STREQ(cuto_log(), "e:self:thunderclap");
    cuto_run(CUTO_REST);
    cuto_log();
    cuto_cast("bliz", CUTO_CHAN);
    cuto_do("blizother");
    T_STREQ(cuto_log(), "false");
    T_ASSERT(S_SpellIsChanneling(fix.caster));
    cuto_end(&fix);
}

/* Before the cast has begun its order is like any other: raised again, and the new target is taken. */
TEST(wc3_cut_cast_orders, the_same_spell_again_on_the_way_takes_the_new_target) {
    cutoFix_t fix;
    cuto_begin(&fix);
    fix.foe->s.origin2.x = fix.other->s.origin2.x = CUTO_X + 900.0f;
    gi.LinkEntity(fix.foe), gi.LinkEntity(fix.other);
    cuto_do("bolt");
    cuto_run(3);
    T_STREQ(cuto_log(), "t:thunderbolt true");
    cuto_do("boltother");
    T_STREQ(cuto_log(), "t:thunderbolt true");
    cuto_run(30);
    T_ASSERT(strstr(cuto_log(), "c:other:thunderbolt s:other:thunderbolt e:other:thunderbolt"));
    cuto_end(&fix);
}

TEST(wc3_cut_cast_orders, death_and_removal_end_the_cast_first) {
    static uint32_t const frames[] = { CUTO_POINT, CUTO_BACK };
    FOR_LOOP(i, sizeof(frames) / sizeof(frames[0])) {
        cutoFix_t fix;
        cuto_begin(&fix);
        cuto_cast("bolt", frames[i]);
        cuto_do("kill");
        T_STREQ(cuto_log(), "n:foe:thunderbolt d:none none");
        cuto_end(&fix);
        cuto_begin(&fix);
        cuto_cast("bolt", frames[i]);
        cuto_do("remove");
        T_STREQ(cuto_log(), "n:foe:thunderbolt none");
        cuto_run(2);
        T_STREQ(cuto_log(), "");
        cuto_end(&fix);
    }
}

/* A trigger's own order inside ENDCAST comes first and the outer one then replaces it; a caster it removes takes none. */
TEST(wc3_cut_cast_orders, a_trigger_acts_inside_the_cut) {
    cutoFix_t fix;
    cuto_begin(&fix);
    cuto_do("endmove");
    cuto_cast("bolt", CUTO_POINT);
    cuto_do("stop");
    T_STREQ(cuto_log(), "n:foe:thunderbolt p:move o:stop true");
    T_EQ(G_GetCurrentOrderId(fix.caster), 0u);
    cuto_end(&fix);
    cuto_begin(&fix);
    cuto_do("endremove");
    cuto_cast("bolt", CUTO_POINT);
    cuto_do("stop");
    T_STREQ(cuto_log(), "n:foe:thunderbolt false");
    cuto_end(&fix);
}

TEST(wc3_cut_cast_orders, a_stop_in_effect_ends_the_cast_inside_it) {
    cutoFix_t fix;
    cuto_begin(&fix);
    cuto_do("effectstop");
    cuto_cast("bolt", CUTO_POINT);
    cuto_run(4 - CUTO_POINT);
    T_STREQ(cuto_log(), "e:foe:thunderbolt n:foe:thunderbolt o:stop");
    cuto_run(CUTO_REST);
    T_STREQ(cuto_log(), "");
    cuto_end(&fix);
}

static edict_t *cuto_item(float x, float y) {
    edict_t *item = alloc_test_unit(MAKEFOURCC('r','a','t','f'), x, y);
    item->s.model = 1, item->movetype = MOVETYPE_NONE, item->targtype = TARG_ITEM;
    G_AddItem(item);
    G_GetItem(item)->inventory_slot = -1, G_GetItem(item)->in_world = true;
    G_GetItem(item)->droppable = G_GetItem(item)->droppable_set = true;
    gi.LinkEntity(item);
    return item;
}

/* The walks to an item, to a place to drop one and to a unit to hand it to, each of which takes the unit over itself. */
TEST(wc3_cut_cast_orders, an_item_order_ends_the_cast_first) {
    FOR_LOOP(i, 3) {
        cutoFix_t fix;
        cuto_begin(&fix);
        edict_t *item = cuto_item(CUTO_X - (i ? 0.0f : 400.0f), CUTO_Y), *friend = NULL;
        FILTER_EDICTS(ent, ent->s.player == 0 && ent != fix.caster && ent->svflags & SVF_MONSTER) friend = ent;
        T_NOT_NULL(friend);
        if (i) T_ASSERT(G_PickupItem(fix.caster, item));
        cuto_cast("bolt", CUTO_POINT);
        if (i == 0) T_ASSERT(G_OrderPickupItem(fix.caster, item));
        else if (i == 1) T_ASSERT(G_OrderDropItemAt(fix.caster, item, &MAKE(vec2_t, CUTO_X - 400.0f, CUTO_Y)));
        else T_ASSERT(G_OrderGiveItemTarget(fix.caster, item, friend));
        T_STREQ(cuto_log(), "n:foe:thunderbolt");
        T_ASSERT(!S_SpellIsCasting(fix.caster));
        T_NOT_NULL(fix.caster->goalentity);
        T_ASSERT(i != 2 || fix.caster->goalentity == friend);
        cuto_run(CUTO_REST);
        T_ASSERT(!strstr(cuto_log(), "thunderbolt"));
        T_ASSERT(Vector2_distance(&fix.caster->s.origin2, &MAKE(vec2_t, CUTO_X, CUTO_Y)) > 50.0f);
        cuto_end(&fix);
    }
}

static void cuto_button(cutoFix_t *fix, uint32_t code, edict_t *target) {
    edict_t *clent = &g_edicts[0];
    abilityitem_t const item = S_AbilityItem(code);
    abilityCall_t const call = MAKE(abilityCall_t, .item = &item, .entity = clent);
    clent->client->menu.ability_code = code;
    G_SelectEntity(clent->client, fix->caster);
    S_AbilityMessage(fix->caster, A_COMMAND, &call);
    if (target) S_SpellEntityTarget(clent, target);
    G_RunEventsNow();
}

/* A player's clicks follow the same rules as a script's orders. */
TEST(wc3_cut_cast_orders, a_click_cuts_or_leaves_the_cast_as_an_order_does) {
    cutoFix_t fix;
    cuto_begin(&fix);
    cuto_button(&fix, MAKEFOURCC('A','H','t','b'), fix.foe);
    T_STREQ(cuto_log(), "t:thunderbolt c:foe:thunderbolt s:foe:thunderbolt");
    cuto_run(CUTO_POINT);
    cuto_button(&fix, MAKEFOURCC('A','H','t','b'), fix.other);
    T_STREQ(cuto_log(), "");
    cuto_button(&fix, MAKEFOURCC('A','H','t','c'), NULL);
    T_STREQ(cuto_log(), "n:foe:thunderbolt o:thunderclap c:self:thunderclap s:self:thunderclap");
    cuto_button(&fix, MAKEFOURCC('A','H','t','c'), NULL);
    T_STREQ(cuto_log(), "");
    cuto_run(4);
    T_STREQ(cuto_log(), "e:self:thunderclap");
    cuto_end(&fix);
}
#endif
