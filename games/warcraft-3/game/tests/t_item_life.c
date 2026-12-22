#ifdef BZ_TESTS
/*
 * t_item_life.c - items have hit points and units attack them (#2988, #3025). Measured in 1.29.2
 * (tools/parity/probes/item-life.j, item-death.j, item-use-death.j, item-attack.j): ItemData's HP, the unit's death
 * threshold, a widget death event before the native returns, a dead item that stays where it lies, and damage taken
 * whole. Ours answered 0 for every item's life, raised nothing and refused the attack order.
 */
#include "t_utils.h"
#include "../player/click_target.h"

bool check_jass(cstring_t func);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

#define ITL_ITEM WC3_TARGET_FLAG_ITEM
#define ITL_GROUND WC3_TARGET_FLAG_GROUND

/* Claws (a plain item), a one-charge scroll and a tome, each with the stock 75 hit points. */
static char const itl_items[] =
    "ID;PWXL;N;EBB;Y4;X9\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"abilList\"\nC;Y1;X4;K\"usable\"\nC;Y1;X5;K\"powerup\"\n"
    "C;Y1;X6;K\"perishable\"\nC;Y1;X7;K\"uses\"\nC;Y1;X8;K\"HP\"\nC;Y1;X9;K\"droppable\"\n"
    "C;Y2;X1;K\"ratf\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;Y2;X3;K\"AIat\"\nC;Y2;X8;K75\nC;Y2;X9;K1\n"
    "C;Y3;X1;K\"spro\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;Y3;X3;K\"AIda\"\nC;Y3;X4;K1\nC;Y3;X6;K1\n"
    "C;Y3;X7;K1\nC;Y3;X8;K75\nC;Y3;X9;K1\n"
    "C;Y4;X1;K\"tstr\"\nC;Y4;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;Y4;X3;K\"AIsm\"\nC;Y4;X4;K1\nC;Y4;X5;K1\n"
    "C;Y4;X6;K1\nC;Y4;X7;K1\nC;Y4;X8;K75\nC;Y4;X9;K1\nE\n";
static char const itl_abilities[] =
    "ID;PWXL;N;EBB;Y5;X10\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\nC;Y1;X5;K\"DataC1\"\n"
    "C;Y1;X6;K\"targs\"\nC;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"Dur1\"\nC;Y1;X9;K\"HeroDur1\"\nC;Y1;X10;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K6\nC;Y2;X4;K0\nC;Y2;X5;K1\n"
    "C;Y3;X1;K\"AIsm\"\nC;Y3;X2;K\"AIsm\"\nC;Y3;X3;K0\nC;Y3;X4;K0\nC;Y3;X5;K1\n"
    "C;Y4;X1;K\"AIda\"\nC;Y4;X2;K\"AIda\"\nC;Y4;X3;K5\nC;Y4;X6;K\"air,ground,friend,self\"\n"
    "C;Y4;X7;K600\nC;Y4;X8;K30\nC;Y4;X9;K30\nC;Y4;X10;K\"Bdef\"\nC;Y5;X1;K\"AIat\"\nC;Y5;X2;K\"AIat\"\nC;Y5;X3;K3\nE\n";

static cstring_t const itl_jass =
    "globals\n"
    " unit hero = null\n"
    " item it = null\n"
    " string log = \"\"\n"
    " trigger died = null\n"
    "endglobals\n"
    "function Died takes nothing returns nothing\n"
    " set log = log + \"death\"\n"
    " call BJassAssert(GetTriggerWidget() == it and GetKillingUnit() == null, \"the event names the item alone\")\n"
    " call BJassAssert(GetWidgetLife(it) == 0.0 and GetItemTypeId(it) != 0, \"a dead item reads 0 and keeps its type\")\n"
    "endfunction\n"
    "function Item takes integer id returns nothing\n"
    " set it = CreateItem(id, 64.0, 0.0)\n"
    " set log = \"\"\n"
    " if died != null then\n"
    "  call DestroyTrigger(died)\n"
    " endif\n"
    " set died = CreateTrigger()\n"
    " call TriggerRegisterDeathEvent(died, it)\n"
    " call TriggerAddAction(died, function Died)\n"
    "endfunction\n"
    "function Bag takes nothing returns nothing\n"
    " call BJassAssert(GetManipulatedItem() == it, \"the bag's event names the item\")\n"
    " if GetTriggerEventId() == EVENT_PLAYER_UNIT_PICKUP_ITEM then\n"
    "  set log = log + \"pick \"\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_USE_ITEM then\n"
    "  set log = log + \"use \"\n"
    " else\n"
    "  set log = log + \" drop\"\n"
    " endif\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " set hero = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
    " call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_PICKUP_ITEM, null)\n"
    " call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_USE_ITEM, null)\n"
    " call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DROP_ITEM, null)\n"
    " call TriggerAddAction(t, function Bag)\n"
    "endfunction\n"
    "function Life takes nothing returns nothing\n"
    " call Item('ratf')\n"
    " call BJassAssert(GetWidgetLife(it) == 75.0, \"a new item has its row's 75\")\n"
    " call SetWidgetLife(it, 900.0)\n"
    " call BJassAssert(GetWidgetLife(it) == 75.0, \"and takes no more: \" + R2S(GetWidgetLife(it)))\n"
    " call SetWidgetLife(it, 0.41)\n"
    " call BJassAssert(GetWidgetLife(it) > 0.4 and log == \"\", \"0.41 is alive\")\n"
    " call SetWidgetLife(it, 0.4)\n"
    " call BJassAssert(GetWidgetLife(it) == 0.0 and log == \"death\", \"0.4 is dead at once: \" + log)\n"
    " call SetWidgetLife(it, 0.0)\n"
    " call BJassAssert(log == \"death\" and IsItemVisible(it), \"it dies once and stays\")\n"
    " call SetWidgetLife(it, 50.0)\n"
    " call BJassAssert(GetWidgetLife(it) == 50.0, \"it comes back\")\n"
    " call SetWidgetLife(it, 0.0)\n"
    " call BJassAssert(log == \"deathdeath\", \"and dies again: \" + log)\n"
    "endfunction\n"
    "function Damage takes nothing returns nothing\n"
    " call Item('ratf')\n"
    " call SetItemInvulnerable(it, true)\n"
    " call BJassAssert(UnitDamageTarget(hero, it, 30.0, true, false, ATTACK_TYPE_PIERCE, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS), \"taken\")\n"
    " call BJassAssert(GetWidgetLife(it) == 45.0, \"whole, on an invulnerable one: \" + R2S(GetWidgetLife(it)))\n"
    " call UnitDamageTarget(hero, it, 45.0, false, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_MAGIC, WEAPON_TYPE_WHOKNOWS)\n"
    " call BJassAssert(GetWidgetLife(it) == 0.0 and log == \"death\", \"dead inside the call: \" + log)\n"
    " call BJassAssert(UnitDamageTarget(hero, it, 10.0, true, false, ATTACK_TYPE_PIERCE, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS), \"still true\")\n"
    " call BJassAssert(log == \"death\", \"but no second death\")\n"
    "endfunction\n"
    "function Remove takes nothing returns nothing\n"
    " call Item('ratf')\n"
    " call RemoveItem(it)\n"
    " call BJassAssert(log == \"death\", \"RemoveItem reports a death: \" + log)\n"
    " call Item('ratf')\n"
    " call SetWidgetLife(it, 0.0)\n"
    " call RemoveItem(it)\n"
    " call BJassAssert(log == \"death\", \"of a living item: \" + log)\n"
    " call Item('ratf')\n"
    " call UnitAddItem(hero, it)\n"
    " call RemoveItem(it)\n"
    " call BJassAssert(log == \"pick death drop\", \"and a carried one's drop: \" + log)\n"
    " call Item('ratf')\n"
    " call UnitAddItem(hero, it)\n"
    " call SetWidgetLife(it, 0.0)\n"
    " call BJassAssert(log == \"pick death drop\" and not UnitHasItem(hero, it), \"a dead one leaves the bag: \" + log)\n"
    " call BJassAssert(GetItemTypeId(it) == 0, \"and the game\")\n"
    " call Item('ratf')\n"
    " call SetItemVisible(it, false)\n"
    " call SetWidgetLife(it, 0.0)\n"
    " call BJassAssert(log == \"death\" and GetItemTypeId(it) == 0, \"as a hidden one does: \" + log)\n"
    "endfunction\n"
    "function Used takes nothing returns nothing\n"
    " call Item('tstr')\n"
    " call UnitAddItem(hero, it)\n"
    " call BJassAssert(log == \"pick death drop\", \"a tome reports no use: \" + log)\n"
    " call BJassAssert(GetHeroStr(hero, false) == 1, \"and works\")\n"
    " call Item('spro')\n"
    " call UnitAddItem(hero, it)\n"
    " call UnitUseItem(hero, it)\n"
    " call BJassAssert(log == \"pick use death drop\", \"a last charge: \" + log)\n"
    " call Item('tstr')\n"
    " call SetWidgetLife(it, 0.0)\n"
    " call BJassAssert(UnitAddItem(hero, it) and UnitHasItem(hero, it), \"a script may hand out a dead tome\")\n"
    " call UnitRemoveItem(hero, it)\n"
    " call BJassAssert(log == \"deathpick  drop\" and GetHeroStr(hero, false) == 1, \"which does nothing: \" + log)\n"
    "endfunction\n"
    "function Gone takes nothing returns nothing\n"
    " call Item('ratf')\n"
    " call UnitAddItem(hero, it)\n"
    " call RemoveUnit(hero)\n"
    " call BJassAssert(log == \"pick \" and UnitHasItem(hero, it), \"not before the frame's end: \" + log)\n"
    "endfunction\n"
    "function GoneLate takes nothing returns nothing\n"
    " call BJassAssert(log == \"pick  drop\" and GetItemTypeId(it) == 0, \"its drop, and no death: \" + log)\n"
    "endfunction\n";

typedef struct { slkTestData_t *items, *old_items, *abils, *old_abils; } itlRows_t;

static itlRows_t itl_start(void) {
    static UnitAbilities_t const inventory = { .abilList = "AInv", .heroAbilList = "" };
    itlRows_t rows = { .items = parse_slk_string(itl_items), .abils = parse_slk_string(itl_abilities) };
    rows.old_items = G_SetSLKRows("ItemData", rows.items), rows.old_abils = G_SetSLKRows("AbilityData", rows.abils);
    reset_entities();
    setup_test_world();
    level.started = level.scriptsStarted = true;
    g_edicts[0].client->ps.number = 0; /* a scripted use goes through its owner's client */
    T_ASSERT(run_test_jass_reforged(itl_jass)); /* it declares the bag's events */
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('H','p','a','l')) {
        ent->data.UnitAbilities = &inventory, ent->targtype = TARG_GROUND;
        ent->unit_state->hero.str = ent->unit_state->hero.bonus_str = 0;
    }
    return rows;
}

static void itl_end(itlRows_t rows) {
    G_SetSLKRows("ItemData", rows.old_items), G_SetSLKRows("AbilityData", rows.old_abils);
    free_slk_rows(rows.items), free_slk_rows(rows.abils);
}

TEST(wc3_item_life, a_script_sets_an_items_life_and_hears_it_die) {
    itlRows_t const rows = itl_start();
    T_ASSERT(check_jass("Life"));
    T_ASSERT(check_jass("Damage"));
    itl_end(rows);
}

TEST(wc3_item_life, a_removed_and_a_used_up_item_die) {
    itlRows_t const rows = itl_start();
    T_ASSERT(check_jass("Remove"));
    T_ASSERT(check_jass("Used"));
    itl_end(rows);
}

TEST(wc3_item_life, a_removed_carrier_drops_its_items_without_a_death) {
    itlRows_t const rows = itl_start();
    T_ASSERT(check_jass("Gone"));
    G_RunDeferredFrees();
    T_ASSERT(check_jass("GoneLate"));
    itl_end(rows);
}

/* An item of 75 hit points on the ground. */
static edict_t *itl_item(float x) {
    static ItemData_t const data = { .HP = 75, .droppable = true };
    edict_t *item = G_Spawn();
    item->class_id = MAKEFOURCC('r','a','t','f'), item->data.ItemData = &data;
    item->s.origin.x = x, item->s.origin.y = 0.0f;
    item->s.model = 1, item->targtype = TARG_ITEM, item->movetype = MOVETYPE_NONE;
    G_AddItem(item);
    G_GetItem(item)->in_world = true, G_GetItem(item)->inventory_slot = -1;
    G_InitItemLife(item);
    gi.LinkEntity(item);
    return item;
}

static edict_t *itl_unit(uint32_t targets) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    edict_t *unit = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420.0f, 0.0f, 0.0f);
    unit->data.UnitWeapons = &weapons;
    unit->unit_state->attack1.type = ATK_NORMAL, unit->unit_state->attack1.weapon = WPN_NORMAL;
    unit->unit_state->attack1.targetsAllowed = targets, unit->unit_state->attack1.range = 90.0f;
    gi.LinkEntity(unit);
    return unit;
}

/* 2 for an attack on the item itself, 1 for an attack-move to its place, 0 for a refused order. */
static uint32_t itl_order(edict_t *unit, edict_t *item) {
    uint32_t const first = level.events.write;
    bool const taken = G_IssueUnitTargetOrder(unit, "attack", item, false, 0);
    for (uint32_t i = first; i < level.events.write; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->edict != unit || (uint32_t)event->value != G_OrderId("attack")) continue;
        if (event->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER && event->source == item)
            return taken && unit->goalentity == item ? 2 : 99;
        if (event->type == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER && event->point.x == item->s.origin.x)
            return taken && unit->goalentity != item ? 1 : 99;
    }
    return taken ? 99 : 0;
}

TEST(wc3_item_life, a_weapon_that_lists_item_attacks_it) {
    reset_entities();
    setup_test_world();
    edict_t *foot = itl_unit(ITL_GROUND | ITL_ITEM), *item = itl_item(400.0f), *near = itl_item(410.0f);
    T_EQ(itl_order(foot, item), 2u);
    /* the whole roll, whatever the attack type; the neighbour keeps its own */
    S_ResolveAttackHit(foot, item, 13.0f);
    T_FEQ(item->health.value, 62.0f, 0.001f);
    T_FEQ(near->health.value, 75.0f, 0.001f);
    uint32_t const first = level.events.write;
    S_ResolveAttackHit(foot, item, 61.7f);
    T_ASSERT(G_ItemIsDead(item) && item->inuse && G_GetItem(item)->in_world);
    uint32_t deaths = 0;
    for (uint32_t i = first; i < level.events.write; i++)
        deaths += G_QueuedEvent(i)->type == EVENT_WIDGET_DEATH && G_QueuedEvent(i)->edict == item;
    T_EQ(deaths, 1u);
    S_ResolveAttackHit(foot, item, 10.0f);
    T_FEQ(item->health.value, 0.0f, 0.001f);
}

/* Whatever keeps the unit from the item, it attack-moves to its place. */
TEST(wc3_item_life, an_item_it_cannot_hit_is_an_attack_move) {
    FOR_LOOP(kind, 4) {
        reset_entities();
        setup_test_world();
        edict_t *foot = itl_unit(kind ? ITL_GROUND | ITL_ITEM : ITL_GROUND), *item = itl_item(400.0f);
        if (kind == 1) G_SetUnitFlag(item, UNIT_FLAG_INVULNERABLE, true);
        if (kind == 2) item->s.renderfx |= RF_HIDDEN;
        if (kind == 3) G_SetItemLife(item, 0.0f);
        T_EQ(itl_order(foot, item), 1u);
    }
}

/* A Guard Tower takes an item in its reach and refuses one, or a unit, beyond it. */
TEST(wc3_item_life, a_tower_refuses_what_it_cannot_reach) {
    reset_entities();
    setup_test_world();
    edict_t *tower = itl_unit(ITL_GROUND | ITL_ITEM), *item = itl_item(300.0f), *far = itl_item(900.0f);
    edict_t *enemy = make_combat_unit(MAKEFOURCC('h','p','e','a'), 220.0f, 900.0f, 0.0f);
    enemy->s.player = 1, enemy->targtype = TARG_GROUND, enemy->svflags |= SVF_MONSTER;
    tower->aiflags |= AI_IMMOBILE, tower->unit_state->attack1.range = 700.0f;
    T_EQ(itl_order(tower, item), 2u);
    T_EQ(itl_order(tower, far), 0u);
    T_ASSERT(!G_IssueUnitTargetOrder(tower, "attack", enemy, false, 0));
    enemy->s.origin.x = 600.0f;
    T_ASSERT(G_IssueUnitTargetOrder(tower, "attack", enemy, false, 0));
}

/* Nobody may hover, click or be sent to a dead item. */
TEST(wc3_item_life, a_dead_item_offers_no_label_and_no_pickup) {
    static UnitAbilities_t const inventory = { .abilList = "AInv", .heroAbilList = "" };
    itlRows_t const rows = itl_start();
    edict_t *item = itl_item(200.0f), *hero = itl_unit(ITL_GROUND);
    entityState_t seen = item->s;
    hero->data.UnitAbilities = &inventory;
    globals.CustomizeEntity(0, item, &seen);
    T_ASSERT(seen.name != 0 && seen.stats[ENT_HEALTH] == 1 && !(seen.flags & EF_NOT_SELECTABLE));
    T_ASSERT(G_ClickTarget(g_edicts[0].client, item->s.number) == item);
    T_ASSERT(G_CanPickupItem(hero, item));
    G_SetItemLife(item, 0.0f);
    seen = item->s;
    globals.CustomizeEntity(0, item, &seen);
    T_ASSERT(seen.name == 0 && seen.stats[ENT_HEALTH] == 0 && (seen.flags & EF_NOT_SELECTABLE));
    T_ASSERT((seen.renderfx & RF_HIDDEN) && !(item->s.renderfx & RF_HIDDEN)); /* this model has no Death to show */
    T_NULL(G_ClickTarget(g_edicts[0].client, item->s.number));
    T_ASSERT(!G_CanPickupItem(hero, item));
    T_ASSERT(!G_IssueUnitTargetOrder(hero, "smart", item, false, 0));
    itl_end(rows);
}

/* The Death plays once on the spot and stops on its last frame; a tome used up is gone after it, a dead item stays. */
TEST(wc3_item_life, a_dead_item_plays_its_death_once) {
    static testSeq_t const seqs[] = { { "Stand", 100, 500 }, { "Death", 600, 800 } };
    itlRows_t const rows = itl_start();
    edict_t *item = itl_item(200.0f), *tome = SP_SpawnAtLocation(MAKEFOURCC('t','s','t','r'), 0, &(vec2_t){ 64.0f, 0.0f });
    edict_t *hero = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('H','p','a','l')) hero = ent;
    item->s.model = tome->s.model = test_register_model("itemlife", seqs, 2);
    G_SetItemLife(item, 0.0f);
    T_ASSERT(G_PickupItem(hero, tome));
    T_ASSERT(!(tome->s.renderfx & RF_HIDDEN) && !(tome->svflags & SVF_NOCLIENT));
    T_EQ(item->s.frame, 600u);
    T_EQ(tome->s.frame, 600u);
    T_ASSERT(item->s.renderfx & RF_NO_SHADOW);
    entityState_t seen = item->s;
    globals.CustomizeEntity(0, item, &seen);
    T_ASSERT(!(seen.renderfx & RF_HIDDEN));
    edict_t *back = itl_item(300.0f);
    back->s.model = item->s.model;
    G_SetItemLife(back, 0.0f);
    G_SetItemLife(back, 50.0f);
    T_ASSERT(back->s.frame == 100u && !(back->s.renderfx & RF_NO_SHADOW));
    FOR_LOOP(i, 5) G_RunEvents(), G_RunConsumedItemFrees();
    T_EQ(item->s.frame, 799u);
    T_EQ(tome->s.frame, 799u);
    /* a save taken while it plays goes on from there */
    cstring_t const file = Test_TempPath("save-item-life.bin");
    uint32_t const item_number = item->s.number, tome_number = tome->s.number;
    T_ASSERT(WriteGame(file) && ReadGame(file));
    remove(file);
    FOR_LOOP(i, 30) G_RunConsumedItemFrees();
    T_ASSERT(!g_edicts[tome_number].inuse);
    item = g_edicts + item_number;
    T_ASSERT(G_ItemIsDead(item) && G_GetItem(item)->in_world && item->s.frame == 799u);
    itl_end(rows);
}
#endif
