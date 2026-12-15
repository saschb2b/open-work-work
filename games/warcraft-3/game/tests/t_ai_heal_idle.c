#ifdef BZ_TESTS

/* Between fights a computer player's army heals up: its Paladin lights the wounded, its heroes drink their Healing
 * Salves and Clarity Potions and read a Scroll of Healing over a wounded group. Healing ran only in a fight (the attack loop's cast turn) and the regeneration items, which a hit
 * interrupts, were never used, so a computer's Paladin stood beside wounded allies after a battle. The tests end a
 * fight or stage the quiet after one and run simulation frames through the ordinary thinkers and the bots' own frame
 * entry: no test calls the policy itself (docs/games/warcraft-3/ai-spell-casting.md, player-ai.md). */

#include "test.h"
#include "../skills/s_skills.h"

#define HI(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define HI_LIGHT HI('A', 'H', 'h', 'b')
#define HI_BOT 2 // player slot; the computer player whose AI script runs
#define HI_FOE 1 // player slot; a human enemy
#define HI_HUMAN 0 // player slot; a person's, without a script
#define HI_MANA 500.0f // mana; every unit's pool
#define HI_LIFE 1000.0f // hit points; every unit's maximum: one fixture Holy Light lifts a unit at 60% past 75%
#define HI_HURT 600.0f // hit points; a unit that has lost 40%: wounded enough for a heal, above half for potions
#define HI_LOW 400.0f // hit points; a hero under half its life, wounded enough for a healing item
#define HI_LIGHT_COST 67.0f // mana; the fixture's Holy Light, not the stock 65
#define HI_LIGHT_HEAL 210.0f // hit points; the fixture's Holy Light, not the stock 200
#define HI_SCROLL 130.0f // hit points; the fixture's Scroll of Healing, not the stock 150
#define HI_SALVE_USES 3 // charges; Healing Salve's ItemData uses in 1.29.2
#define HI_REGEN 10.0f // hit points; more than a fixture unit's own regeneration over HI_WAIT
#define HI_WAIT 30 // frames; three seconds: ten 300 ms cast slots and three item scans
#define HI_LONG 150 // frames; fifteen seconds: past Holy Light's cooldown and Rejuvenation's duration
#define HI_FIGHT 40 // frames; two 1.5 s weapon cooldowns

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The rows as 1.29.2's AbilityData.slk has them (target lists, cooldowns, ranges, Area, durations, BuffIDs, the
 * regeneration family's Data fields: DataE is Dispel On Attack), except the amounts and costs, so no constant can
 * pass for them. Healing Salve (AIrl) and Clarity Potion (AIpr) are aliases of AIrg; AInv is the hero's inventory. */
static char const hi_abilities[] =
    "ID;PWXL;N;E\nB;X16;Y7;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"DataD1\"\nC;X12;K\"DataE1\"\n"
    "C;X13;K\"Dur1\"\nC;X14;K\"HeroDur1\"\nC;X15;K\"BuffID1\"\nC;X16;K\"levels\"\n"
    "C;X1;Y2;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X4;K67\nC;X5;K5\nC;X6;K800\nC;X7;K0\nC;X8;K210\nC;X9;K0\nC;X13;K0\nC;X14;K0\nC;X16;K3\n"
    "C;X1;Y3;K\"ACr2\"\nC;X2;K\"Arej\"\nC;X3;K\"air,ground,friend,vuln,invu,self,organic,neutral\"\n"
    "C;X4;K141\nC;X5;K0\nC;X6;K400\nC;X7;K0\nC;X8;K400\nC;X9;K0\nC;X13;K12\nC;X14;K12\nC;X15;K\"Brej\"\nC;X16;K1\n"
    "C;X1;Y4;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K\"_\"\nC;X8;K6\nC;X9;K0\nC;X10;K1\nC;X11;K1\nC;X12;K1\nC;X16;K1\n"
    "C;X1;Y5;K\"AIrl\"\nC;X2;K\"AIrg\"\nC;X3;K\"air,ground,friend,self,organic,vuln,invu\"\n"
    "C;X4;K0\nC;X5;K0\nC;X6;K500\nC;X8;K370\nC;X9;K0\nC;X10;K0\nC;X11;K0\nC;X12;K1\nC;X13;K45\nC;X14;K45\n"
    "C;X15;K\"BIrg,BIrl,BIrm\"\nC;X16;K1\n"
    "C;X1;Y6;K\"AIpr\"\nC;X2;K\"AIrg\"\nC;X3;K\"_\"\n"
    "C;X4;K0\nC;X5;K0\nC;X8;K0\nC;X9;K190\nC;X10;K0\nC;X11;K1\nC;X12;K1\nC;X13;K45\nC;X14;K45\n"
    "C;X15;K\"BIrg,BIrl,BIrm\"\nC;X16;K1\n"
    "C;X1;Y7;K\"AIha\"\nC;X2;K\"AIha\"\nC;X3;K\"ground,air,friend,self,organic,vuln,invu\"\n"
    "C;X4;K0\nC;X5;K25\nC;X6;K250\nC;X7;K600\nC;X8;K130\nC;X13;K0\nC;X14;K0\nC;X16;K1\n"
    "E\n";

static UnitAbilities_t const hi_shaman = { .abilList = "ACr2" };
static UnitAbilities_t const hi_pack = { .abilList = "AInv", .heroAbilList = "" };
static UnitWeapons_t const hi_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const hi_balance = { .strength = 20, .agility = 10, .intelligence = 15 };
static ItemData_t hi_salve = { .abilList = "AIrl", .uses = HI_SALVE_USES, .usable = true, .perishable = true };
static ItemData_t hi_clarity = { .abilList = "AIpr", .uses = 1, .usable = true, .perishable = true };
static ItemData_t hi_scroll = { .abilList = "AIha", .cooldownID = "AIha", .uses = 1, .usable = true,
                                .perishable = true };

/* The swapped-in AbilityData and what it replaced. */
typedef struct { slkTestData_t *rows, *old; } hiWorld_t;

/* Player HI_BOT is a computer whose AI script runs; HI_FOE and HI_HUMAN are people. */
static hiWorld_t hi_begin(void) {
    hiWorld_t w = { parse_slk_string(hi_abilities), NULL };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    info = (mapInfo_t *)level.mapinfo;
    info->players[HI_HUMAN].playerType = info->players[HI_FOE].playerType = kPlayerTypeHuman;
    info->players[HI_BOT].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    game.clients[HI_BOT].ps.number = HI_BOT;
    T_ASSERT(G_BotStart(&game.clients[HI_BOT].ps, "test_idle.ai", BOT_MELEE));
    return w;
}

static void hi_end(hiWorld_t w) {
    G_BotStop(HI_BOT);
    reset_entities();
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker, with a melee attack when `armed`. */
static edict_t *hi_unit(uint32_t class_id, float x, float y, uint32_t player, bool armed,
                        UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f; unit->unitinfo.TurnSpeed = 1.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = HI_LIFE;
    unit->mana.value = unit->mana.max_value = HI_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (armed) unit->data.UnitWeapons = &hi_weapons;
    if (abilities) unit->data.UnitAbilities = abilities;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE,
        .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1,
        .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition and the item policy find units through the area grid */
    unit->stand(unit);
    return unit;
}

/* A Paladin with an inventory, armed when `armed`, that has learned `code` when it is set. */
static edict_t *hi_hero(float x, uint32_t player, bool armed, uint32_t code) {
    edict_t *hero = hi_unit(HI('H', 'p', 'a', 'l'), x, 0, player, armed, &hi_pack);
    hero->data.UnitBalance = &hi_balance;
    if (code) unit_learnability(hero, code);
    return hero;
}

/* An item of `data` in the hero's first free slot. */
static edict_t *hi_give(edict_t *hero, ItemData_t *data) {
    edict_t *item = alloc_test_unit(HI('I', '0', '0', '0'), hero->s.origin2.x, 0);
    item->targtype = TARG_ITEM;
    item->movetype = MOVETYPE_NONE;
    item->data.ItemData = data;
    G_AddItem(item);
    G_GetItem(item)->inventory_slot = -1;
    G_GetItem(item)->in_world = true;
    G_GetItem(item)->charges = (uint32_t)data->uses;
    gi.LinkEntity(item);
    return G_AddItemToSlot(hero, item, (uint32_t)G_FindFreeInventorySlot(hero)) ? item : NULL;
}

/* The item's charges while the hero still carries it, 0 once it is used up. */
static uint32_t hi_charges(edict_t *hero, edict_t *item) {
    FOR_LOOP(slot, MAX_INVENTORY)
        if (G_InventoryItem(hero, slot) == item) return G_ItemCharges(item);
    return 0;
}

/* `frames` game frames: the entities' thinkers, the computer players' frame and the path jobs. */
static void hi_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        G_BotRunFrame();
        CM_ProcessPathJobs(65536);
    }
}

static bool hi_attacks(edict_t const *unit, edict_t const *target) {
    return unit->goalentity == target && unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}

/* Runs until `unit` has hurt `target` with its attack under way, then ends the fight as a kill would: the target
 * is gone. Says whether the fight took place. */
static bool hi_fight_and_win(edict_t *unit, edict_t *target) {
    bool hit = false;
    FOR_LOOP(i, HI_FIGHT) {
        if ((hit = target->health.value < target->health.max_value && hi_attacks(unit, target))) break;
        hi_run(1);
    }
    G_FreeEdict(target);
    return hit;
}

/* After the fight the computer's Paladin lights the ally that came out of it wounded, once: the light lifts it above
 * the 75% a heal waits for, and nothing more is spent on it. */
TEST(wc3_ai_heal_idle, computer_paladin_heals_a_wounded_ally_after_the_fight) {
    hiWorld_t w = hi_begin();
    edict_t *paladin = hi_hero(0, HI_BOT, true, HI_LIGHT);
    edict_t *ally = hi_unit(HI('h', 'f', 'o', 'o'), 0, 300, HI_BOT, false, NULL);

    T_ASSERT(hi_fight_and_win(paladin, hi_unit(HI('h', 'f', 'o', 'o'), 90, 0, HI_FOE, false, NULL)));
    T_FEQ(paladin->mana.value, HI_MANA, 0.001f);
    ally->health.value = HI_HURT;
    hi_run(HI_WAIT);
    T_FEQ(paladin->mana.value, HI_MANA - HI_LIGHT_COST, 0.5f);
    T_FEQ(ally->health.value, HI_HURT + HI_LIGHT_HEAL, HI_REGEN);
    hi_run(HI_LONG);
    T_FEQ(paladin->mana.value, HI_MANA - HI_LIGHT_COST, 0.5f);
    hi_end(w);
}

/* A Paladin on the way somewhere is not stopped for a heal: his order goes on. */
TEST(wc3_ai_heal_idle, computer_paladin_on_an_order_walks_on) {
    hiWorld_t w = hi_begin();
    edict_t *paladin = hi_hero(-500, HI_BOT, true, HI_LIGHT);
    edict_t *ally = hi_unit(HI('h', 'f', 'o', 'o'), 0, 300, HI_BOT, false, NULL);

    ally->health.value = HI_HURT;
    order_move(paladin, Waypoint_add(&MAKE(vec2_t, 900, 0)));
    hi_run(HI_WAIT);
    T_FEQ(paladin->mana.value, HI_MANA, 0.001f);
    T_FEQ(ally->health.value, HI_HURT, HI_REGEN);
    T_NOT_NULL(paladin->currentmove);
    if (paladin->currentmove) T_EQ(paladin->currentmove->proc, CAbilityMove);
    hi_end(w);
}

/* A person's Paladin decides his own casts. */
TEST(wc3_ai_heal_idle, human_players_paladin_does_not_heal_by_itself) {
    hiWorld_t w = hi_begin();
    edict_t *paladin = hi_hero(0, HI_HUMAN, true, HI_LIGHT);
    edict_t *ally = hi_unit(HI('h', 'f', 'o', 'o'), 0, 300, HI_HUMAN, false, NULL);

    ally->health.value = HI_HURT;
    hi_run(HI_WAIT);
    T_FEQ(paladin->mana.value, HI_MANA, 0.001f);
    T_FEQ(ally->health.value, HI_HURT, HI_REGEN);
    hi_end(w);
}

/* A Furbolg Shaman at its camp leaves the wounded Furbolg beside it be: 1.29.2's creep Furbolg Shaman cast no
 * Rejuvenation in 12 s on a camp mate at 40% with no enemy near (tools/parity/probes/ai-heal-timing.j, #904). This
 * test asserted the opposite before that measurement. */
TEST(wc3_ai_heal_idle, creep_healer_waits_for_a_fight) {
    hiWorld_t w = hi_begin();
    edict_t *shaman = hi_unit(HI('n', 'f', 'r', 's'), 0, 0, PLAYER_NEUTRAL_AGGRESSIVE, true, &hi_shaman);
    edict_t *furbolg = hi_unit(HI('n', 'f', 'r', 'l'), 0, 200, PLAYER_NEUTRAL_AGGRESSIVE, false, NULL);

    G_CreepGuardInit(shaman);
    furbolg->health.value = HI_HURT;
    hi_run(HI_LONG);
    T_NULL(unit_findstatus(furbolg, HI('B', 'r', 'e', 'j')));
    T_FEQ(shaman->mana.value, HI_MANA, 0.001f);
    T_FEQ(shaman->s.origin2.x, 0.0f, 0.001f);
    hi_end(w);
}

/* A wounded computer hero out of combat uses one charge of its Healing Salve and waits for the regeneration to run
 * instead of using the next. */
TEST(wc3_ai_heal_idle, computer_hero_uses_a_healing_salve_out_of_combat) {
    hiWorld_t w = hi_begin();
    edict_t *hero = hi_hero(0, HI_BOT, false, 0), *salve = hi_give(hero, &hi_salve);

    T_NOT_NULL(salve);
    hero->health.value = HI_LOW;
    hi_run(HI_WAIT);
    T_EQ(hi_charges(hero, salve), HI_SALVE_USES - 1);
    T_NOT_NULL(unit_findstatus(hero, HI('B', 'I', 'r', 'l')));
    T_NULL(unit_findstatus(hero, HI('B', 'I', 'r', 'g')));
    T_ASSERT(hero->health.value > HI_LOW);
    hi_run(HI_WAIT);
    T_EQ(hi_charges(hero, salve), HI_SALVE_USES - 1);
    hi_end(w);
}

/* A hit ends the regeneration, so the salve waits while an enemy is near and while the hero is in a fight; it is
 * used once both are over. */
TEST(wc3_ai_heal_idle, computer_hero_keeps_its_salve_near_enemies) {
    hiWorld_t w = hi_begin();
    edict_t *hero = hi_hero(0, HI_BOT, false, 0), *salve = hi_give(hero, &hi_salve);
    edict_t *near = hi_unit(HI('h', 'f', 'o', 'o'), 500, 0, HI_FOE, false, NULL), *far;

    hero->health.value = HI_LOW;
    hi_run(HI_WAIT);
    T_EQ(hi_charges(hero, salve), HI_SALVE_USES);
    G_FreeEdict(near);
    far = hi_unit(HI('h', 'f', 'o', 'o'), 1000, 0, HI_FOE, false, NULL);
    unit_entercombat(hero, far);
    hi_run(HI_WAIT);
    T_EQ(hi_charges(hero, salve), HI_SALVE_USES);
    unit_leavecombat(hero);
    hi_run(HI_WAIT);
    T_EQ(hi_charges(hero, salve), HI_SALVE_USES - 1);
    hi_end(w);
}

/* A computer hero low on mana out of combat drinks its Clarity Potion; the amount is the row's DataB. */
TEST(wc3_ai_heal_idle, computer_hero_drinks_clarity_out_of_combat) {
    hiWorld_t w = hi_begin();
    edict_t *hero = hi_hero(0, HI_BOT, false, 0), *clarity = hi_give(hero, &hi_clarity);

    T_NOT_NULL(clarity);
    hero->mana.value = 50.0f;
    hi_run(HI_WAIT);
    T_EQ(hi_charges(hero, clarity), 0);
    T_ASSERT(hero->mana.value > 50.0f);
    hi_end(w);
}

/* A Scroll of Healing is not read out of combat for the hero and two wounded allies (1.29.2's Mountain King kept it
 * with three Footmen down to 10%); it is read as an enemy's weapon hit lands on the hero in a fight (pot5,
 * t_bot_items_heal_hit.c), and heals each of them by the row's amount. The engine read it for three wounded friends
 * out of combat until #580's measurement. */
TEST(wc3_ai_heal_idle, computer_hero_reads_a_scroll_of_healing_in_a_fight) {
    hiWorld_t w = hi_begin();
    edict_t *hero = hi_hero(0, HI_BOT, false, 0), *scroll = hi_give(hero, &hi_scroll);
    edict_t *one = hi_unit(HI('h', 'f', 'o', 'o'), 0, 200, HI_BOT, false, NULL);
    edict_t *two = hi_unit(HI('h', 'f', 'o', 'o'), 0, -200, HI_BOT, false, NULL);
    edict_t *foe = hi_unit(HI('h', 'f', 'o', 'o'), 1000, 0, HI_FOE, false, NULL);

    T_NOT_NULL(scroll);
    hero->health.value = one->health.value = two->health.value = HI_LOW;
    hi_run(HI_WAIT);
    T_EQ(hi_charges(hero, scroll), 1);
    unit_entercombat(hero, foe);
    hi_run(HI_WAIT);
    T_EQ(hi_charges(hero, scroll), 1);
    foe->unit_state->attack1.type = ATK_NORMAL;
    S_ResolveAttackHit(foe, hero, 1);
    hi_run(1);
    T_EQ(hi_charges(hero, scroll), 0);
    T_FEQ(hero->health.value, HI_LOW + HI_SCROLL, HI_REGEN);
    T_FEQ(one->health.value, HI_LOW + HI_SCROLL, HI_REGEN);
    T_FEQ(two->health.value, HI_LOW + HI_SCROLL, HI_REGEN);
    hi_end(w);
}

/* A person's wounded hero keeps its salve and its scroll. */
TEST(wc3_ai_heal_idle, human_players_hero_keeps_its_items) {
    hiWorld_t w = hi_begin();
    edict_t *hero = hi_hero(0, HI_HUMAN, false, 0), *salve = hi_give(hero, &hi_salve);
    edict_t *scroll = hi_give(hero, &hi_scroll);
    edict_t *one = hi_unit(HI('h', 'f', 'o', 'o'), 0, 200, HI_HUMAN, false, NULL);
    edict_t *two = hi_unit(HI('h', 'f', 'o', 'o'), 0, -200, HI_HUMAN, false, NULL);

    hero->health.value = one->health.value = two->health.value = HI_LOW;
    hi_run(HI_WAIT);
    T_EQ(hi_charges(hero, salve), HI_SALVE_USES);
    T_EQ(hi_charges(hero, scroll), 1);
    T_FEQ(hero->health.value, HI_LOW, HI_REGEN);
    hi_end(w);
}

#endif
