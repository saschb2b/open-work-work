#ifdef BZ_TESTS
/* #3291: the spell events of an item used without a target. 1.29.2, measured with
 * tools/parity/probes/item-spell-events.j: a potion raises its slot's order, CHANNEL, CAST and EFFECT before anything is
 * applied, FINISH and ENDCAST after it, and the two use events last with the charge gone and the item still in its slot,
 * all under the slot's order and inside UnitUseItem. Ours raised no spell event and the use events with no order.
 * The script logs every event of the hero as a letter and what it reads: o the slot's order, S stop, p a point order,
 * c CHANNEL, s CAST, e EFFECT, f FINISH, n ENDCAST, U the player's and V the unit's use event, D death; then the current
 * order (u the slot's, m move, s stop, 0 none), the charges of the potion in slot one (- when it is not there) and the
 * life (h hurt, H healed, x dead). The answer of UnitUseItem and the state after it end the log.
 * See docs/games/warcraft-3/spell-cast-phases.md. */
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

/* The hero's inventory (AInv), a potion's 500 life (AIh1 of AIhe) and a rune's 500 life around it (APh1 of AIha). */
static char const isev_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"DataA1\"\nC;X6;K\"DataC1\"\n"
    "C;X7;K\"DataD1\"\nC;X8;K\"DataE1\"\nC;X9;K\"Area1\"\nC;X10;K\"Dur1\"\nC;X11;K\"HeroDur1\"\n"
    "C;X12;K\"Cool1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K1\nC;X4;K\"_\"\nC;X5;K6\nC;X6;K1\nC;X7;K1\nC;X8;K1\n"
    "C;Y3;X1;K\"AIh1\"\nC;X2;K\"AIhe\"\nC;X3;K1\nC;X4;K\"_\"\nC;X5;K500\nC;X12;K40\n"
    "C;Y4;X1;K\"APh1\"\nC;X2;K\"AIha\"\nC;X3;K1\nC;X4;K\"air,ground,friend,self\"\nC;X5;K500\nC;X9;K600\n"
    "C;Y5;X1;K\"AEtq\"\nC;X2;K\"AEtq\"\nC;X3;K1\nC;X4;K\"air,ground,friend,self\"\nC;X5;K0\nC;X9;K600\nC;X10;K30\nC;X11;K30\n"
    "E\n";
/* A potion of one charge and a rune, used up where it is picked up. */
static char const isev_item_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"abilList\"\nC;X4;K\"uses\"\nC;X5;K\"usable\"\nC;X6;K\"perishable\"\n"
    "C;X7;K\"powerup\"\n"
    "C;Y2;X1;K\"I0hp\"\nC;X2;K\"item.mdl\"\nC;X3;K\"AIh1\"\nC;X4;K1\nC;X5;K1\nC;X6;K1\nC;X7;K0\n"
    "C;Y3;X1;K\"I0ru\"\nC;X2;K\"item.mdl\"\nC;X3;K\"APh1\"\nC;X4;K1\nC;X5;K1\nC;X6;K1\nC;X7;K1\nE\n";

/* What the listener of an event does: `mode` is the action and the event's letter. */
#define ISEV_MODE(n) "function " #n " takes nothing returns nothing\n set mode = \"" #n "\"\nendfunction\n"

static char const isev_script[] =
    "globals\n unit a = null\n item it = null\n string told = \"\"\n string mode = \"\"\nendglobals\n"
    "function state takes nothing returns string\n"
    " local string s = \"?\"\n"
    " if GetUnitCurrentOrder(a) == 0 then\n  set s = \"0\"\n"
    " elseif GetUnitCurrentOrder(a) == 852008 then\n  set s = \"u\"\n"
    " elseif GetUnitCurrentOrder(a) == 851986 then\n  set s = \"m\"\n"
    " elseif GetUnitCurrentOrder(a) == 851972 then\n  set s = \"s\"\n endif\n"
    " if it != null and UnitItemInSlot(a, 0) == it then\n  set s = s + I2S(GetItemCharges(it))\n"
    " else\n  set s = s + \"-\"\n endif\n"
    " if GetUnitState(a, UNIT_STATE_LIFE) < 1.0 then\n  return s + \"x\"\n"
    " elseif GetUnitState(a, UNIT_STATE_LIFE) < 500.0 then\n  return s + \"h\"\n endif\n"
    " return s + \"H\"\n"
    "endfunction\n"
    "function seen takes string e returns nothing\n"
    " local string m = mode\n"
    " if GetTriggerUnit() != a then\n  return\n endif\n"
    " set told = told + \" \" + e + state()\n"
    " if m == \"stop_\" + e then\n  set mode = \"\"\n  call IssueImmediateOrder(a, \"stop\")\n"
    " elseif m == \"move_\" + e then\n  set mode = \"\"\n  call IssuePointOrder(a, \"move\", 900.0, 512.0)\n"
    " elseif m == \"kill_\" + e then\n  set mode = \"\"\n  call KillUnit(a)\n"
    " elseif m == \"drop_\" + e then\n  set mode = \"\"\n  call RemoveItem(it)\n"
    " elseif m == \"gone_\" + e then\n  set mode = \"\"\n  call RemoveUnit(a)\n"
    " elseif m == \"more_\" + e then\n  set mode = \"\"\n  call SetItemCharges(it, 3)\n"
    " elseif m == \"again_\" + e then\n  set mode = \"\"\n"
    "  if UnitUseItem(a, it) then\n   set told = told + \" twice\"\n  endif\n"
    " endif\n"
    "endfunction\n"
    "function on_order takes nothing returns nothing\n"
    " if GetIssuedOrderId() == 852008 then\n  call seen(\"o\")\n else\n  call seen(\"S\")\n endif\n"
    "endfunction\n"
    "function on_point takes nothing returns nothing\n call seen(\"p\")\nendfunction\n"
    "function on_death takes nothing returns nothing\n call seen(\"D\")\nendfunction\n"
    "function on_use takes nothing returns nothing\n"
    " if GetManipulatedItem() != it then\n  set told = told + \" wrong\"\n endif\n"
    " call seen(\"U\")\n"
    "endfunction\n"
    "function on_unit_use takes nothing returns nothing\n call seen(\"V\")\nendfunction\n"
    "function on_spell takes nothing returns nothing\n"
    " if GetSpellAbilityId() == 'AEtq' then\n"
    "  if GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_ENDCAST then\n   call seen(\"q\")\n  endif\n"
    "  return\n endif\n"
    " if GetSpellAbilityId() != 'AIh1' then\n  set told = told + \" wrong\"\n endif\n"
    " if GetSpellTargetUnit() != a and GetTriggerEventId() != EVENT_PLAYER_UNIT_SPELL_ENDCAST then\n"
    "  set told = told + \" nobody\"\n endif\n"
    " if GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_CHANNEL then\n  call seen(\"c\")\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_CAST then\n  call seen(\"s\")\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_EFFECT then\n  call seen(\"e\")\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_FINISH then\n  call seen(\"f\")\n"
    " else\n  call seen(\"n\")\n endif\n"
    "endfunction\n"
    "function drink takes nothing returns nothing\n"
    " if UnitUseItem(a, it) then\n  set told = told + \" true \" + state()\n"
    " else\n  set told = told + \" false \" + state()\n endif\n"
    "endfunction\n"
    "function walk takes nothing returns nothing\n call IssuePointOrder(a, \"move\", 900.0, 512.0)\nendfunction\n"
    "function calm takes nothing returns nothing\n"
    " call UnitAddAbility(a, 'AEtq')\n"
    " if IssueImmediateOrder(a, \"tranquility\") then\n  set told = \" calm\"\n endif\n"
    "endfunction\n"
    "function heal takes nothing returns nothing\n call SetUnitState(a, UNIT_STATE_LIFE, 5000.0)\nendfunction\n"
    "function rune takes nothing returns nothing\n"
    " set it = null\n call UnitAddItemById(a, 'I0ru')\n set told = told + \" \" + state()\n"
    "endfunction\n"
    ISEV_MODE(stop_c) ISEV_MODE(stop_e) ISEV_MODE(stop_n) ISEV_MODE(move_o) ISEV_MODE(move_c) ISEV_MODE(move_e)
    ISEV_MODE(move_n) ISEV_MODE(kill_c) ISEV_MODE(kill_e) ISEV_MODE(drop_o) ISEV_MODE(drop_c) ISEV_MODE(drop_e)
    ISEV_MODE(gone_e) ISEV_MODE(more_U) ISEV_MODE(again_c)
    "function show takes nothing returns nothing\n call SetPlayerName(Player(0), told)\n set told = \"\"\nendfunction\n"
    "function on takes playerunitevent e, code c returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)\n call TriggerAddAction(t, c)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " set a = CreateUnit(Player(0), 'Hpal', 512.0, 512.0, 0.0)\n"
    " set it = UnitAddItemById(a, 'I0hp')\n"
    " call on(EVENT_PLAYER_UNIT_ISSUED_ORDER, function on_order)\n"
    " call on(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function on_point)\n"
    " call on(EVENT_PLAYER_UNIT_DEATH, function on_death)\n"
    " call on(EVENT_PLAYER_UNIT_USE_ITEM, function on_use)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_CAST, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_EFFECT, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_FINISH, function on_spell)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function on_spell)\n"
    " call TriggerRegisterUnitEvent(t, a, EVENT_UNIT_USE_ITEM)\n"
    " call TriggerAddAction(t, function on_unit_use)\n"
    "endfunction\n";

typedef struct { slkTestData_t *rows[2], *old[2]; edict_t *hero; } isevFix_t;
static cstring_t const isev_tables[2] = { "AbilityData", "ItemData" };

/* Player 0's Paladin with 300 of 1000 life and the potion in slot one, and the script. */
static void isev_begin(isevFix_t *fix) {
    char const *const text[2] = { isev_ability_slk, isev_item_slk };
    memset(fix, 0, sizeof(*fix));
    reset_test_state(); /* a script of its own for each scene */
    reset_entities();
    setup_test_world();
    level.time = 5000;
    g_edicts[0].client = &game.clients[0], game.clients[0].ps.number = 0;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, 2) fix->rows[i] = parse_slk_string(text[i]), fix->old[i] = G_SetSLKRows(isev_tables[i], fix->rows[i]);
    level.started = level.scriptsStarted = true; /* the frames run the world and its events, so a script must be there */
    T_ASSERT(run_test_jass_reforged(isev_script));
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == MAKEFOURCC('H','p','a','l')) fix->hero = &g_edicts[i];
    T_ASSERT(fix->hero != NULL);
    if (!fix->hero) return;
    fix->hero->health.max_value = 1000.0f, fix->hero->health.value = 300.0f;
    fix->hero->targtype = TARG_GROUND; /* the fixture's UnitBalance has no targType column, and the rune asks */
}

static void isev_end(isevFix_t *fix) {
    reset_entities();
    FOR_LOOP(i, 2) G_SetSLKRows(isev_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

/* Runs the script's function `name`. */
static void isev_do(cstring_t name) {
    jass_callbyname(level.vm, name, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_item_spell_events: %s: %s\n", name, jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* The log since the last look, without its leading space. */
static cstring_t isev_log(void) {
    isev_do("show");
    cstring_t const told = game.clients[0].jass.name;
    return told + (told[0] == ' ');
}

/* The potion is drunk while the listener does what `mode` says (NULL: it only watches); the log must read `want`. */
static void isev_drink(cstring_t mode, cstring_t want) {
    isevFix_t fix;
    isev_begin(&fix);
    if (mode) isev_do(mode);
    isev_do("drink");
    cstring_t const told = isev_log();
    if (strcmp(told, want)) fprintf(stderr, "t_item_spell_events: %s: %s\n", mode ? mode : "watch", told);
    T_STREQ(told, want);
    isev_end(&fix);
}

TEST(wc3_item_spell_events, a_potion_raises_the_spell_events_around_its_effect) {
    isev_drink(NULL, "ou1h cu1h su1h eu1h fu1H nu1H Uu0H Vu0H true 0-H");
}

TEST(wc3_item_spell_events, a_refused_potion_raises_none) {
    isevFix_t fix;
    isev_begin(&fix);
    isev_do("heal");
    isev_do("drink");
    T_STREQ(isev_log(), "false 01H");
    isev_end(&fix);
}

/* A stop or a death cuts the use before its effect: ENDCAST comes ahead of it, the potion stays full. */
TEST(wc3_item_spell_events, a_stop_or_a_death_before_the_effect_keeps_the_potion) {
    isev_drink("stop_c", "ou1h cu1h nu1h Ss1h s01h e01h true 01h");
    isev_drink("stop_e", "ou1h cu1h su1h eu1h nu1h Ss1h true 01h");
    isev_drink("kill_c", "ou1h cu1h nu1x D01x s01x e01x true 01x");
    isev_drink("kill_e", "ou1h cu1h su1h eu1h nu1x D01x true 01x");
}

/* Another order cuts it too, but the hero is healed all the same and keeps the potion and the order. */
TEST(wc3_item_spell_events, a_move_during_the_use_heals_without_spending) {
    isev_drink("move_o", "ou1h pm1h true m1h");
    isev_drink("move_c", "ou1h cu1h nu1h pm1h sm1h em1h true m1H");
    isev_drink("move_e", "ou1h cu1h su1h eu1h nu1h pm1h true m1H");
}

/* The cooldown starts with the effect: a potion that healed under a move cannot heal again, one that was stopped can. */
TEST(wc3_item_spell_events, a_cut_use_cools_down_when_it_healed) {
    isevFix_t fix;
    isev_begin(&fix);
    isev_do("move_e");
    isev_do("drink");
    isev_do("show");
    isev_do("drink");
    T_STREQ(isev_log(), "false m1H");
    isev_end(&fix);
    isev_begin(&fix);
    isev_do("stop_e");
    isev_do("drink");
    isev_do("show");
    isev_do("drink");
    T_STREQ(isev_log(), "ou1h cu1h su1h eu1h fu1H nu1H Uu0H Vu0H true 0-H");
    isev_end(&fix);
}

/* After the effect the use is done: an order given at ENDCAST leaves the charge spent. */
TEST(wc3_item_spell_events, an_order_at_the_end_does_not_undo_the_use) {
    isev_drink("stop_n", "ou1h cu1h su1h eu1h fu1H nu1H Ss1H U00H V00H true 0-H");
    isev_drink("move_n", "ou1h cu1h su1h eu1h fu1H nu1H pm1H Um0H Vm0H true m-H");
}

/* RemoveItem of the potion in the middle: no use events; from CHANNEL on the hero is healed all the same. */
TEST(wc3_item_spell_events, a_potion_removed_during_its_use_raises_no_use_event) {
    isev_drink("drop_o", "ou1h true 0-h");
    isev_drink("drop_c", "ou1h cu1h nu1h su-h eu-h true 0-H");
    isev_drink("drop_e", "ou1h cu1h su1h eu1h nu1h true 0-H");
}

TEST(wc3_item_spell_events, a_hero_removed_at_the_effect_is_not_healed) {
    isev_drink("gone_e", "ou1h cu1h su1h eu1h nu1h true 01h");
}

/* A map that refills an item in its use event keeps it: the item is still in its slot there. */
TEST(wc3_item_spell_events, charges_given_in_the_use_event_keep_the_item) {
    isev_drink("more_U", "ou1h cu1h su1h eu1h fu1H nu1H Uu0H Vu3H true 03H");
}

/* The same potion cannot be drunk again out of its own events. */
TEST(wc3_item_spell_events, the_potion_is_not_drunk_twice_from_its_own_event) {
    isev_drink("again_c", "ou1h cu1h su1h eu1h fu1H nu1H Uu0H Vu0H true 0-H");
}

TEST(wc3_item_spell_events, the_use_ends_a_walk) {
    isevFix_t fix;
    isev_begin(&fix);
    isev_do("walk");
    isev_do("drink");
    T_STREQ(isev_log(), "pm1h ou1h cu1h su1h eu1h fu1H nu1H Uu0H Vu0H true 0-H");
    isev_end(&fix);
}

/* It is an order: the hero stands where he drank (tools/parity/probes/item-use-interrupt.j). He walked on with no
 * current order. */
TEST(wc3_item_spell_events, the_use_stops_the_hero) {
    isevFix_t fix;
    isev_begin(&fix);
    isev_do("walk");
    T_ASSERT(fix.hero->currentmove->think != ai_stand);
    isev_do("drink");
    T_ASSERT(fix.hero->currentmove->think == ai_stand);
    isev_end(&fix);
}

/* A walking hero who drinks beside an enemy turns on it at once: 1.29.2's hit it 0.6 s after the potion, about his turn
 * and damage point. */
TEST(wc3_item_spell_events, the_drinker_takes_on_an_enemy_at_once) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    isevFix_t fix;
    isev_begin(&fix);
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    edict_t *foe = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 512.0f, 602.0f);
    foe->spawn_time = G_Time(), foe->s.player = 1, foe->svflags |= SVF_MONSTER, foe->targtype = TARG_GROUND;
    foe->collision = 16.0f, foe->health.value = foe->health.max_value = 1000.0f;
    gi.LinkEntity(foe);
    unit_stand(foe);
    fix.hero->data.UnitWeapons = &weapons, fix.hero->runtime.acquisition_range = 500.0f;
    fix.hero->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 1,
        .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    isev_do("walk");
    isev_do("drink");
    T_EQ(fix.hero->goalentity, foe);
    T_ASSERT(fix.hero->currentmove->proc == CAbilityAttack);
    T_EQ(G_GetCurrentOrderId(fix.hero), 0u);
    isev_end(&fix);
}

/* A channeled spell ends ahead of the item's order; it went on under the drink. */
TEST(wc3_item_spell_events, the_use_ends_a_channel) {
    isevFix_t fix;
    isev_begin(&fix);
    T_ASSERT(G_TestPushAbilityConfig("[AEtq]\nOrder=tranquility\n"));
    isev_do("calm");
    channel_t const *cast = G_GetChannel(fix.hero);
    T_ASSERT(cast && cast->code == MAKEFOURCC('A','E','t','q'));
    isev_do("drink");
    T_STREQ(isev_log(), "calm q?1h ou1h cu1h su1h eu1h fu1H nu1H Uu0H Vu0H true 0-H");
    cast = G_GetChannel(fix.hero);
    T_ASSERT(!cast || !cast->code);
    G_TestPopAbilityConfig();
    isev_end(&fix);
}

/* A Blademaster who drinks is seen. */
TEST(wc3_item_spell_events, the_use_ends_a_wind_walk) {
    isevFix_t fix;
    isev_begin(&fix);
    heroabilitystatus_t *status = S_SpellApplyTimedStatus(fix.hero, "BOwk", 1, 20.0f);
    T_ASSERT(status != NULL);
    if (status) status->data = MAKEFOURCC('A','O','w','k');
    isev_do("drink");
    T_ASSERT(!unit_findstatus(fix.hero, MAKEFOURCC('B','O','w','k')));
    isev_end(&fix);
}

/* A rune heals as it is picked up, without any spell event. */
TEST(wc3_item_spell_events, a_rune_raises_none) {
    isevFix_t fix;
    isev_begin(&fix);
    isev_do("rune");
    cstring_t const told = isev_log();
    if (strcmp(told, "0-H")) fprintf(stderr, "t_item_spell_events: rune: %s\n", told);
    T_STREQ(told, "0-H");
    isev_end(&fix);
}

#endif
