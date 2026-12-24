#ifdef BZ_TESTS
/* #3342: the Blademaster from Mirror Image's effect until its own missile lands. In 1.29.2 it stays in its player's
 * selection, not in another's, shows an empty card, takes no order but a stop, whose event comes and which changes
 * nothing, keeps its items, is invulnerable, and regenerates nothing. Ours dropped it from the selection at each cast,
 * took its orders and carried them out once it landed, let scripts hurt it, and left it hidden and paused for good when
 * it was killed. Measured with
 * tools/parity/probes/input-mirror-select.j and mirror-hidden.j; see "While it is hidden" in
 * docs/games/warcraft-3/illusions.md. The unit is a Footman with the ability; its missiles wait 1 s (DataD).
 * #3080, #3350: its images meanwhile, and what becomes of them when it is removed (image-spots.j). */
#include "t_utils.h"
#include "hud/card_order.h"

#define MIH_CAST_FRAMES 20 // server frames of 100 ms within which the cast reaches its effect
#define MIH_LAND_FRAMES 20 // server frames of 100 ms within which the missiles land, DataD (10) and their flight
#define MIH_REGEN 10.0f // life and mana a second the unit has besides its type's own, enough to see in one frame

/* Mirror Image, an inventory of six, a healing potion's ability, and a Wand of Illusion's. */
static char const mih_rows[] =
    "ID;PWXL;N;E\nB;X13;Y5;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"DataD1\"\nC;X12;K\"BuffID1\"\n"
    "C;X13;K\"DataE1\"\n"
    "C;X1;Y2;K\"AOmi\"\nC;X2;K\"AOmi\"\nC;X3;K1\nC;X4;K0\nC;X5;K0\nC;X6;K60\nC;X7;K60\nC;X8;K1\nC;X9;K0\n"
    "C;X10;K2\nC;X11;K1\nC;X12;K\"BOmi\"\n"
    "C;X1;Y3;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K1\nC;X8;K6\nC;X10;K1\nC;X11;K1\nC;X13;K1\n"
    "C;X1;Y4;K\"AIh1\"\nC;X2;K\"AIhe\"\nC;X3;K1\nC;X8;K50\n"
    "C;X1;Y5;K\"AIil\"\nC;X2;K\"AIil\"\nC;X3;K1\nC;X6;K60\nC;X7;K60\nC;X8;K0\nC;X9;K2\nC;X12;K\"BIil\"\nE\n";
static char const mih_item_rows[] =
    "ID;PWXL;N;E\nB;X6;Y2;D0\n"
    "C;X1;Y1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"abilList\"\nC;X4;K\"uses\"\nC;X5;K\"usable\"\nC;X6;K\"perishable\"\n"
    "C;X1;Y2;K\"I0hp\"\nC;X2;K\"item.mdl\"\nC;X3;K\"AIh1\"\nC;X4;K1\nC;X5;K1\nC;X6;K1\nE\n";

static cstring_t const mih_script =
    "globals\n"
    "  unit u = null\n"
    "  unit friend = null\n"
    "  item potion = null\n"
    "  integer owner = 0\n"
    "  real life = 0.0\n"
    "  string seen = \"\"\n"
    "  string picked = \"\"\n"
    "  string world = \"\"\n"
    "endglobals\n"
    "function mih_order takes nothing returns nothing\n"
    "  if GetTriggerUnit() == u then\n"
    "    set seen = seen + \"u\" + I2S(GetIssuedOrderId()) + \" \"\n"
    "  elseif GetTriggerUnit() == friend then\n"
    "    set seen = seen + \"f\" + I2S(GetIssuedOrderId()) + \" \"\n"
    "  endif\n"
    "endfunction\n"
    "function mih_pick takes nothing returns nothing\n"
    "  set picked = picked + \"event \"\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
    "  call TriggerAddAction(t, function mih_order)\n"
    "  set t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SELECTED, null)\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DESELECTED, null)\n"
    "  call TriggerAddAction(t, function mih_pick)\n"
    "endfunction\n"
    "function mih_make takes nothing returns nothing\n"
    "  set u = CreateUnit(Player(owner), 'hfoo', 0.0, 0.0, 270.0)\n"
    "  call UnitAddAbility(u, 'AOmi')\n"
    "  call SetUnitAcquireRange(u, 0.0)\n"
    "endfunction\n"
    "function mih_theirs takes nothing returns nothing\n"
    "  set owner = 1\n"
    "  call mih_make()\n"
    "endfunction\n"
    "function mih_friend takes nothing returns nothing\n"
    "  set friend = CreateUnit(Player(0), 'hpea', 400.0, 0.0, 270.0)\n"
    "endfunction\n"
    "function mih_cast takes nothing returns nothing\n"
    "  call BJassAssert(IssueImmediateOrder(u, \"mirrorimage\"), \"cast\")\n"
    "endfunction\n"
    "function mih_clear takes nothing returns nothing\n"
    "  set seen = \"\"\n"
    "  set picked = \"\"\n"
    "endfunction\n"
    "function mih_check takes string expected returns nothing\n"
    "  call BJassAssert(seen == expected, \"seen \" + seen)\n"
    "  set seen = \"\"\n"
    "endfunction\n"
    "function mih_not_picked takes nothing returns nothing\n"
    "  call BJassAssert(picked == \"\", \"picked \" + picked)\n"
    "endfunction\n"
    "function mih_picked takes nothing returns nothing\n"
    "  call BJassAssert(picked == \"event \", \"picked \" + picked)\n"
    "endfunction\n"
    "function mih_select takes nothing returns nothing\n"
    "  call SelectUnit(u, true)\n"
    "endfunction\n"
    "function mih_refuses takes nothing returns nothing\n"
    "  call BJassAssert(not IssuePointOrder(u, \"move\", 100.0, -300.0), \"move\")\n"
    "  call BJassAssert(not IssuePointOrder(u, \"smart\", 100.0, -300.0), \"smart\")\n"
    "  call BJassAssert(not IssuePointOrder(u, \"attack\", 100.0, -300.0), \"attack\")\n"
    "  call BJassAssert(not IssueTargetOrder(u, \"move\", friend), \"move at a unit\")\n"
    "  call BJassAssert(not IssueImmediateOrder(u, \"holdposition\"), \"holdposition\")\n"
    "  call BJassAssert(not IssueImmediateOrder(u, \"mirrorimage\"), \"mirrorimage\")\n"
    "  call mih_check(\"\")\n"
    "endfunction\n"
    "function mih_orders takes nothing returns nothing\n"
    "  call mih_clear()\n"
    "  call mih_refuses()\n"
    "  call BJassAssert(IssueImmediateOrder(u, \"stop\"), \"stop\")\n"
    "  call mih_check(\"u851972 \")\n"
    "  call BJassAssert(GetUnitCurrentOrder(u) == 0, \"no order\")\n"
    "  call BJassAssert(IsUnitHidden(u), \"hidden\")\n"
    "endfunction\n"
    "function mih_pauses takes nothing returns nothing\n"
    "  call BJassAssert(not IsUnitPaused(u), \"not paused\")\n"
    "  call PauseUnit(u, true)\n"
    "  call BJassAssert(IsUnitPaused(u), \"paused\")\n"
    "  call PauseUnit(u, false)\n"
    "  call BJassAssert(not IsUnitPaused(u), \"let go\")\n"
    "  call mih_clear()\n"
    "  call mih_refuses()\n"
    "endfunction\n"
    "function mih_place takes nothing returns nothing\n"
    "  call mih_clear()\n"
    "  call SetUnitPosition(u, 200.0, 0.0)\n"
    "  call mih_check(\"u851972 \")\n"
    "  call BJassAssert(RAbsBJ(GetUnitX(u) - 200.0) < 40.0, \"moved\")\n"
    "endfunction\n"
    "function mih_hurt takes nothing returns nothing\n"
    "  set life = GetWidgetLife(u)\n"
    "  call BJassAssert(UnitDamageTarget(friend, u, 50.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, null), \"hit\")\n"
    "  call BJassAssert(GetWidgetLife(u) == life, \"unhurt\")\n"
    "  call SetWidgetLife(u, life - 10.0)\n"
    "  call BJassAssert(GetWidgetLife(u) == life - 10.0, \"set\")\n"
    "endfunction\n"
    "function mih_carry takes nothing returns nothing\n"
    "  call UnitAddAbility(u, 'AInv')\n"
    "  set potion = UnitAddItemById(u, 'I0hp')\n"
    "  call BJassAssert(UnitHasItem(u, potion), \"carried\")\n"
    "endfunction\n"
    "function mih_drink takes nothing returns nothing\n"
    "  call mih_clear()\n"
    "  call BJassAssert(not UnitUseItem(u, potion), \"use\")\n"
    "  call BJassAssert(UnitHasItem(u, potion), \"kept\")\n"
    "  call mih_check(\"\")\n"
    "endfunction\n"
    "function mih_drops_not takes nothing returns nothing\n"
    "  call mih_clear()\n"
    "  call BJassAssert(not UnitDropItemPoint(u, potion, 200.0, 0.0), \"drop\")\n"
    "  call BJassAssert(UnitHasItem(u, potion), \"kept\")\n"
    "  call mih_check(\"\")\n"
    "endfunction\n"
    "function mih_drinks takes nothing returns nothing\n"
    "  call BJassAssert(UnitUseItem(u, potion), \"use\")\n"
    "endfunction\n"
    "function mih_put_away takes nothing returns nothing\n"
    "  call ShowUnit(u, false)\n"
    "  call PauseUnit(u, true)\n"
    "endfunction\n"
    "function mih_no_order takes nothing returns nothing\n"
    "  call mih_check(\"\")\n"
    "endfunction\n"
    "function mih_kill takes nothing returns nothing\n"
    "  call KillUnit(u)\n"
    "endfunction\n"
    /* `world` is what the map hears of the units: who enters it, who is summoned, who dies. */
    "function mih_came takes nothing returns boolean\n"
    "  if IsUnitIllusion(GetFilterUnit()) and IsUnitHidden(GetFilterUnit()) then\n"
    "    set world = world + \"hidden \"\n"
    "  endif\n"
    "  set world = world + \"in, \"\n"
    "  return false\n"
    "endfunction\n"
    "function mih_told takes nothing returns nothing\n"
    "  if GetTriggerEventId() == EVENT_PLAYER_UNIT_DEATH then\n"
    "    if GetKillingUnit() != null then\n"
    "      set world = world + \"killed, \"\n"
    "    endif\n"
    "    set world = world + \"dead, \"\n"
    "  elseif GetSummonedUnit() == null then\n"
    "    set world = world + \"nobody, \"\n"
    "  elseif not IsUnitHidden(GetSummonedUnit()) then\n"
    "    set world = world + \"summoned, \"\n"
    "  endif\n"
    "endfunction\n"
    "function mih_watch takes nothing returns nothing\n"
    "  local region r = CreateRegion()\n"
    "  local trigger t = CreateTrigger()\n"
    "  call RegionAddRect(r, Rect(-900.0, -900.0, 900.0, 900.0))\n"
    "  call TriggerRegisterEnterRegion(CreateTrigger(), r, Filter(function mih_came))\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SUMMON, null)\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)\n"
    "  call TriggerAddAction(t, function mih_told)\n"
    "endfunction\n"
    "function mih_world takes string one, string other returns nothing\n"
    "  call BJassAssert(world == one or world == other, \"world \" + world)\n"
    "  set world = \"\"\n"
    "endfunction\n"
    "function mih_quiet takes nothing returns nothing\n"
    "  call mih_world(\"\", \"\")\n"
    "endfunction\n"
    "function mih_two_wait takes nothing returns nothing\n"
    "  call mih_world(\"hidden in, hidden in, \", \"\")\n"
    "endfunction\n"
    "function mih_two_land takes nothing returns nothing\n"
    "  call mih_world(\"summoned, nobody, \", \"nobody, summoned, \")\n"
    "endfunction\n"
    "function mih_kill_alone takes nothing returns nothing\n"
    "  set world = \"\"\n"
    "  call KillUnit(u)\n"
    "  call mih_world(\"dead, \", \"dead, \")\n"
    "endfunction\n"
    "function mih_remove takes nothing returns nothing\n"
    "  set world = \"\"\n"
    "  call RemoveUnit(u)\n"
    "  call mih_world(\"dead, \", \"dead, \")\n"
    "endfunction\n";

typedef struct {
    slkTestData_t *rows, *old, *items, *old_items;
    edict_t *player, *unit, *friend;
} mihFix_t;

static void mih_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
}

static void mih_frame(void) { level.time += FRAMETIME, globals.RunFrame(); }

static edict_t *mih_find(uint32_t type) {
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == type && !(ent->aiflags & AI_ILLUSION)) return ent;
    return NULL;
}

static uint32_t mih_images(edict_t const *unit) {
    uint32_t n = 0;
    FILTER_EDICTS(ent, ent->inuse && (ent->aiflags & AI_ILLUSION) && ent->owner == unit) n++;
    return n;
}

/* The unit, of player 0 or 1, and a Peasant of player 0 beside it. */
static mihFix_t mih_begin(uint32_t owner) {
    mihFix_t fix = { .rows = parse_slk_string(mih_rows), .items = parse_slk_string(mih_item_rows) };
    reset_entities(), setup_test_world();
    FOR_LOOP(i, 2) g_edicts[i].client = &game.clients[i], game.clients[i].ps.number = (uint32_t)i;
    currentplayer = NULL;
    fix.player = G_GetPlayerEntityByNumber(0), fix.player->client->connected = true;
    fix.old = G_SetSLKRows("AbilityData", fix.rows), fix.old_items = G_SetSLKRows("ItemData", fix.items);
    T_ASSERT(G_TestPushAbilityConfig("[AOmi]\nOrder=mirrorimage\nMissilespeed=1000\n"
                                     "[Errors]\nCantdropitem=Unable to drop this item.\n"));
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(mih_script));
    mih_call(owner ? "mih_theirs" : "mih_make");
    mih_call("mih_friend");
    fix.unit = mih_find(MAKEFOURCC('h','f','o','o')), fix.friend = mih_find(MAKEFOURCC('h','p','e','a'));
    T_NOT_NULL(fix.unit);
    T_NOT_NULL(fix.friend);
    fix.unit->health.max_value = 500.0f, fix.unit->health.value = 300.0f;
    fix.unit->mana.max_value = 500.0f, fix.unit->mana.value = 200.0f;
    fix.unit->unit_state->health_regen_bonus = fix.unit->unit_state->mana_regen_bonus = MIH_REGEN;
    return fix;
}

static void mih_end(mihFix_t *fix) {
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("ItemData", fix->old_items), G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->items), free_slk_rows(fix->rows);
}

/* Casts Mirror Image and runs to its effect, which hides the unit. */
static void mih_hide(mihFix_t *fix) {
    mih_call("mih_cast");
    for (uint32_t i = 0; i < MIH_CAST_FRAMES && !(fix->unit->s.renderfx & RF_HIDDEN); i++) mih_frame();
    T_ASSERT(S_MirrorImageHides(fix->unit));
}

static void mih_land(mihFix_t *fix) {
    for (uint32_t i = 0; i < MIH_LAND_FRAMES && (fix->unit->s.renderfx & RF_HIDDEN); i++) mih_frame();
    T_ASSERT(!(fix->unit->s.renderfx & RF_HIDDEN));
    T_ASSERT(!S_MirrorImageHides(fix->unit));
}

/* Selected, alone or with the Peasant, it is so till it lands and after. No selection event is raised, and a group key,
 * a box or F1, which ask G_UnitCanBeSelected, do not find it. */
static void mih_stays_selected(bool with_friend) {
    mihFix_t fix = mih_begin(0);
    gameClient_t *const client = fix.player->client;
    uint32_t frames = 0;
    G_SelectEntity(client, fix.unit);
    if (with_friend) G_SelectEntity(client, fix.friend);
    T_ASSERT(G_UnitCanBeSelected(client, fix.unit));
    mih_hide(&fix);
    mih_call("mih_clear");
    for (; frames < MIH_LAND_FRAMES && S_MirrorImageHides(fix.unit); frames++) {
        T_ASSERT(G_IsEntitySelected(client, fix.unit));
        T_ASSERT(!G_UnitCanBeSelected(client, fix.unit));
        mih_frame();
    }
    T_ASSERT(frames >= 10); /* it was hidden for DataD */
    T_ASSERT(!(fix.unit->s.renderfx & RF_HIDDEN));
    T_ASSERT(G_IsEntitySelected(client, fix.unit));
    T_ASSERT(G_UnitCanBeSelected(client, fix.unit));
    T_EQ(G_IsEntitySelected(client, fix.friend), with_friend);
    mih_call("mih_not_picked");
    mih_end(&fix);
}

TEST(wc3_mirror_image_hidden, it_stays_selected_and_cannot_be_selected) { mih_stays_selected(false); }
TEST(wc3_mirror_image_hidden, it_stays_selected_with_another_unit) { mih_stays_selected(true); }

/* An enemy who had it selected must find the real one again. */
TEST(wc3_mirror_image_hidden, another_players_leaves_the_selection) {
    mihFix_t fix = mih_begin(1);
    gameClient_t *const client = fix.player->client;
    G_SelectEntity(client, fix.unit);
    T_ASSERT(G_IsEntitySelected(client, fix.unit));
    mih_hide(&fix);
    T_ASSERT(!G_IsEntitySelected(client, fix.unit));
    mih_land(&fix);
    T_ASSERT(!G_IsEntitySelected(client, fix.unit));
    T_ASSERT(G_UnitCanBeSelected(client, fix.unit));
    mih_end(&fix);
}

/* A script's SelectUnit raises the event and selects nothing, then or later. */
TEST(wc3_mirror_image_hidden, SelectUnit_raises_the_event_alone) {
    mihFix_t fix = mih_begin(0);
    mih_hide(&fix);
    mih_call("mih_clear");
    mih_call("mih_select");
    mih_frame();
    mih_call("mih_picked");
    T_ASSERT(!G_IsEntitySelected(fix.player->client, fix.unit));
    mih_land(&fix);
    T_ASSERT(!G_IsEntitySelected(fix.player->client, fix.unit));
    mih_end(&fix);
}

TEST(wc3_mirror_image_hidden, its_card_is_empty_until_it_lands) {
    mihFix_t fix = mih_begin(0);
    gameCommandButton_t buttons[12];
    T_ASSERT(G_CollectCommandButtons(fix.unit, buttons, 12) > 0);
    mih_hide(&fix);
    T_EQ(G_CollectCommandButtons(fix.unit, buttons, 12), 0);
    mih_land(&fix);
    T_ASSERT(G_CollectCommandButtons(fix.unit, buttons, 12) > 0);
    mih_end(&fix);
}

/* A refused order does not move it once it has landed either. */
TEST(wc3_mirror_image_hidden, a_scripts_orders_are_refused_but_for_stop) {
    mihFix_t fix = mih_begin(0);
    vec2_t at;
    mih_hide(&fix);
    mih_call("mih_orders");
    mih_call("mih_pauses");
    T_ASSERT(S_MirrorImageHides(fix.unit)); /* PauseUnit(false) does not free it */
    mih_land(&fix);
    at = fix.unit->s.origin2;
    FOR_LOOP(i, 5) mih_frame();
    T_ASSERT(Vector2_distance(&at, &fix.unit->s.origin2) < 1.0f);
    T_ASSERT(!G_UnitHasFlag(fix.unit, UNIT_FLAG_PAUSED));
    T_EQ(G_GetCurrentOrderId(fix.unit), 0u);
    mih_end(&fix);
}

/* Its player stops it and a Peasant: both raise the event. A right-click on the ground is the Peasant's alone. */
TEST(wc3_mirror_image_hidden, of_the_players_orders_to_a_group_it_takes_stop) {
    mihFix_t fix = mih_begin(0);
    uint32_t from;
    G_SelectEntity(fix.player->client, fix.unit);
    G_SelectEntity(fix.player->client, fix.friend);
    mih_hide(&fix);
    from = level.events.write;
    G_ClientCommand(fix.player, 2, (cstring_t[]){ "button", "CmdStop" });
    FOR_LOOP(k, 2) {
        uint32_t stops = 0, clicks = 0;
        for (uint32_t i = from; i < level.events.write; i++) {
            gameEvent_t const *evt = G_QueuedEvent(i);
            if (evt->edict != (k ? fix.friend : fix.unit)) continue;
            stops += evt->type == EVENT_PLAYER_UNIT_ISSUED_ORDER && evt->value == G_OrderId("stop");
            clicks += evt->type == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER;
        }
        T_EQ(stops, 1u);
        T_EQ(clicks, 0u);
    }
    G_ClientCommand(fix.player, 3, (cstring_t[]){ "smartpoint", "400", "-300" });
    T_EQ(G_GetCurrentOrderId(fix.friend), G_OrderId("smart"));
    T_ASSERT(G_GetCurrentOrderId(fix.unit) != G_OrderId("smart"));
    mih_end(&fix);
}

TEST(wc3_mirror_image_hidden, SetUnitPosition_stops_and_moves_it) {
    mihFix_t fix = mih_begin(0);
    mih_hide(&fix);
    mih_call("mih_place");
    T_ASSERT(S_MirrorImageHides(fix.unit));
    mih_land(&fix);
    T_ASSERT(fix.unit->s.origin2.x < 150.0f); /* it lands round where it cast */
    mih_end(&fix);
}

/* A script's damage is a hit for nothing, SetWidgetLife works, and neither life nor mana comes back meanwhile. */
TEST(wc3_mirror_image_hidden, it_is_invulnerable_and_does_not_regenerate) {
    mihFix_t fix = mih_begin(0);
    T_ASSERT(!S_UnitInvulnerable(fix.unit));
    mih_hide(&fix);
    T_ASSERT(S_UnitInvulnerable(fix.unit));
    mih_call("mih_hurt");
    float const life = fix.unit->health.value, mana = fix.unit->mana.value;
    FOR_LOOP(i, 5) mih_frame();
    T_ASSERT(S_MirrorImageHides(fix.unit));
    T_FEQ(fix.unit->health.value, life, 0.001f);
    T_FEQ(fix.unit->mana.value, mana, 0.001f);
    mih_land(&fix);
    T_ASSERT(!S_UnitInvulnerable(fix.unit));
    FOR_LOOP(i, 5) mih_frame();
    T_ASSERT(fix.unit->health.value > life + 1.0f);
    T_ASSERT(fix.unit->mana.value > mana + 1.0f);
    mih_end(&fix);
}

/* Killed by a script while it is hidden, it lands as a body with no order, and its image comes with the life it had at
 * the cast. */
TEST(wc3_mirror_image_hidden, one_killed_meanwhile_lands_as_a_body_beside_its_image) {
    mihFix_t fix = mih_begin(0);
    edict_t *image = NULL;
    mih_hide(&fix);
    T_EQ(mih_images(fix.unit), 0u);
    mih_call("mih_kill");
    T_ASSERT(M_IsDead(fix.unit));
    mih_call("mih_clear");
    mih_land(&fix);
    FOR_LOOP(i, 2) mih_frame(); /* the farther missile */
    T_ASSERT(!G_UnitHasFlag(fix.unit, UNIT_FLAG_PAUSED));
    mih_call("mih_no_order");
    T_EQ(mih_images(fix.unit), 1u);
    FILTER_EDICTS(ent, ent->inuse && (ent->aiflags & AI_ILLUSION)) image = ent;
    T_NOT_NULL(image);
    if (image) T_ASSERT(!M_IsDead(image) && image->health.value >= 300.0f && image->health.value < 310.0f);
    mih_end(&fix);
}

/* #3080: when DataD is over there is an illusion for every spot, the unit's own included, hidden and at its place. Each
 * enters its regions then and is summoned when its missile lands. The one on the unit's spot goes as the unit lands, and
 * nobody hears of it. Ours made an image as its missile landed, so it entered and was summoned together. */
TEST(wc3_mirror_image_hidden, its_images_enter_hidden_before_they_are_summoned) {
    mihFix_t fix = mih_begin(0);
    fix.unit->facing = fix.unit->s.angle = DEG2RAD(45); /* both spots are farther than a missile flies in a frame */
    mih_call("mih_watch");
    mih_hide(&fix);
    mih_call("mih_quiet");
    for (uint32_t i = 0; i < MIH_LAND_FRAMES && !mih_images(fix.unit); i++) mih_frame();
    T_EQ(mih_images(fix.unit), 2u);
    FILTER_EDICTS(ent, ent->inuse && (ent->aiflags & AI_ILLUSION))
        T_ASSERT((ent->s.renderfx & RF_HIDDEN) && G_UnitHasFlag(ent, UNIT_FLAG_PAUSED));
    mih_call("mih_two_wait");
    mih_land(&fix);
    FOR_LOOP(i, 2) mih_frame();
    mih_call("mih_two_land");
    T_EQ(mih_images(fix.unit), 1u);
    FILTER_EDICTS(ent, ent->inuse && (ent->aiflags & AI_ILLUSION))
        T_ASSERT(!(ent->s.renderfx & RF_HIDDEN) && !G_UnitHasFlag(ent, UNIT_FLAG_PAUSED));
    mih_end(&fix);
}

/* The unit has landed beside its image, and a Wand of Illusion made one of the Peasant for it. */
static mihFix_t mih_with_images(edict_t **image, edict_t **wands) {
    mihFix_t fix = mih_begin(0);
    abilityitem_t const wand = S_AbilityItem(MAKEFOURCC('A','I','i','l'));
    spellTarget_t const at = { .type = SPELL_TARGET_UNIT, .entity = fix.friend };
    mih_hide(&fix);
    mih_land(&fix);
    FOR_LOOP(i, 2) mih_frame();
    T_ASSERT(S_AbilityMessage(fix.unit, A_EXECUTE, &MAKE(abilityCall_t, .item = &wand, .target = &at)));
    FILTER_EDICTS(ent, ent->inuse && (ent->aiflags & AI_ILLUSION))
        *(ent->class_id == fix.unit->class_id ? image : wands) = ent;
    mih_frame();
    mih_call("mih_watch");
    return fix;
}

/* #3350: RemoveUnit takes the images along. Each dies within the call, without a killer, and cannot be seen from then on.
 * The wand's illusion fights on. */
TEST(wc3_mirror_image_hidden, removed_it_takes_its_images_along) {
    edict_t *image = NULL, *wands = NULL;
    mihFix_t fix = mih_with_images(&image, &wands);
    T_ASSERT(image && wands);
    if (image && wands) {
        mih_call("mih_remove");
        T_ASSERT(M_IsDead(image) && (image->s.renderfx & RF_HIDDEN));
        FOR_LOOP(i, 10) mih_frame();
        T_ASSERT(!fix.unit->inuse && wands->inuse && !M_IsDead(wands));
    }
    mih_end(&fix);
}

TEST(wc3_mirror_image_hidden, killed_it_leaves_its_images) {
    edict_t *image = NULL, *wands = NULL;
    mihFix_t fix = mih_with_images(&image, &wands);
    T_ASSERT(image && wands);
    if (image && wands) {
        mih_call("mih_kill_alone");
        FOR_LOOP(i, 10) mih_frame();
        T_ASSERT(!M_IsDead(image) && !M_IsDead(wands));
    }
    mih_end(&fix);
}

/* The potion on show in its bag is not drunk, by a click or by a script. */
TEST(wc3_mirror_image_hidden, it_uses_no_item) {
    mihFix_t fix = mih_begin(0);
    mih_call("mih_carry");
    mih_hide(&fix);
    float const life = fix.unit->health.value;
    mih_call("mih_drink");
    G_UseItem(fix.unit, 0);
    T_NOT_NULL(G_InventoryItem(fix.unit, 0));
    T_FEQ(fix.unit->health.value, life, 0.001f);
    mih_land(&fix);
    mih_call("mih_drinks");
    T_NULL(G_InventoryItem(fix.unit, 0));
    T_ASSERT(fix.unit->health.value >= life + 50.0f);
    mih_end(&fix);
}

static struct { bool ours; char line[64]; } mih_error; /* what was sent to the player's error line */
static void mih_error_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type == PF_BYTE && data && *(int32_t const *)data == WC3_LAYER_COMMAND_ERROR) mih_error.ours = true;
    if (type == PF_UIFRAME && data && mih_error.ours && frame->text)
        snprintf(mih_error.line, sizeof(mih_error.line), "%s", frame->text);
}
static void mih_error_unicast(edict_t *ent) { (void)ent, mih_error.ours = false; }

/* Nor is it put down: 1.29.2 answers the right-click on it with "Unable to drop this item." Ours sent the unit off with
 * it once it had landed. */
TEST(wc3_mirror_image_hidden, it_puts_no_item_down) {
    mihFix_t fix = mih_begin(0);
    gameClient_t *const client = fix.player->client;
    void (*const old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*const old_unicast)(edict_t *) = gi.unicast;
    cstring_t drag[] = { "itemdrag", "0" };
    mih_call("mih_carry");
    mih_hide(&fix);
    G_SelectEntity(client, fix.unit);
    memset(&mih_error, 0, sizeof(mih_error));
    gi.Write = mih_error_write, gi.unicast = mih_error_unicast;
    G_ClientCommand(fix.player, 2, drag);
    gi.Write = old_write, gi.unicast = old_unicast;
    T_STREQ(mih_error.line, "Unable to drop this item.");
    T_NULL(client->menu.dragged_item);
    mih_call("mih_drops_not");
    mih_land(&fix);
    T_NOT_NULL(G_InventoryItem(fix.unit, 0));
    G_ClientCommand(fix.player, 2, drag);
    T_ASSERT(client->menu.dragged_item && client->menu.dragged_item == G_InventoryItem(fix.unit, 0));
    memset(&client->menu, 0, sizeof(client->menu));
    G_CommandErrorReset();
    mih_end(&fix);
}

/* A unit with the ability that a script hides and pauses is just that: it regenerates, and leaves the selection. */
TEST(wc3_mirror_image_hidden, a_unit_put_away_by_a_script_is_not_meant) {
    mihFix_t fix = mih_begin(0);
    G_SelectEntity(fix.player->client, fix.unit);
    mih_call("mih_put_away");
    T_ASSERT(!S_MirrorImageHides(fix.unit));
    T_ASSERT(!S_UnitInvulnerable(fix.unit));
    mih_frame();
    T_ASSERT(!G_IsEntitySelected(fix.player->client, fix.unit));
    mih_end(&fix);
}
#endif
