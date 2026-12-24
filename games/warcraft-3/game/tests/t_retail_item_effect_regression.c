/* Retail-first item effect regressions. These intentionally use real gameplay
 * entry points and assert observable results, including currently failing
 * behavior, not only inventory aliases or presence of BuffID.  The synthetic
 * SLKs are minimal transports for the audited rawcodes and data fields. */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "t_aura_clock.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

typedef struct {
    slkTestData_t *ability_rows, *item_rows, *old_abilities, *old_items;
    UnitAbilities_t hero_abilities;
    edict_t *hero, *enemy;
} retailEffectFixture_t;

static void re_init(retailEffectFixture_t *f, char const *ability_slk, char const *item_slk) {
    memset(f, 0, sizeof(*f));
    reset_entities(); setup_test_world(); level.time = 1000;
    f->ability_rows = parse_slk_string(ability_slk);
    f->item_rows = parse_slk_string(item_slk);
    T_NOT_NULL(f->ability_rows); T_NOT_NULL(f->item_rows);
    f->old_abilities = G_SetSLKRows("AbilityData", f->ability_rows);
    f->old_items = G_SetSLKRows("ItemData", f->item_rows);
    f->hero_abilities = (UnitAbilities_t){ .abilList = "AInv" };
    ((mapInfo_t *)level.mapinfo)->fileFormat = 24;
    f->hero = alloc_test_unit(FS_SLKKey("Hpal"), 0, 0);
    f->enemy = alloc_test_unit(FS_SLKKey("hfoo"), 64, 0);
    f->hero->data.UnitAbilities = &f->hero_abilities;
    f->hero->s.player = 0;
    f->enemy->s.player = 1;
    f->hero->svflags |= SVF_MONSTER;
    f->enemy->svflags |= SVF_MONSTER;
    /* Allocator-only test units do not go through SP_SpawnUnit, which stamps
     * their generation time. Status source validation needs that identity. */
    f->hero->spawn_time = f->enemy->spawn_time = level.time;
    f->hero->unit_state->attack1.type = ATK_NORMAL;
    f->hero->unit_state->attack1.targetsAllowed = TARG_GROUND;
    f->hero->targtype = f->enemy->targtype = TARG_GROUND;
    f->hero->health.value = f->hero->health.max_value = 500;
    f->enemy->health.value = f->enemy->health.max_value = 500;
    f->hero->mana.value = f->hero->mana.max_value = 500;
    f->enemy->mana.value = f->enemy->mana.max_value = 500;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
}
/* Drive the production per-entity frame scheduler so status owners, rather
 * than a direct update helper, process ticks and expiry. */
static void re_run_frame_at(edict_t *unit, uint32_t time) {
    level.time = time;
    G_RunEntity(unit);
}
static edict_t *re_equip(retailEffectFixture_t *f, cstring_t item_id, uint32_t slot) {
    edict_t *item = alloc_test_unit(FS_SLKKey(item_id), 16 + slot, 0);
    T_ASSERT(G_InventoryCapacity(f->hero) >= CLASSIC_INVENTORY);
    T_ASSERT(G_InventoryCanUseItems(f->hero));
    item->targtype = TARG_ITEM;
    G_AddItem(item);
    G_GetItem(item)->in_world = true;
    G_GetItem(item)->inventory_slot = -1;
    T_ASSERT(G_AddItemToSlot(f->hero, item, slot));
    T_ASSERT(G_InventoryItem(f->hero, slot) == item);
    return item;
}
static void re_done(retailEffectFixture_t *f) {
    G_SetSLKRows("ItemData", f->old_items);
    G_SetSLKRows("AbilityData", f->old_abilities);
    free_slk_rows(f->item_rows);
    free_slk_rows(f->ability_rows);
}


TEST(retail_item_effect, pres_restores_authored_health_and_mana) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y3;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\n"
        "C;Y1;X5;K\"DataC1\"\nC;Y1;X6;K\"DataD1\"\nC;Y1;X7;K\"DataE1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\n"
        "C;Y2;X3;K\"6\"\nC;Y2;X5;K\"1\"\nC;Y2;X6;K\"1\"\nC;Y2;X7;K\"1\"\n"
        "C;Y3;X1;K\"AIre\"\nC;Y3;X2;K\"AIre\"\n"
        "C;Y3;X3;K\"500\"\nC;Y3;X4;K\"200\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"perishable\"\n"
        "C;Y2;X1;K\"pres\"\nC;Y2;X2;K\"AIre\"\nC;Y2;X3;K\"true\"\nE\n";
    retailEffectFixture_t f;
    static ItemData_t item_data = { .abilList = "AIre", .perishable = true };
    edict_t *item, *player;
    re_init(&f, ability_slk, items);
    /* This contract is independent of the inventory permission schema. Use
     * the classic Hero default slots so the test isolates AIre's use effect. */
    ((mapInfo_t *)level.mapinfo)->fileFormat = 0;
    player = &g_edicts[0];
    player->client->ps.number = 0;
    f.hero->s.player = 0;
    G_SelectEntity(player->client, f.hero);
    T_EQ(G_GetMainSelectedUnit(player->client), f.hero);
    f.hero->health.value = 100;
    f.hero->mana.value = 350;
    item = re_equip(&f, "pres", 0);
    item->data.ItemData = &item_data;
    G_GetItem(item)->charges = 1;
    G_UseItem(f.hero, 0);
    T_FEQ(f.hero->health.value, 500, 0.001f);
    T_FEQ(f.hero->mana.value, 500, 0.001f);
    T_NULL(G_InventoryItem(f.hero, 0));
    re_done(&f);
}

TEST(retail_item_effect, healing_salve_targets_friendly_unit_and_interrupts_on_damage) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y3;X10\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"Dur1\"\nC;Y1;X6;K\"HeroDur1\"\n"
        "C;Y1;X7;K\"Range1\"\nC;Y1;X8;K\"BuffID1\"\nC;Y1;X9;K\"targs1\"\nC;Y1;X10;K\"DataC1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X4;K\"6\"\nC;Y2;X5;K\"0\"\nC;Y2;X6;K\"0\"\nC;Y2;X10;K\"1\"\n"
        "C;Y3;X1;K\"AIrl\"\nC;Y3;X2;K\"AIrl\"\nC;Y3;X3;K\"1\"\n"
        "C;Y3;X4;K\"400\"\nC;Y3;X5;K\"45\"\nC;Y3;X6;K\"45\"\n"
        "C;Y3;X7;K\"50\"\nC;Y3;X8;K\"BIrg\"\nC;Y3;X9;K\"air,ground,friend,organic\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X4\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y1;X3;K\"uses\"\nC;Y1;X4;K\"perishable\"\n"
        "C;Y2;X1;K\"hslv\"\nC;Y2;X2;K\"AIrl\"\nC;Y2;X3;K\"3\"\nC;Y2;X4;K\"true\"\nE\n";
    retailEffectFixture_t f;
    edict_t *ally, *attacker, *player, *salve;
    gameClient_t *client;
    re_init(&f, ability_slk, items);
    f.hero->s.player = 0;
    f.enemy->s.player = 0;
    f.enemy->health.value = 100;
    ally = f.enemy;
    attacker = alloc_test_unit(FS_SLKKey("hfoo"), 128, 0);
    attacker->s.player = 1;
    attacker->svflags |= SVF_MONSTER;
    attacker->spawn_time = level.time;
    player = &g_edicts[0];
    static UnitBalance_t no_regen_balance;
    memset(&no_regen_balance, 0, sizeof(no_regen_balance));
    no_regen_balance.healthRegenType = "none";
    ally->data.UnitBalance = &no_regen_balance;
    player->client->ps.number = 0;
    client = player->client;
    G_SelectEntity(client, f.hero);
    salve = re_equip(&f, "hslv", 0);
    G_GetItem(salve)->charges = 3;
    G_UseItem(f.hero, 0);
    T_NOT_NULL(client->menu.on_entity_selected);
    if (client->menu.on_entity_selected) client->menu.on_entity_selected(player, ally);
    T_NOT_NULL(unit_findstatus(ally, FS_SLKKey("BIrg")));
    T_EQ(G_GetItem(salve)->charges, 2);
    float const after_cast = ally->health.value;
    re_run_frame_at(ally, level.time + 1000);
    T_FEQ(ally->health.value, after_cast + 400.0f / 45.0f, 0.01f);
    S_ResolveAttackHit(attacker, ally, 10);
    T_NULL(unit_findstatus(ally, FS_SLKKey("BIrg")));
    float const after_interrupt = ally->health.value;
    re_run_frame_at(ally, level.time + 1000);
    T_FEQ(ally->health.value, after_interrupt, 0.001f);
    re_done(&f);
}

/* BIcb is currently a timed state without an armor consumer. Verify that the
 * held retail orb applies and expires its authored corruption status. */
TEST(retail_item_effect, ocor_applies_timed_corruption_status) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y3;X11\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\n"
        "C;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"DataE1\"\n"
        "C;Y1;X7;K\"Dur1\"\nC;Y1;X8;K\"HeroDur1\"\nC;Y1;X9;K\"BuffID1\"\n"
        "C;Y1;X10;K\"DataC1\"\nC;Y1;X11;K\"DataD1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\n"
        "C;Y2;X3;K\"1\"\nC;Y2;X4;K\"6\"\n"
        "C;Y2;X6;K\"1\"\nC;Y2;X10;K\"1\"\nC;Y2;X11;K\"1\"\n"
        "C;Y3;X1;K\"AIcb\"\nC;Y3;X2;K\"AIcb\"\n"
        "C;Y3;X3;K\"1\"\nC;Y3;X4;K\"5\"\n"
        "C;Y3;X5;K\"5\"\nC;Y3;X6;K\"2\"\n"
        "C;Y3;X7;K\"5\"\nC;Y3;X8;K\"5\"\n"
        "C;Y3;X9;K\"BIcb\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"droppable\"\n"
        "C;Y2;X1;K\"ocor\"\nC;Y2;X2;K\"AIcb\"\nC;Y2;X3;K\"true\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    float const before = G_UnitArmorValue(f.enemy);
    T_FEQ(f.hero->unit_state->attack1.temporaryDamageBonus, 0, 0.001f);
    re_equip(&f, "ocor", 0);
    T_FEQ(f.hero->unit_state->attack1.temporaryDamageBonus, 5, 0.001f);
    S_ResolveAttackHit(f.hero, f.enemy, 20);
    T_ASSERT(S_UnitHasStatus(f.enemy, FS_SLKKey("BIcb")));
    /* Retail BIcb reduces armor by DataB1 (5) while active, then restores on expiry. */
    T_FEQ(G_UnitArmorValue(f.enemy), before - 5.0f, 0.001f);
    re_run_frame_at(f.enemy, level.time + 4999);
    T_FEQ(G_UnitArmorValue(f.enemy), before - 5.0f, 0.001f);
    re_run_frame_at(f.enemy, level.time + 1);
    T_ASSERT(!S_UnitHasStatus(f.enemy, FS_SLKKey("BIcb")));
    T_FEQ(G_UnitArmorValue(f.enemy), before, 0.001f);
    T_ASSERT(G_DropItem(f.hero, 0));
    T_FEQ(f.hero->unit_state->attack1.temporaryDamageBonus, 0, 0.001f);
    re_done(&f);
}

/* The published item carries TWO authored abilities; a status-only check
 * is inadequate. Verify native hit, one (not two) DPS pulse, 6s expiry and
 * the independent five-point passive attack bonus. */
TEST(retail_item_effect, oven_combines_attack_bonus_and_single_poison_pulse) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y4;X10\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\n"
        "C;Y1;X5;K\"DataD1\"\nC;Y1;X6;K\"Dur1\"\n"
        "C;Y1;X7;K\"HeroDur1\"\nC;Y1;X8;K\"BuffID1\"\n"
        "C;Y1;X9;K\"DataE1\"\nC;Y1;X10;K\"DataC1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\n"
        "C;Y2;X3;K\"1\"\nC;Y2;X4;K\"6\"\n"
        "C;Y2;X5;K\"1\"\nC;Y2;X9;K\"1\"\nC;Y2;X10;K\"1\"\n"
        "C;Y3;X1;K\"AIpb\"\nC;Y3;X2;K\"AIpb\"\n"
        "C;Y3;X3;K\"1\"\nC;Y3;X4;K\"5\"\n"
        "C;Y3;X9;K\"2\"\n"
        "C;Y4;X1;K\"Apo2\"\nC;Y4;X2;K\"Apo2\"\n"
        "C;Y4;X3;K\"1\"\nC;Y4;X4;K\"9\"\n"
        "C;Y4;X5;K\"1\"\nC;Y4;X6;K\"6\"\n"
        "C;Y4;X7;K\"6\"\nC;Y4;X8;K\"BIpb,BIpd\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"droppable\"\n"
        "C;Y2;X1;K\"oven\"\nC;Y2;X2;K\"AIpb,Apo2\"\nC;Y2;X3;K\"true\"\nE\n";
    static UnitBalance_t target_balance;
    static UnitWeapons_t ground_only_weapons = { .attacksEnabled = 1 };
    retailEffectFixture_t f;
    memset(&target_balance, 0, sizeof(target_balance));
    re_init(&f, ability_slk, items);
    f.enemy->data.UnitBalance = &target_balance;
    f.hero->data.UnitWeapons = &ground_only_weapons;
    f.hero->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    memset(&f.hero->unit_state->attack2, 0, sizeof(f.hero->unit_state->attack2));
    f.enemy->targtype = TARG_AIR;
    T_ASSERT(!S_AttackCanTarget(f.hero, f.enemy));
    re_equip(&f, "oven", 0);
    T_FEQ(f.hero->unit_state->attack1.temporaryDamageBonus, 5, 0.001f);
    T_ASSERT(S_AttackCanTarget(f.hero, f.enemy));
    f.enemy->targtype = TARG_GROUND;
    S_ResolveAttackHit(f.hero, f.enemy, 20);
    T_ASSERT(S_UnitHasStatus(f.enemy, FS_SLKKey("BIpb")));
    T_ASSERT(S_UnitHasStatus(f.enemy, FS_SLKKey("BIpd")));
    uint32_t const first_poison_tick = unit_findstatus(f.enemy, FS_SLKKey("BIpb"))->next_tick;
    S_ResolveAttackHit(f.hero, f.enemy, 20);
    T_EQ(unit_findstatus(f.enemy, FS_SLKKey("BIpb"))->next_tick, first_poison_tick);
    float const post_hit_hp = f.enemy->health.value;
    re_run_frame_at(f.enemy, level.time + 1000);
    T_FEQ(f.enemy->health.value, post_hit_hp - 9, 0.001f);
    re_run_frame_at(f.enemy, level.time + 1000);
    T_FEQ(f.enemy->health.value, post_hit_hp - 18, 0.001f);
    re_run_frame_at(f.enemy, level.time + 4000);
    T_ASSERT(!S_UnitHasStatus(f.enemy, FS_SLKKey("BIpb")));
    float const after = f.enemy->health.value;
    re_run_frame_at(f.enemy, level.time + 1000);
    T_FEQ(f.enemy->health.value, after, 0.001f);
    T_ASSERT(G_DropItem(f.hero, 0));
    T_FEQ(f.hero->unit_state->attack1.temporaryDamageBonus, 0, 0.001f);
    re_done(&f);
}

/* Stock 15s AIxs/Aami contract from both audited archives.  A separate
 * deliberately nonstock 17s check already exists in t_anti_magic_shell.c. */
TEST(retail_item_effect, pams_blocks_hostile_magic_until_15_seconds) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y3;X13\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs\"\n"
        "C;Y1;X5;K\"Dur1\"\nC;Y1;X6;K\"HeroDur1\"\n"
        "C;Y1;X7;K\"DataB1\"\nC;Y1;X8;K\"DataC1\"\n"
        "C;Y1;X9;K\"BuffID1\"\nC;Y1;X10;K\"Cool1\"\n"
        "C;Y1;X11;K\"DataD1\"\nC;Y1;X12;K\"DataE1\"\nC;Y1;X13;K\"DataA1\"\n"
        "C;Y2;X1;K\"AIxs\"\nC;Y2;X2;K\"Aami\"\n"
        "C;Y2;X3;K\"1\"\nC;Y2;X4;K\"air,ground,friend,self\"\n"
        "C;Y2;X5;K\"15\"\nC;Y2;X6;K\"15\"\n"
        "C;Y2;X7;K\"10\"\nC;Y2;X8;K\"0\"\n"
        "C;Y2;X9;K\"Bams,Bam2\"\nC;Y2;X10;K\"30\"\n"
        "C;Y3;X1;K\"AInv\"\nC;Y3;X2;K\"AInv\"\nC;Y3;X3;K\"1\"\n"
        "C;Y3;X8;K\"1\"\nC;Y3;X11;K\"1\"\nC;Y3;X12;K\"1\"\nC;Y3;X13;K\"6\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"pams\"\nC;Y2;X2;K\"AIxs\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    /* Direct cast helper requires the alias on the synthetic unit ability list;
     * G_UseItem's UI target-selection path is covered separately. */
    f.hero_abilities.abilList = "AInv,AIxs";
    re_equip(&f, "pams", 0);
    T_ASSERT(S_CastNoTargetSpell(f.hero, FS_SLKKey("AIxs")));
    T_ASSERT(S_UnitSpellImmune(f.hero));
    T_ASSERT(!S_SpellDamage(f.hero, f.enemy, 40));
    T_FEQ(f.hero->health.value, 500, 0.001f);
    re_run_frame_at(f.hero, level.time + 14999);
    T_ASSERT(S_UnitSpellImmune(f.hero));
    re_run_frame_at(f.hero, level.time + 1);
    T_ASSERT(!S_UnitSpellImmune(f.hero));
    T_ASSERT(S_SpellDamage(f.hero, f.enemy, 40));
    T_ASSERT(f.hero->health.value < 500);
    re_done(&f);
}

TEST(retail_item_effect, necklace_of_spell_immunity_protects_its_carrier) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y2;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\n"
        "C;Y1;X5;K\"DataC1\"\nC;Y1;X6;K\"DataD1\"\nC;Y1;X7;K\"DataE1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\n"
        "C;Y2;X3;K\"6\"\nC;Y2;X5;K\"1\"\nC;Y2;X6;K\"1\"\nC;Y2;X7;K\"1\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"droppable\"\n"
        "C;Y2;X1;K\"nspi\"\nC;Y2;X2;K\"AImx\"\nC;Y2;X3;K\"1\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    re_equip(&f, "nspi", 0);
    T_ASSERT(S_UnitSpellImmune(f.hero));
    T_ASSERT(!S_SpellDamage(f.hero, f.enemy, 40));
    T_FEQ(f.hero->health.value, 500, 0.001f);
    T_ASSERT(G_DropItem(f.hero, 0));
    T_ASSERT(!S_UnitSpellImmune(f.hero));
    re_done(&f);
}

TEST(retail_item_effect, runed_bracers_reduce_spell_damage_from_authored_datab) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y3;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\n"
        "C;Y1;X5;K\"DataC1\"\nC;Y1;X6;K\"DataD1\"\nC;Y1;X7;K\"DataE1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\n"
        "C;Y2;X3;K\"6\"\nC;Y2;X5;K\"1\"\nC;Y2;X6;K\"1\"\nC;Y2;X7;K\"1\"\n"
        "C;Y3;X1;K\"AIsr\"\nC;Y3;X2;K\"AIsr\"\n"
        "C;Y3;X3;K\"0\"\nC;Y3;X4;K\"0.33\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"droppable\"\n"
        "C;Y2;X1;K\"brac\"\nC;Y2;X2;K\"AIsr\"\nC;Y2;X3;K\"1\"\nE\n";
    retailEffectFixture_t f;
    float held_damage, unheld_damage;
    re_init(&f, ability_slk, items);
    re_equip(&f, "brac", 0);
    T_FEQ(S_ItemSpellDamageReduction(f.hero), 0.33f, 0.001f);
    T_ASSERT(S_SpellDamage(f.hero, f.enemy, 100));
    held_damage = 500.0f - f.hero->health.value;
    T_ASSERT(G_DropItem(f.hero, 0));
    T_FEQ(S_ItemSpellDamageReduction(f.hero), 0.0f, 0.001f);
    T_ASSERT(S_SpellDamage(f.hero, f.enemy, 100));
    unheld_damage = 500.0f - held_damage - f.hero->health.value;
    T_FEQ(held_damage / unheld_damage, 0.67f, 0.02f);
    re_done(&f);
}

TEST(retail_item_effect, orb_of_frost_slows_attack_and_movement_for_authored_duration) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y3;X12\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\n"
        "C;Y1;X5;K\"DataC1\"\nC;Y1;X6;K\"DataD1\"\nC;Y1;X7;K\"DataE1\"\n"
        "C;Y1;X8;K\"UnitID1\"\nC;Y1;X9;K\"Dur1\"\nC;Y1;X10;K\"HeroDur1\"\n"
        "C;Y1;X11;K\"BuffID1\"\nC;Y1;X12;K\"levels\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K\"6\"\n"
        "C;Y2;X5;K\"1\"\nC;Y2;X6;K\"1\"\nC;Y2;X7;K\"1\"\nC;Y2;X12;K\"1\"\n"
        "C;Y3;X1;K\"AIob\"\nC;Y3;X2;K\"AIob\"\nC;Y3;X3;K\"6\"\n"
        "C;Y3;X9;K\"3\"\nC;Y3;X10;K\"1\"\nC;Y3;X11;K\"Bfro\"\nC;Y3;X12;K\"1\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"droppable\"\n"
        "C;Y2;X1;K\"ofro\"\nC;Y2;X2;K\"AIob\"\nC;Y2;X3;K\"true\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    re_equip(&f, "ofro", 0);
    T_FEQ(f.hero->unit_state->attack1.temporaryDamageBonus, 6, 0.001f);
    S_ResolveAttackHit(f.hero, f.enemy, 20);
    T_ASSERT(S_UnitHasStatus(f.enemy, FS_SLKKey("Bfro")));
    T_FEQ(unit_status_modifier_total(f.enemy, WC3_STATUS_MOD_MOVE_SPEED_PERCENT), -0.5f, 0.001f);
    T_FEQ(unit_status_modifier_total(f.enemy, WC3_STATUS_MOD_ATTACK_SPEED_PERCENT), -0.25f, 0.001f);
    re_run_frame_at(f.enemy, level.time + 3000);
    T_ASSERT(!S_UnitHasStatus(f.enemy, FS_SLKKey("Bfro")));
    T_FEQ(unit_status_modifier_total(f.enemy, WC3_STATUS_MOD_MOVE_SPEED_PERCENT), 0, 0.001f);
    T_FEQ(unit_status_modifier_total(f.enemy, WC3_STATUS_MOD_ATTACK_SPEED_PERCENT), 0, 0.001f);
    re_done(&f);
}

TEST(retail_item_effect, orb_of_slow_grants_air_attack_and_authored_slow_proc) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y4;X12\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\n"
        "C;Y1;X5;K\"DataC1\"\nC;Y1;X6;K\"DataD1\"\nC;Y1;X7;K\"DataE1\"\n"
        "C;Y1;X8;K\"UnitID1\"\nC;Y1;X9;K\"Dur1\"\nC;Y1;X10;K\"HeroDur1\"\n"
        "C;Y1;X11;K\"BuffID1\"\nC;Y1;X12;K\"levels\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K\"6\"\n"
        "C;Y2;X5;K\"1\"\nC;Y2;X6;K\"1\"\nC;Y2;X7;K\"1\"\nC;Y2;X12;K\"1\"\n"
        "C;Y3;X1;K\"AIsb\"\nC;Y3;X2;K\"AIsb\"\nC;Y3;X3;K\"13\"\n"
        "C;Y3;X4;K\"100\"\nC;Y3;X5;K\"100\"\nC;Y3;X8;K\"AIos\"\nC;Y3;X12;K\"1\"\n"
        "C;Y4;X1;K\"AIos\"\nC;Y4;X2;K\"Aslo\"\nC;Y4;X3;K\"0.4\"\n"
        "C;Y4;X4;K\"0.3\"\nC;Y4;X9;K\"7\"\nC;Y4;X10;K\"3\"\n"
        "C;Y4;X11;K\"Bslo\"\nC;Y4;X12;K\"1\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"droppable\"\n"
        "C;Y2;X1;K\"oslo\"\nC;Y2;X2;K\"AIsb\"\nC;Y2;X3;K\"true\"\nE\n";
    UnitWeapons_t weapons = { .attacksEnabled = 1 };
    retailEffectFixture_t f;
    edict_t *hero_target;
    re_init(&f, ability_slk, items);
    f.hero->data.UnitWeapons = &weapons;
    f.hero->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    f.enemy->targtype = TARG_AIR;
    T_ASSERT(!S_AttackCanTarget(f.hero, f.enemy));
    re_equip(&f, "oslo", 0);
    T_FEQ(f.hero->unit_state->attack1.temporaryDamageBonus, 13, 0.001f);
    T_ASSERT(S_AttackCanTarget(f.hero, f.enemy));
    T_EQ(S_AbilityItem(FS_SLKKey("AIos")).ability->proc, CAbilitySlow);
    S_ResolveAttackHit(f.hero, f.enemy, 20);
    T_ASSERT(S_UnitHasStatus(f.enemy, FS_SLKKey("Bslo")));
    heroabilitystatus_t *air_slow = unit_findstatus(f.enemy, FS_SLKKey("Bslo"));
    T_NOT_NULL(air_slow);
    if (air_slow) T_EQ(air_slow->timestamp, level.time + 7000);
    T_FEQ(S_HumanMoveFactor(f.enemy), 0.6f, 0.001f);
    T_FEQ(unit_status_modifier_total(f.enemy, WC3_STATUS_MOD_ATTACK_SPEED_PERCENT), -0.3f, 0.001f);

    hero_target = alloc_test_unit(FS_SLKKey("Hpal"), 80, 0);
    hero_target->s.player = 1;
    hero_target->spawn_time = level.time;
    hero_target->targtype = TARG_GROUND;
    S_ResolveAttackHit(f.hero, hero_target, 20);
    T_ASSERT(S_UnitHasStatus(hero_target, FS_SLKKey("Bslo")));
    heroabilitystatus_t *hero_slow = unit_findstatus(hero_target, FS_SLKKey("Bslo"));
    T_NOT_NULL(hero_slow);
    if (hero_slow) T_EQ(hero_slow->timestamp, level.time + 3000);
    T_ASSERT(G_DropItem(f.hero, 0));
    T_FEQ(f.hero->unit_state->attack1.temporaryDamageBonus, 0, 0.001f);
    T_ASSERT(!S_AttackCanTarget(f.hero, f.enemy));
    re_done(&f);
}

TEST(retail_item_effect, orb_of_fire_splashes_full_attack_damage_to_nearby_enemies) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y3;X8\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataC1\"\n"
        "C;Y1;X5;K\"DataD1\"\nC;Y1;X6;K\"DataE1\"\n"
        "C;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"levels\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K\"6\"\n"
        "C;Y2;X4;K\"1\"\nC;Y2;X5;K\"1\"\nC;Y2;X6;K\"1\"\nC;Y2;X8;K\"1\"\n"
        "C;Y3;X1;K\"AIfb\"\nC;Y3;X2;K\"AIfb\"\nC;Y3;X3;K\"11\"\n"
        "C;Y3;X6;K\"2\"\nC;Y3;X7;K\"80\"\nC;Y3;X8;K\"1\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"ofir\"\nC;Y2;X2;K\"AIfb\"\nE\n";
    retailEffectFixture_t f;
    edict_t *nearby, *outside, *ranged_nearby, *ally;
    re_init(&f, ability_slk, items);
    f.enemy->s.origin2 = (vec2_t){ 64, 0 };
    nearby = alloc_test_unit(FS_SLKKey("hfoo"), 110, 0);
    outside = alloc_test_unit(FS_SLKKey("hfoo"), 180, 0);
    ranged_nearby = alloc_test_unit(FS_SLKKey("hfoo"), 240, 0);
    ally = alloc_test_unit(FS_SLKKey("hfoo"), 100, 20);
    nearby->s.player = outside->s.player = ranged_nearby->s.player = 1;
    ally->s.player = 0;
    nearby->svflags |= SVF_MONSTER;
    outside->svflags |= SVF_MONSTER;
    ranged_nearby->svflags |= SVF_MONSTER;
    ally->svflags |= SVF_MONSTER;
    nearby->targtype = outside->targtype = ranged_nearby->targtype = ally->targtype = TARG_GROUND;
    nearby->spawn_time = outside->spawn_time = ranged_nearby->spawn_time = ally->spawn_time = level.time;
    nearby->health.value = nearby->health.max_value = 500;
    outside->health.value = outside->health.max_value = 500;
    ranged_nearby->health.value = ranged_nearby->health.max_value = 500;
    ally->health.value = ally->health.max_value = 500;
    re_equip(&f, "ofir", 0);
    T_FEQ(f.hero->unit_state->attack1.temporaryDamageBonus, 11, 0.001f);
    T_FEQ(S_SpellNumber(FS_SLKKey("AIfb"), ABILITY_NUMBER_AREA, 1), 80, 0.001f);
    T_ASSERT(S_SpellIsAliveTarget(nearby));
    T_ASSERT(S_SpellIsEnemy(f.hero, nearby));
    T_ASSERT(S_AttackHitAllowed(f.hero, f.enemy, nearby));
    /* Retail Orb of Fire (AIfb) splashes only DataA (11 here), not full primary damage (100). */
    S_ResolveAttackHit(f.hero, f.enemy, 100);
    T_FEQ(nearby->health.value, 489, 0.001f);
    T_FEQ(outside->health.value, 500, 0.001f);
    T_FEQ(ally->health.value, 500, 0.001f);
    f.hero->unit_state->attack1.weapon = WPN_MISSILE;
    S_ResolveAttackHit(f.hero, outside, 100);
    T_FEQ(ranged_nearby->health.value, 489, 0.001f);
    re_done(&f);
}

TEST(retail_item_effect, shield_of_honor_provides_authored_command_aura) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y2;X8\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Area1\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"DataC1\"\n"
        "C;Y1;X7;K\"targs1\"\nC;Y1;X8;K\"BuffID1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X4;K\"6\"\n"
        "C;Y2;X6;K\"1\"\nC;Y2;X7;K\"1\"\n"
        "C;Y3;X1;K\"AIcd\"\nC;Y3;X2;K\"AOac\"\n"
        "C;Y3;X3;K\"900\"\nC;Y3;X4;K\"0.1\"\nC;Y3;X5;K\"1\"\nC;Y3;X6;K\"1\"\n"
        "C;Y3;X7;K\"air,ground,friend,self,vuln,invu\"\nC;Y3;X8;K\"BOac\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"droppable\"\n"
        "C;Y2;X1;K\"shhn\"\nC;Y2;X2;K\"AIcd\"\nC;Y2;X3;K\"1\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    f.enemy->s.player = 0;
    f.enemy->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = 90.0f);
    re_equip(&f, "shhn", 0);
    auras_begin();
    T_FEQ(S_CommandAuraAttackBonus(f.enemy), 0.1f, 0.001f);
    Vector2_set(&f.enemy->s.origin2, 1000, 0);
    auras_end();
    T_FEQ(S_CommandAuraAttackBonus(f.enemy), 0.0f, 0.001f);
    Vector2_set(&f.enemy->s.origin2, 64, 0);
    T_ASSERT(G_DropItem(f.hero, 0));
    level.framenum++;
    level.time += AURA_UPDATE_MS;
    T_FEQ(S_CommandAuraAttackBonus(f.enemy), 0.0f, 0.001f);
    re_done(&f);
}

TEST(retail_item_effect, bladebane_armor_grants_nearby_units_one_armor) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y4;X11\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\n"
        "C;Y1;X4;K\"DataB1\"\nC;Y1;X5;K\"DataC1\"\nC;Y1;X6;K\"DataD1\"\n"
        "C;Y1;X7;K\"DataE1\"\nC;Y1;X8;K\"Area1\"\nC;Y1;X9;K\"targs1\"\n"
        "C;Y1;X10;K\"BuffID1\"\nC;Y1;X11;K\"levels\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K\"6\"\n"
        "C;Y2;X4;K\"1\"\nC;Y2;X5;K\"1\"\nC;Y2;X6;K\"1\"\nC;Y2;X7;K\"1\"\nC;Y2;X11;K\"1\"\n"
        "C;Y3;X1;K\"AId7\"\nC;Y3;X2;K\"AIde\"\nC;Y3;X3;K\"7\"\nC;Y3;X11;K\"1\"\n"
        "C;Y4;X1;K\"AIad\"\nC;Y4;X2;K\"AHad\"\nC;Y4;X3;K\"1\"\nC;Y4;X8;K\"900\"\n"
        "C;Y4;X9;K\"air,ground,friend,self,vuln,invu\"\nC;Y4;X10;K\"BHad\"\nC;Y4;X11;K\"1\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"blba\"\nC;Y2;X2;K\"AId7,AIad\"\nE\n";
    retailEffectFixture_t f;
    float const base_armor = 0.0f;
    re_init(&f, ability_slk, items);
    f.enemy->s.player = 0;
    re_equip(&f, "blba", 0);
    auras_begin();
    T_FEQ(S_DevotionArmorBonus(f.enemy), 1.0f, 0.001f);
    T_FEQ(G_UnitArmorValue(f.enemy), base_armor + 1.0f, 0.001f);
    Vector2_set(&f.enemy->s.origin2, 1000, 0);
    auras_end();
    T_FEQ(S_DevotionArmorBonus(f.enemy), 0.0f, 0.001f);
    T_FEQ(G_UnitArmorValue(f.enemy), base_armor, 0.001f);
    re_done(&f);
}

TEST(retail_item_effect, gloves_of_spell_mastery_control_summoned_units_from_inventory) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y3;X11\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Cost1\"\nC;Y1;X6;K\"Cool1\"\n"
        "C;Y1;X7;K\"Rng1\"\nC;Y1;X8;K\"DataB1\"\nC;Y1;X9;K\"BuffID1\"\n"
        "C;Y1;X10;K\"DataA1\"\nC;Y1;X11;K\"DataC1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X5;K\"1\"\nC;Y2;X6;K\"1\"\nC;Y2;X7;K\"1\"\nC;Y2;X9;K\"1\"\n"
        "C;Y2;X10;K\"6\"\nC;Y2;X11;K\"1\"\n"
        "C;Y3;X1;K\"AIcm\"\nC;Y3;X2;K\"Acmg\"\nC;Y3;X3;K\"1\"\n"
        "C;Y3;X4;K\"air,ground,enemy,neutral,ward\"\nC;Y3;X5;K\"25\"\n"
        "C;Y3;X6;K\"5\"\nC;Y3;X7;K\"700\"\nC;Y3;X8;K\"0.3\"\nC;Y3;X9;K\"Bcmg\"\nC;Y3;X10;K\"5\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X4\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y1;X3;K\"uses\"\nC;Y1;X4;K\"perishable\"\n"
        "C;Y2;X1;K\"gvsm\"\nC;Y2;X2;K\"AIcm,AIi6\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"true\"\nE\n";
    retailEffectFixture_t f;
    edict_t *summoner, *summon, *player, *gloves;
    gameClient_t *client;
    re_init(&f, ability_slk, items);
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    player = &g_edicts[0];
    player->client->ps.number = 0;
    client = player->client;
    summoner = alloc_test_unit(FS_SLKKey("oshm"), 256, 0);
    summon = f.enemy;
    summoner->s.player = summon->s.player = 1;
    summoner->svflags |= SVF_MONSTER;
    summoner->spawn_time = level.time;
    summon->targtype = TARG_GROUND;
    summon->owner = summoner;
    summon->summon_ability = FS_SLKKey("Asum");
    summon->health.value = 200;
    f.hero->mana.value = f.hero->mana.max_value = 100;
    G_SelectEntity(client, f.hero);
    gloves = re_equip(&f, "gvsm", 0);
    G_GetItem(gloves)->charges = 1;
    G_UseItem(f.hero, 0);
    T_NOT_NULL(client->menu.on_entity_selected);
    if (client->menu.on_entity_selected) client->menu.on_entity_selected(player, summon);
    T_EQ(summon->s.player, 0u);
    T_EQ(summon->owner, f.hero);
    re_done(&f);
}

TEST(retail_item_effect, warsong_battle_drums_provide_authored_command_aura) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y2;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Area1\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataC1\"\n"
        "C;Y1;X6;K\"targs1\"\nC;Y1;X7;K\"BuffID1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X4;K\"6\"\nC;Y2;X5;K\"1\"\n"
        "C;Y3;X1;K\"AIcd\"\nC;Y3;X2;K\"AOac\"\n"
        "C;Y3;X3;K\"900\"\nC;Y3;X4;K\"0.1\"\nC;Y3;X5;K\"1\"\n"
        "C;Y3;X6;K\"air,ground,friend,self,vuln,invu\"\nC;Y3;X7;K\"BOac\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"ward\"\nC;Y2;X2;K\"AIcd\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    f.enemy->s.player = 0;
    f.enemy->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_PIERCE, .weapon = WPN_MISSILE, .range = 400.0f);
    re_equip(&f, "ward", 0);
    auras_begin();
    T_FEQ(S_CommandAuraAttackBonus(f.enemy), 0.1f, 0.001f);
    re_done(&f);
}

TEST(retail_item_effect, legion_doom_horn_provides_authored_unholy_aura) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y3;X8\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Area1\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"DataC1\"\n"
        "C;Y1;X7;K\"targs1\"\nC;Y1;X8;K\"BuffID1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X4;K\"6\"\nC;Y2;X6;K\"1\"\n"
        "C;Y3;X1;K\"AIau\"\nC;Y3;X2;K\"AUau\"\n"
        "C;Y3;X3;K\"900\"\nC;Y3;X4;K\"0.1\"\nC;Y3;X5;K\"0.5\"\n"
        "C;Y3;X7;K\"air,ground,friend,self,vuln,invu\"\nC;Y3;X8;K\"BUau\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"droppable\"\n"
        "C;Y2;X1;K\"lgdh\"\nC;Y2;X2;K\"AIau\"\nC;Y2;X3;K\"1\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    f.enemy->s.player = 0;
    re_equip(&f, "lgdh", 0);
    auras_begin();
    T_FEQ(S_UnholyMoveBonus(f.enemy), 0.1f, 0.001f);
    T_FEQ(S_UnholyHealthRegen(f.enemy), 0.5f, 0.001f);
    Vector2_set(&f.enemy->s.origin2, 1000, 0);
    auras_end();
    T_FEQ(S_UnholyMoveBonus(f.enemy), 0.0f, 0.001f);
    T_FEQ(S_UnholyHealthRegen(f.enemy), 0.0f, 0.001f);
    Vector2_set(&f.enemy->s.origin2, 64, 0);
    T_ASSERT(G_DropItem(f.hero, 0));
    level.framenum++;
    level.time += AURA_UPDATE_MS;
    T_FEQ(S_UnholyMoveBonus(f.enemy), 0.0f, 0.001f);
    T_FEQ(S_UnholyHealthRegen(f.enemy), 0.0f, 0.001f);
    re_done(&f);
}

TEST(retail_item_effect, allerias_flute_boosts_nearby_ranged_units) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y2;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Area1\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataC1\"\nC;Y1;X6;K\"targs1\"\nC;Y1;X7;K\"BuffID1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X4;K\"6\"\nC;Y2;X5;K\"1\"\n"
        "C;Y3;X1;K\"AIar\"\nC;Y3;X2;K\"AEar\"\n"
        "C;Y3;X3;K\"900\"\nC;Y3;X4;K\"0.1\"\nC;Y3;X5;K\"1\"\n"
        "C;Y3;X6;K\"air,ground,friend,self,vuln,invu\"\nC;Y3;X7;K\"BEar\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"afac\"\nC;Y2;X2;K\"AIar\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    f.enemy->s.player = 0;
    f.enemy->unit_state->attack1.type = ATK_NORMAL;
    re_equip(&f, "afac", 0);
    auras_begin();
    T_FEQ(S_TrueshotAttackBonus(f.enemy), 0.0f, 0.001f);
    f.enemy->unit_state->attack1.weapon = WPN_MISSILE;
    level.time += AURA_CHECK_MS; /* the next check finds the new weapon */
    T_FEQ(S_TrueshotAttackBonus(f.enemy), 0.1f, 0.001f);
    Vector2_set(&f.enemy->s.origin2, 1000, 0);
    auras_end();
    T_FEQ(S_TrueshotAttackBonus(f.enemy), 0.0f, 0.001f);
    re_done(&f);
}

TEST(retail_item_effect, mindstaff_provides_authored_brilliance_aura) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y3;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Area1\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataC1\"\nC;Y1;X6;K\"targs1\"\nC;Y1;X7;K\"BuffID1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X4;K\"6\"\nC;Y2;X5;K\"1\"\n"
        "C;Y3;X1;K\"AIba\"\nC;Y3;X2;K\"AHab\"\n"
        "C;Y3;X3;K\"900\"\nC;Y3;X4;K\"0.75\"\n"
        "C;Y3;X6;K\"air,ground,friend,self,vuln,invu\"\nC;Y3;X7;K\"BHab\"\n"
        "C;Y4;X1;K\"AI2m\"\nC;Y4;X2;K\"AImm\"\nC;Y4;X4;K\"200\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"mnsf\"\nC;Y2;X2;K\"AI2m,AIba\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    f.enemy->s.player = 0;
    re_equip(&f, "mnsf", 0);
    auras_begin();
    T_FEQ(S_BrillianceManaRegen(f.enemy), 0.75f, 0.001f);
    Vector2_set(&f.enemy->s.origin2, 1000, 0);
    auras_end();
    T_FEQ(S_BrillianceManaRegen(f.enemy), 0.0f, 0.001f);
    re_done(&f);
}

TEST(retail_item_effect, rusty_mining_pick_bash_stuns_on_attack) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y4;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\n"
        "C;Y1;X4;K\"DataC1\"\nC;Y1;X5;K\"Dur1\"\nC;Y1;X6;K\"HeroDur1\"\nC;Y1;X7;K\"DataB1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K\"6\"\nC;Y2;X4;K\"1\"\n"
        "C;Y3;X1;K\"AItg\"\nC;Y3;X2;K\"AItg\"\nC;Y3;X3;K\"1\"\n"
        "C;Y4;X1;K\"AIbx\"\nC;Y4;X2;K\"AHbh\"\nC;Y4;X3;K\"100\"\n"
        "C;Y4;X4;K\"25\"\nC;Y4;X5;K\"2\"\nC;Y4;X6;K\"2\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"rump\"\nC;Y2;X2;K\"AItg,AIbx\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    f.enemy->unit_state->attack1.type = ATK_NORMAL;
    f.enemy->targtype = TARG_GROUND;
    re_equip(&f, "rump", 0);
    S_ResolveAttackHit(f.hero, f.enemy, 10);
    T_ASSERT(f.enemy->health.value < 500.0f);
    T_NOT_NULL(unit_findstatus(f.enemy, MAKEFOURCC('B','s','t','u')));
    T_EQ(unit_findstatus(f.enemy, MAKEFOURCC('B','s','t','u'))->timestamp, level.time + 2000);
    re_done(&f);
}

TEST(retail_item_effect, ancient_janggo_provides_authored_endurance_aura) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y2;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Area1\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"DataC1\"\nC;Y1;X7;K\"targs1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X4;K\"6\"\nC;Y2;X6;K\"1\"\n"
        "C;Y3;X1;K\"AIae\"\nC;Y3;X2;K\"AOae\"\nC;Y3;X3;K\"900\"\n"
        "C;Y3;X4;K\"0.1\"\nC;Y3;X5;K\"0.05\"\nC;Y3;X7;K\"air,ground,friend,self,vuln,invu\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"droppable\"\n"
        "C;Y2;X1;K\"ajen\"\nC;Y2;X2;K\"AIae\"\nC;Y2;X3;K\"1\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    f.enemy->s.player = 0;
    re_equip(&f, "ajen", 0);
    auras_begin();
    T_FEQ(S_EnduranceMoveBonus(f.enemy), 0.1f, 0.001f);
    T_FEQ(S_EnduranceAttackBonus(f.enemy), 0.05f, 0.001f);
    Vector2_set(&f.enemy->s.origin2, 1000, 0);
    level.time += AURA_UPDATE_MS;
    T_FEQ(S_EnduranceMoveBonus(f.enemy), 0.1f, 0.001f);
    T_FEQ(S_EnduranceAttackBonus(f.enemy), 0.05f, 0.001f);
    level.time += AURA_UPDATE_MS;
    T_FEQ(S_EnduranceMoveBonus(f.enemy), 0.0f, 0.001f);
    T_FEQ(S_EnduranceAttackBonus(f.enemy), 0.0f, 0.001f);
    re_done(&f);
}

TEST(retail_item_effect, gem_of_true_sight_detects_enemies_from_carrier) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y2;X5\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Rng1\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataC1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X4;K\"6\"\nC;Y2;X5;K\"1\"\n"
        "C;Y3;X1;K\"Adt1\"\nC;Y3;X2;K\"Adet\"\nC;Y3;X3;K\"1100\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"droppable\"\n"
        "C;Y2;X1;K\"gemt\"\nC;Y2;X2;K\"Adt1\"\nC;Y2;X3;K\"1\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    re_equip(&f, "gemt", 0);
    T_ASSERT(S_UnitIsDetectedByPlayer(f.enemy, 0));
    Vector2_set(&f.enemy->s.origin2, 1200, 0);
    T_ASSERT(!S_UnitIsDetectedByPlayer(f.enemy, 0));
    Vector2_set(&f.enemy->s.origin2, 64, 0);
    T_ASSERT(G_DropItem(f.hero, 0));
    T_ASSERT(!S_UnitIsDetectedByPlayer(f.enemy, 0));
    re_done(&f);
}


TEST(retail_item_effect, item_cooldown_id_blocks_shared_item_use) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y2;X8\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs\"\n"
        "C;Y1;X5;K\"Area1\"\nC;Y1;X6;K\"Dur1\"\n"
        "C;Y1;X7;K\"Cool1\"\nC;Y1;X8;K\"CasterArt\"\n"
        "C;Y2;X1;K\"AItb\"\nC;Y2;X2;K\"AItb\"\n"
        "C;Y2;X3;K\"1\"\nC;Y2;X4;K\"air,ground,enemy\"\n"
        "C;Y2;X5;K\"100\"\nC;Y2;X6;K\"20\"\n"
        "C;Y2;X7;K\"30\"\n"
        "C;Y2;X8;K\"Abilities\\\\Spells\\\\Items\\\\AItb\\\\AItbTarget.mdl\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"dust\"\nC;Y2;X2;K\"AItb\"\nE\n";
    static ItemData_t item_data = { .abilList = "AItb", .cooldownID = "A001" };
    retailEffectFixture_t f;
    edict_t *player, *dust;
    gameClient_t *client;
    uint32_t shared_cooldown;

    re_init(&f, ability_slk, items);
    player = G_GetPlayerEntityByNumber(0);
    client = player ? player->client : NULL;
    T_NOT_NULL(client);
    if (!client) { re_done(&f); return; }
    f.hero->s.player = 0;
    G_SelectEntity(client, f.hero);
    dust = re_equip(&f, "dust", 0);
    dust->data.ItemData = &item_data;
    shared_cooldown = G_ItemCooldownCode(dust, FS_SLKKey("AItb"));

    G_UseItem(f.hero, 0);
    T_NOT_NULL(unit_findstatus(f.enemy, FS_SLKKey("Bdet")));
    T_ASSERT(!S_SpellCooldownReady(f.hero, shared_cooldown));
    unit_removestatus(f.enemy, unit_findstatus(f.enemy, FS_SLKKey("Bdet")), STATUS_REMOVE_SCRIPT);
    G_UseItem(f.hero, 0);
    T_NULL(unit_findstatus(f.enemy, FS_SLKKey("Bdet")));
    T_ASSERT(!S_SpellCooldownReady(f.hero, shared_cooldown));

    level.time += 30000;
    G_UseItem(f.hero, 0);
    T_NOT_NULL(unit_findstatus(f.enemy, FS_SLKKey("Bdet")));
    re_done(&f);
}

/* This item is stocked as oli2 -> AIll, with parent AIsb. The legacy AIlb orb
 * is not this item. AIll owns the +damage pickup handler while the on-hit
 * effect dispatches the separately authored AIpg Purge. */
TEST(retail_item_effect, oli2_AIll_resolves_attack_bonus_handler) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y3;X11\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\n"
        "C;Y1;X5;K\"DataC1\"\nC;Y1;X6;K\"DataD1\"\n"
        "C;Y1;X7;K\"DataE1\"\nC;Y1;X8;K\"UnitID1\"\n"
        "C;Y1;X11;K\"DataA1\"\n"
        "C;Y2;X1;K\"AIll\"\nC;Y2;X2;K\"AIsb\"\n"
        "C;Y2;X3;K\"5\"\nC;Y2;X4;K\"35\"\n"
        "C;Y2;X5;K\"10\"\nC;Y2;X6;K\"35\"\n"
        "C;Y2;X7;K\"2\"\nC;Y2;X8;K\"AIpg\"\nC;Y2;X12;K\"1\"\n"
        "C;Y3;X1;K\"AInv\"\nC;Y3;X2;K\"AInv\"\nC;Y3;X3;K\"6\"\n"
        "C;Y3;X5;K\"1\"\nC;Y3;X6;K\"1\"\nC;Y3;X7;K\"1\"\nC;Y3;X12;K\"1\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"oli2\"\nC;Y2;X2;K\"AIll\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    edict_t *item = re_equip(&f, "oli2", 0);
    T_STREQ(G_ItemAbilityList(item), "AIll");
    abilityitem_t const ability = S_AbilityItem(FS_SLKKey("AIll"));
    T_EQ(ability.code, FS_SLKKey("AIll"));
    T_NOT_NULL(ability.ability);
    if (ability.ability) T_EQ(ability.ability->proc, CAbilityAttackBonus);
    T_EQ(G_AbilityCode(FS_SLKKey("AIll")), FS_SLKKey("AIsb"));
    re_done(&f);
}

/* Exercise nonstock DataB while documenting the current state-only contract:
 * DataB does not alter armor because BIcb has no armor consumer yet. */
TEST(retail_item_effect, ocor_nonstock_data_keeps_status_without_armor_consumer) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y3;X10\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\n"
        "C;Y1;X5;K\"Dur1\"\nC;Y1;X6;K\"HeroDur1\"\n"
        "C;Y1;X7;K\"BuffID1\"\nC;Y1;X8;K\"DataE1\"\n"
        "C;Y1;X9;K\"DataC1\"\nC;Y1;X10;K\"DataD1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\n"
        "C;Y2;X3;K\"6\"\nC;Y2;X8;K\"1\"\nC;Y2;X9;K\"1\"\nC;Y2;X10;K\"1\"\n"
        "C;Y3;X1;K\"AIcb\"\nC;Y3;X2;K\"AIcb\"\n"
        "C;Y3;X3;K\"5\"\nC;Y3;X4;K\"7\"\n"
        "C;Y3;X5;K\"3\"\nC;Y3;X6;K\"3\"\n"
        "C;Y3;X7;K\"BIcb\"\nC;Y3;X8;K\"2\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"droppable\"\n"
        "C;Y2;X1;K\"ocor\"\nC;Y2;X2;K\"AIcb\"\nC;Y2;X3;K\"true\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    float const base = G_UnitArmorValue(f.enemy);
    re_equip(&f, "ocor", 0);
    S_ResolveAttackHit(f.hero, f.enemy, 20);
    T_ASSERT(S_UnitHasStatus(f.enemy, FS_SLKKey("BIcb")));
    /* Retail BIcb reduces armor by authored AIcb DataB1 (7 here) until expiry. */
    T_FEQ(G_UnitArmorValue(f.enemy), base - 7.0f, 0.001f);
    re_run_frame_at(f.enemy, level.time + 3000);
    T_FEQ(G_UnitArmorValue(f.enemy), base, 0.001f);
    re_done(&f);
}

TEST(retail_item_effect, oli2_AIll_applies_authored_attack_bonus_and_purge_proc) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y4;X12\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\n"
        "C;Y1;X5;K\"DataC1\"\nC;Y1;X6;K\"DataD1\"\n"
        "C;Y1;X7;K\"DataE1\"\nC;Y1;X8;K\"UnitID1\"\n"
        "C;Y1;X9;K\"Dur1\"\nC;Y1;X10;K\"HeroDur1\"\n"
        "C;Y1;X11;K\"BuffID1\"\nC;Y1;X12;K\"levels\"\n"
        "C;Y2;X1;K\"AIll\"\nC;Y2;X2;K\"AIsb\"\n"
        "C;Y2;X3;K\"5\"\nC;Y2;X4;K\"100\"\n"
        "C;Y2;X5;K\"10\"\nC;Y2;X6;K\"100\"\n"
        "C;Y2;X7;K\"2\"\nC;Y2;X8;K\"AIpg\"\nC;Y2;X12;K\"1\"\n"
        "C;Y3;X1;K\"AIpg\"\nC;Y3;X2;K\"Aprg\"\n"
        "C;Y3;X3;K\"5\"\nC;Y3;X5;K\"150\"\nC;Y3;X6;K\"3\"\n"
        "C;Y3;X7;K\"1\"\nC;Y3;X9;K\"15\"\n"
        "C;Y3;X10;K\"5\"\nC;Y3;X11;K\"Bprg\"\nC;Y3;X12;K\"1\"\n"
        "C;Y4;X1;K\"AInv\"\nC;Y4;X2;K\"AInv\"\nC;Y4;X3;K\"6\"\n"
        "C;Y4;X5;K\"1\"\nC;Y4;X6;K\"1\"\nC;Y4;X7;K\"1\"\nC;Y4;X12;K\"1\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"oli2\"\nC;Y2;X2;K\"AIll\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    re_equip(&f, "oli2", 0);
    T_FEQ(f.hero->unit_state->attack1.temporaryDamageBonus, 5, 0.001f);
    heroabilitystatus_t *buff = unit_applystatus(f.enemy, &(status_application_t){
        .buff = "Binf", .level = 1, .duration = 30.0f,
        .buff_flags = WC3_STATUS_BUFF_MAGICAL | WC3_STATUS_BUFF_POSITIVE
    });
    T_NOT_NULL(buff);
    T_ASSERT(S_UnitHasStatus(f.enemy, FS_SLKKey("Binf")));
    S_ResolveAttackHit(f.hero, f.enemy, 20);
    T_ASSERT(!S_UnitHasStatus(f.enemy, FS_SLKKey("Binf")));
    T_ASSERT(S_UnitHasStatus(f.enemy, FS_SLKKey("Bprg")));
    T_FEQ(S_PurgeMoveReduction(f.enemy), 1.0f, 0.001f); /* DataD=35 pauses the target */
    re_done(&f);
}

TEST(retail_item_effect, oli2_AIll_damages_enemy_summon_with_nested_ai_pg_value) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y4;X12\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\n"
        "C;Y1;X5;K\"DataC1\"\nC;Y1;X6;K\"DataD1\"\n"
        "C;Y1;X7;K\"DataE1\"\nC;Y1;X8;K\"UnitID1\"\n"
        "C;Y1;X9;K\"Dur1\"\nC;Y1;X10;K\"HeroDur1\"\n"
        "C;Y1;X11;K\"BuffID1\"\nC;Y1;X12;K\"levels\"\n"
        "C;Y2;X1;K\"AIll\"\nC;Y2;X2;K\"AIsb\"\n"
        "C;Y2;X3;K\"5\"\nC;Y2;X4;K\"100\"\n"
        "C;Y2;X5;K\"10\"\nC;Y2;X6;K\"100\"\n"
        "C;Y2;X7;K\"2\"\nC;Y2;X8;K\"AIpg\"\nC;Y2;X12;K\"1\"\n"
        "C;Y3;X1;K\"AIpg\"\nC;Y3;X2;K\"Aprg\"\n"
        "C;Y3;X3;K\"5\"\nC;Y3;X5;K\"150\"\nC;Y3;X6;K\"3\"\n"
        "C;Y3;X7;K\"1\"\nC;Y3;X9;K\"15\"\nC;Y3;X10;K\"5\"\n"
        "C;Y3;X11;K\"Bprg\"\nC;Y3;X12;K\"1\"\n"
        "C;Y4;X1;K\"AInv\"\nC;Y4;X2;K\"AInv\"\nC;Y4;X3;K\"6\"\n"
        "C;Y4;X5;K\"1\"\nC;Y4;X6;K\"1\"\nC;Y4;X7;K\"1\"\nC;Y4;X12;K\"1\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"oli2\"\nC;Y2;X2;K\"AIll\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    re_equip(&f, "oli2", 0);
    f.enemy->owner = f.hero;
    f.enemy->health.value = f.enemy->health.max_value = 500;
    S_ResolveAttackHit(f.hero, f.enemy, 20);
    T_FEQ(f.enemy->health.value, 330, 0.001f);
    re_done(&f);
}

/* chance zero must never trigger the nested Purge ability. */
TEST(retail_item_effect, oli2_AIll_respects_zero_proc_chance) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y4;X9\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\n"
        "C;Y1;X5;K\"UnitID1\"\nC;Y1;X6;K\"DataC1\"\n"
        "C;Y1;X7;K\"DataD1\"\nC;Y1;X8;K\"DataE1\"\nC;Y1;X9;K\"levels\"\n"
        "C;Y2;X1;K\"AIll\"\nC;Y2;X2;K\"AIsb\"\nC;Y2;X3;K\"5\"\n"
        "C;Y2;X4;K\"0\"\nC;Y2;X5;K\"AIpg\"\nC;Y2;X6;K\"1\"\n"
        "C;Y3;X1;K\"AIpg\"\nC;Y3;X2;K\"Aprg\"\nC;Y3;X5;K\"150\"\nC;Y3;X6;K\"1\"\n"
        "C;Y4;X1;K\"AInv\"\nC;Y4;X2;K\"AInv\"\nC;Y4;X3;K\"6\"\n"
        "C;Y4;X5;K\"1\"\nC;Y4;X6;K\"1\"\nC;Y4;X7;K\"1\"\nC;Y4;X8;K\"1\"\nC;Y4;X9;K\"1\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"oli2\"\nC;Y2;X2;K\"AIll\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    re_equip(&f, "oli2", 0);
    unit_addtimedstatus(f.enemy, "Binf", 1, 30.0f);
    T_ASSERT(S_UnitHasStatus(f.enemy, FS_SLKKey("Binf")));
    S_ResolveAttackHit(f.hero, f.enemy, 20);
    T_ASSERT(S_UnitHasStatus(f.enemy, FS_SLKKey("Binf")));
    T_ASSERT(!S_UnitHasStatus(f.enemy, FS_SLKKey("Bprg")));
    re_done(&f);
}

/* AIpl is caster-only; AIsl applies in its authored area. Both stop on damage
 * through the ordinary attack event, and recovery ticks through G_RunEntity. */
TEST(retail_item_effect, regeneration_items_follow_target_damage_and_scheduler) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y3;X8\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"HeroDur1\"\n"
        "C;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"BuffID1\"\n"
        "C;Y2;X1;K\"AIsl\"\nC;Y2;X2;K\"AIsl\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X4;K\"30\"\nC;Y2;X5;K\"0\"\nC;Y2;X6;K\"10\"\nC;Y2;X7;K\"80\"\nC;Y2;X8;K\"BIrg\"\n"
        "C;Y3;X1;K\"AIpl\"\nC;Y3;X2;K\"AIpl\"\nC;Y3;X3;K\"1\"\n"
        "C;Y3;X4;K\"0\"\nC;Y3;X5;K\"100\"\nC;Y3;X6;K\"10\"\nC;Y3;X7;K\"80\"\nC;Y3;X8;K\"BIrg\"\nE\n";
    char const *items = "ID;PWXL;N;EBB;Y2;X2\nC;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y2;X1;K\"test\"\nC;Y2;X2;K\"AIsl,AIpl\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    edict_t *ally = alloc_test_unit(FS_SLKKey("hfoo"), 40, 0);
    ally->s.player = 0; ally->svflags |= SVF_MONSTER; ally->spawn_time = level.time;
    f.hero->health.value = 400; ally->health.value = 400;
    f.hero->mana.value = 300; ally->mana.value = 300;
    static UnitBalance_t hero_balance;
    memset(&hero_balance, 0, sizeof(hero_balance));
    hero_balance.strength = 10;
    f.hero->data.UnitBalance = ally->data.UnitBalance = &hero_balance;
    abilityitem_t item = S_AbilityItem(FS_SLKKey("AIsl"));
    abilityCall_t call = MAKE(abilityCall_t, .item = &item);
    T_ASSERT(S_AbilityMessage(f.hero, A_ITEM_USE, &call));
    T_FEQ(f.hero->health.value, 403, 0.001f);
    T_FEQ(ally->health.value, 403, 0.001f);
    re_run_frame_at(f.hero, level.time + 1000);
    T_FEQ(f.hero->health.value, 406, 0.001f);
    S_ResolveAttackHit(f.enemy, f.hero, 5);
    T_NULL(unit_findstatus(f.hero, FS_SLKKey("BIrg")));
    T_NOT_NULL(unit_findstatus(ally, FS_SLKKey("BIrg")));
    T_FEQ(f.hero->health.value, 401, 0.001f);

    /* Damage at the exact expiry timestamp interrupts before the scheduler can
     * apply the final due regeneration pulse. */
    item = S_AbilityItem(FS_SLKKey("AIsl")); call.item = &item;
    T_ASSERT(S_AbilityMessage(f.hero, A_ITEM_USE, &call));
    float const before_expiry_hit = f.hero->health.value;
    level.time += 10000;
    S_ResolveAttackHit(f.enemy, f.hero, 5);
    T_NULL(unit_findstatus(f.hero, FS_SLKKey("BIrg")));
    T_FEQ(f.hero->health.value, before_expiry_hit - 5, 0.001f);

    re_run_frame_at(ally, level.time + 1000);
    T_ASSERT(ally->health.value > 403.0f);

    item = S_AbilityItem(FS_SLKKey("AIpl")); call.item = &item;
    T_ASSERT(S_AbilityMessage(f.hero, A_ITEM_USE, &call));
    T_FEQ(f.hero->mana.value, 310, 0.001f);
    T_FEQ(ally->mana.value, 300, 0.001f);
    re_run_frame_at(f.hero, level.time + 1000);
    T_FEQ(f.hero->mana.value, 320, 0.001f);
    S_ResolveAttackHit(f.enemy, f.hero, 5);
    T_NULL(unit_findstatus(f.hero, FS_SLKKey("BIrg")));
    re_run_frame_at(f.hero, level.time + 1000);
    T_FEQ(f.hero->mana.value, 320, 0.001f);

    item = S_AbilityItem(FS_SLKKey("AIsl")); call.item = &item;
    float const before_final_regen = f.hero->health.value;
    T_ASSERT(S_AbilityMessage(f.hero, A_ITEM_USE, &call));
    T_FEQ(f.hero->health.value, before_final_regen + 3, 0.001f);
    T_ASSERT(S_SpellDamage(f.hero, f.enemy, 5));
    T_NULL(unit_findstatus(f.hero, FS_SLKKey("BIrg")));
    float const after_spell_interrupt = f.hero->health.value;
    re_run_frame_at(f.hero, level.time + 1000);
    T_FEQ(f.hero->health.value, after_spell_interrupt, 0.001f);
    re_done(&f);
}


/* AIp1-AIp4 are caster-only replenishment potions. AIp5-AIp6 are area
 * replenishment scrolls. The retail AbilityData rows provide each amount,
 * duration, area, and BIrg lifecycle. */
TEST(retail_item_effect, replenishment_potions_and_scrolls_use_authored_targets_and_interrupt) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y7;X10\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"Dur1\"\nC;Y1;X7;K\"HeroDur1\"\n"
        "C;Y1;X8;K\"Area1\"\nC;Y1;X9;K\"BuffID1\"\nC;Y1;X10;K\"targs1\"\n"
        "C;Y2;X1;K\"AIp1\"\nC;Y2;X2;K\"AIp1\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X4;K\"100\"\nC;Y2;X5;K\"25\"\nC;Y2;X6;K\"30\"\nC;Y2;X7;K\"30\"\nC;Y2;X8;K\"0\"\nC;Y2;X9;K\"BIrg\"\nC;Y2;X10;K\"friend,self,organic\"\n"
        "C;Y3;X1;K\"AIp5\"\nC;Y3;X2;K\"AIp5\"\nC;Y3;X3;K\"1\"\n"
        "C;Y3;X4;K\"250\"\nC;Y3;X5;K\"100\"\nC;Y3;X6;K\"45\"\nC;Y3;X7;K\"45\"\nC;Y3;X8;K\"100\"\nC;Y3;X9;K\"BIrg\"\nC;Y3;X10;K\"friend,self,organic\"\n"
        "C;Y4;X1;K\"AIp6\"\nC;Y4;X2;K\"AIp6\"\nC;Y4;X3;K\"1\"\n"
        "C;Y4;X4;K\"450\"\nC;Y4;X5;K\"150\"\nC;Y4;X6;K\"45\"\nC;Y4;X7;K\"45\"\nC;Y4;X8;K\"100\"\nC;Y4;X9;K\"BIrg\"\nC;Y4;X10;K\"friend,self,organic\"\nE\n";
    retailEffectFixture_t f;
    edict_t *nearby, *outside, *target;
    abilityitem_t item;
    abilityCall_t call;
    static UnitBalance_t no_regen;
    memset(&no_regen, 0, sizeof(no_regen));
    no_regen.healthRegenType = "none";
    re_init(&f, ability_slk, "ID;PWXL;N;EBB;Y2;X2\nC;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y2;X1;K\"test\"\nC;Y2;X2;K\"AIp1,AIp5\"\nE\n");
    f.hero->data.UnitBalance = &no_regen;
    f.hero->health.value = 100; f.hero->health.max_value = 500;
    f.hero->mana.value = 50; f.hero->mana.max_value = 250;
    nearby = alloc_test_unit(FS_SLKKey("hfoo"), 40, 0);
    outside = alloc_test_unit(FS_SLKKey("hfoo"), 160, 0);
    nearby->s.player = outside->s.player = 0;
    nearby->svflags |= SVF_MONSTER; outside->svflags |= SVF_MONSTER;
    nearby->spawn_time = outside->spawn_time = level.time;
    nearby->targtype = outside->targtype = TARG_GROUND;
    nearby->data.UnitBalance = outside->data.UnitBalance = &no_regen;
    nearby->health.value = 100; nearby->health.max_value = 500;
    nearby->mana.value = 50; nearby->mana.max_value = 250;
    outside->health.value = 100; outside->health.max_value = 500;
    outside->mana.value = 50; outside->mana.max_value = 250;

    item = S_AbilityItem(FS_SLKKey("AIp1"));
    T_EQ(item.ability ? item.ability->proc : 0, CAbilityItemRegeneration);
    for (uint32_t i = 2; i <= 4; i++) { char code[] = {'A', 'I', 'p', (char)('0' + i), '\0'}; T_EQ(S_AbilityItem(FS_SLKKey(code)).ability->proc, CAbilityItemRegeneration); }
    call = MAKE(abilityCall_t, .item = &item);
    T_ASSERT(G_AbilityLevel(FS_SLKKey("AIp1"), 1) != NULL);
    T_ASSERT(S_SpellIsAliveTarget(f.hero));
    T_ASSERT(S_SpellIsFriend(f.hero, f.hero));
    T_ASSERT(S_SpellAllowsAreaTarget(FS_SLKKey("AIp1"), f.hero, f.hero));
    T_FEQ(S_SpellHeroDuration(FS_SLKKey("AIp1"), 1, f.hero), 30.0f, 0.001f);
    T_ASSERT(G_AbilityLevel(FS_SLKKey("AIp1"), 1)->area >= 0.0f);
    T_ASSERT(S_AbilityMessage(f.hero, A_ITEM_USE, &call));
    T_FEQ(f.hero->health.value, 100.0f, 0.001f);
    T_FEQ(f.hero->mana.value, 50.0f, 0.001f);
    re_run_frame_at(f.hero, level.time + 1000);
    T_FEQ(f.hero->health.value, 100.0f + 100.0f / 30.0f, 0.001f);
    T_FEQ(f.hero->mana.value, 50.0f + 25.0f / 30.0f, 0.001f);
    T_NULL(unit_findstatus(nearby, FS_SLKKey("BIrg")));
    S_ResolveAttackHit(f.enemy, f.hero, 5);
    T_NULL(unit_findstatus(f.hero, FS_SLKKey("BIrg")));

    target = nearby;
    item = S_AbilityItem(FS_SLKKey("AIp5")); call.item = &item;
    T_ASSERT(S_AbilityMessage(f.hero, A_ITEM_USE, &call));
    T_NOT_NULL(unit_findstatus(nearby, FS_SLKKey("BIrg")));
    T_FEQ(nearby->health.value, 100.0f + 250.0f / 45.0f, 0.001f);
    T_FEQ(nearby->mana.value, 50.0f + 100.0f / 45.0f, 0.001f);
    T_ASSERT(S_SpellIsAliveTarget(nearby));
    T_ASSERT(S_SpellIsFriend(f.hero, nearby));
    T_ASSERT(S_SpellAllowsAreaTarget(FS_SLKKey("AIp5"), f.hero, nearby));
    T_NULL(unit_findstatus(outside, FS_SLKKey("BIrg")));
    S_ResolveAttackHit(f.enemy, target, 5);
    T_NULL(unit_findstatus(target, FS_SLKKey("BIrg")));
    float const after_damage = target->health.value;
    re_run_frame_at(target, level.time + 1000);
    T_FEQ(target->health.value, after_damage, 0.001f);
    target->health.value = 100; target->mana.value = 50;
    item = S_AbilityItem(FS_SLKKey("AIp6")); call.item = &item;
    T_ASSERT(S_AbilityMessage(f.hero, A_ITEM_USE, &call));
    T_FEQ(target->health.value, 100.0f + 450.0f / 45.0f, 0.001f);
    T_FEQ(target->mana.value, 50.0f + 150.0f / 45.0f, 0.001f);
    re_done(&f);
}


/* AIpr is the full Clarity Potion: caster-only mana restoration over 45 s. */
TEST(retail_item_effect, clarity_potion_regenerates_mana_and_interrupts_on_damage) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y2;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"DataB1\"\nC;Y1;X5;K\"Dur1\"\nC;Y1;X6;K\"HeroDur1\"\nC;Y1;X7;K\"BuffID1\"\n"
        "C;Y2;X1;K\"AIpr\"\nC;Y2;X2;K\"AIpr\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X4;K\"200\"\nC;Y2;X5;K\"45\"\nC;Y2;X6;K\"45\"\nC;Y2;X7;K\"BIrg\"\nE\n";
    retailEffectFixture_t f;
    static UnitBalance_t no_regen;
    memset(&no_regen, 0, sizeof(no_regen));
    no_regen.healthRegenType = "none";
    re_init(&f, ability_slk, "ID;PWXL;N;EBB;Y2;X2\nC;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y2;X1;K\"pclr\"\nC;Y2;X2;K\"AIpr\"\nE\n");
    f.hero->data.UnitBalance = &no_regen;
    f.hero->mana.value = 100; f.hero->mana.max_value = 500;
    abilityitem_t item = S_AbilityItem(FS_SLKKey("AIpr"));
    T_EQ(item.ability ? item.ability->proc : 0, CAbilityItemRegeneration);
    abilityCall_t call = MAKE(abilityCall_t, .item = &item);
    T_ASSERT(S_AbilityMessage(f.hero, A_ITEM_USE, &call));
    T_FEQ(f.hero->health.value, 500.0f, 0.001f);
    T_FEQ(f.hero->mana.value, 100.0f, 0.001f);
    re_run_frame_at(f.hero, level.time + 1000);
    T_FEQ(f.hero->mana.value, 100.0f + 200.0f / 45.0f, 0.001f);
    T_NOT_NULL(unit_findstatus(f.hero, FS_SLKKey("BIrg")));
    S_ResolveAttackHit(f.enemy, f.hero, 10);
    T_NULL(unit_findstatus(f.hero, FS_SLKKey("BIrg")));
    float const after_interrupt = f.hero->mana.value;
    re_run_frame_at(f.hero, level.time + 1000);
    T_FEQ(f.hero->mana.value, after_interrupt, 0.001f);
    T_ASSERT(S_AbilityMessage(f.hero, A_ITEM_USE, &call));
    FOR_LOOP(i, 45) re_run_frame_at(f.hero, level.time + 1000);
    T_FEQ(f.hero->mana.value, after_interrupt + 200.0f, 0.001f);
    re_done(&f);
}


/* Retail Flare Gun (fgun/AIfa) is a charged, point-targeted Flare. */
/* The area is a non-stock 256, two tiles: 1.29.2 lights nothing for a reveal under one tile (fog-and-cinematics.md,
 * Radius modifiers), so the 100 this had would reveal nothing. */
TEST(retail_item_effect, flare_gun_targets_a_point_and_reveals_authored_radius) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y2;X5\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"Dur1\"\nC;Y1;X5;K\"Area1\"\n"
        "C;Y2;X1;K\"AIfa\"\nC;Y2;X2;K\"AIfa\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X4;K\"20\"\nC;Y2;X5;K\"256\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X4\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y1;X3;K\"uses\"\nC;Y1;X4;K\"perishable\"\n"
        "C;Y2;X1;K\"fgun\"\nC;Y2;X2;K\"AIfa\"\nC;Y2;X3;K\"3\"\nC;Y2;X4;K\"true\"\nE\n";
    retailEffectFixture_t f;
    edict_t *player, *item;
    vec2_t center = { 128, 128 }, nearby = { 180, 128 }, outside = { 512, 128 };
    cstring_t point_click[] = { "point", "128", "128" };
    re_init(&f, ability_slk, items);
    player = &g_edicts[0];
    player->client->ps.number = 0;
    game.clients[0].ps.rdflags &= ~RDF_NOFOG;
    f.hero->s.player = 0; f.hero->svflags |= SVF_MONSTER; f.hero->targtype = TARG_GROUND;
    f.hero->runtime.sight_radius.day = f.hero->runtime.sight_radius.night = 0;
    G_SelectEntity(player->client, f.hero);
    item = re_equip(&f, "fgun", 0);
    G_GetItem(item)->charges = 3;
    G_FowInit(); G_FowConnectPlayer(0);
    G_FowUpdate();
    abilityitem_t flare = S_AbilityItem(FS_SLKKey("AIfa"));
    T_NOT_NULL(flare.ability);
    if (!flare.ability) { G_FowShutdown(); re_done(&f); return; }
    T_EQ(flare.ability->proc, CAbilityFlare);
    cstring_t inventory_click[] = { "inventory", "0" };
    G_ClientCommand(player, 2, inventory_click);
    T_NOT_NULL(player->client->menu.on_location_selected);
    T_EQ(G_ItemCharges(item), 3);
    G_ClientCommand(player, 3, point_click);
    T_NULL(player->client->menu.on_location_selected);
    T_EQ(G_ItemCharges(item), 2);
    T_ASSERT(G_FowPointIsVisible(0, &center));
    T_ASSERT(G_FowPointIsVisible(0, &nearby));
    T_ASSERT(!G_FowPointIsVisible(0, &outside));
    FILTER_EDICTS(thinker, thinker->inuse && thinker->owner == f.hero &&
                  thinker->class_id == FS_SLKKey("AIfa") && G_GetChannel(thinker)) {
        T_FEQ(thinker->s.origin2.x, center.x, 0.001f);
        T_FEQ(thinker->s.origin2.y, center.y, 0.001f);
        T_EQ(thinker->spawn_time, level.time + 20000);
        G_FowShutdown(); re_done(&f); return;
    }
    T_ASSERT(false);
    G_FowShutdown(); re_done(&f);
}

/* Retail Crystal Ball (crys/AIta) reveals the selected point for ten seconds. */
TEST(retail_item_effect, crystal_ball_targets_a_point_and_reveals_authored_radius) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y2;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"Dur1\"\nC;Y1;X5;K\"Area1\"\nC;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"BuffID1\"\n"
        "C;Y2;X1;K\"AIta\"\nC;Y2;X2;K\"AIta\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X4;K\"10\"\nC;Y2;X5;K\"900\"\nC;Y2;X6;K\"3\"\nC;Y2;X7;K\"Bdet\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"perishable\"\n"
        "C;Y2;X1;K\"crys\"\nC;Y2;X2;K\"AIta\"\nC;Y2;X3;K\"false\"\nE\n";
    retailEffectFixture_t f;
    edict_t *player;
    vec2_t center = { 128, 128 }, nearby = { 768, 128 }, outside = { -900, 128 };
    cstring_t point_click[] = { "point", "128", "128" };
    re_init(&f, ability_slk, items);
    player = &g_edicts[0];
    player->client->ps.number = 0;
    game.clients[0].ps.rdflags &= ~RDF_NOFOG;
    f.hero->s.player = 0; f.hero->svflags |= SVF_MONSTER; f.hero->targtype = TARG_GROUND;
    f.hero->runtime.sight_radius.day = f.hero->runtime.sight_radius.night = 0;
    G_SelectEntity(player->client, f.hero);
    re_equip(&f, "crys", 0);
    f.enemy->s.origin2 = nearby;
    f.enemy->s.origin.x = nearby.x; f.enemy->s.origin.y = nearby.y;
    f.enemy->runtime.sight_radius.day = f.enemy->runtime.sight_radius.night = 0;
    f.enemy->s.renderfx |= RF_HIDDEN;
    T_ASSERT(unit_addtimedstatus(f.enemy, "Binv", 1, 20.0f));
    T_ASSERT(!S_UnitIsDetectedByPlayer(f.enemy, 0));
    G_FowInit(); G_FowConnectPlayer(0); G_FowUpdate();
    T_ASSERT(!G_FowPointIsVisible(0, &outside));
    abilityitem_t reveal = S_AbilityItem(FS_SLKKey("AIta"));
    T_NOT_NULL(reveal.ability);
    if (!reveal.ability) { G_FowShutdown(); re_done(&f); return; }
    T_EQ(reveal.ability->proc, CAbilityItemDetectAoe);
    G_UseItem(f.hero, 0);
    T_NOT_NULL(player->client->menu.on_location_selected);
    G_ClientCommand(player, 3, point_click);
    T_NULL(player->client->menu.on_location_selected);
    T_ASSERT(G_FowPointIsVisible(0, &center));
    T_ASSERT(G_FowPointIsVisible(0, &nearby));
    T_ASSERT(!G_FowPointIsVisible(0, &outside));
    T_ASSERT(S_UnitIsDetectedByPlayer(f.enemy, 0));
    /* Detection belongs to the revealed area, not the units present at cast. */
    f.enemy->s.origin2 = outside;
    T_ASSERT(!S_UnitIsDetectedByPlayer(f.enemy, 0));
    edict_t *entrant = alloc_test_unit(FS_SLKKey("hfoo"), outside.x, outside.y);
    entrant->s.player = 1;
    entrant->svflags |= SVF_MONSTER;
    entrant->s.renderfx |= RF_HIDDEN;
    T_ASSERT(unit_addtimedstatus(entrant, "Binv", 1, 20.0f));
    T_ASSERT(!S_UnitIsDetectedByPlayer(entrant, 0));
    entrant->s.origin2 = nearby;
    T_ASSERT(S_UnitIsDetectedByPlayer(entrant, 0));
    T_ASSERT(!S_UnitIsDetectedByPlayer(entrant, 2));
    f.enemy->s.origin2 = nearby;
    FILTER_EDICTS(thinker, thinker->inuse && thinker->owner == f.hero &&
                  thinker->class_id == FS_SLKKey("AIta") && G_GetChannel(thinker)) {
        T_FEQ(thinker->s.origin2.x, center.x, 0.001f);
        T_FEQ(thinker->s.origin2.y, center.y, 0.001f);
        T_EQ(thinker->spawn_time, level.time + 10000);
        level.time += 10000;
        G_RunEntity(thinker);
        G_RunEntity(f.enemy);
        G_FowUpdate();
        T_ASSERT(!S_UnitIsDetectedByPlayer(f.enemy, 0));
        T_ASSERT(!G_FowPointIsVisible(0, &center));
        G_FowShutdown(); re_done(&f); return;
    }
    T_ASSERT(false);
    G_FowShutdown(); re_done(&f);
}

TEST(retail_item_effect, diamond_of_summoning_targets_area_and_relocates_up_to_twelve_owned_units) {
    static UnitData_t const foot_data = { .moveTypeName = "foot" };
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y2;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"Area1\"\nC;Y1;X5;K\"DataA1\"\nC;Y1;X6;K\"Rng1\"\nC;Y1;X7;K\"targs1\"\n"
        "C;Y2;X1;K\"AUds\"\nC;Y2;X2;K\"AUds\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X4;K\"700\"\nC;Y2;X5;K\"12\"\nC;Y2;X6;K\"99999\"\n"
        "C;Y2;X7;K\"air,ground,vuln,invu,player\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X4\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y1;X3;K\"uses\"\nC;Y1;X4;K\"perishable\"\n"
        "C;Y2;X1;K\"dsum\"\nC;Y2;X2;K\"AUds\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"true\"\nE\n";
    retailEffectFixture_t f;
    edict_t *player, *item, *owned[13];
    vec2_t source = { 1024, 0 };
    cstring_t point_click[] = { "point", "1024", "0" };
    re_init(&f, ability_slk, items);
    player = &g_edicts[0];
    player->client->ps.number = 0;
    game.clients[0].ps.rdflags &= ~RDF_NOFOG;
    f.hero->s.player = 0; f.hero->svflags |= SVF_MONSTER; f.hero->targtype = TARG_GROUND;
    f.hero->collision = 32;
    f.hero->data.UnitData = &foot_data;
    G_SelectEntity(player->client, f.hero);
    item = re_equip(&f, "dsum", 0);
    G_GetItem(item)->charges = 1;
    FOR_LOOP(i, 13) {
        owned[i] = alloc_test_unit(FS_SLKKey("hfoo"), source.x, source.y);
        owned[i]->s.player = 0; owned[i]->svflags |= SVF_MONSTER;
        owned[i]->targtype = TARG_GROUND;
        owned[i]->collision = 32;
        owned[i]->data.UnitData = &foot_data;
        owned[i]->movetype = MOVETYPE_STEP;
        owned[i]->spawn_time = level.time;
        gi.LinkEntity(owned[i]);
    }
    f.enemy->s.origin2 = source;
    f.enemy->s.player = 1;
    f.enemy->collision = 32;
    f.enemy->data.UnitData = &foot_data;
    gi.LinkEntity(f.hero);
    gi.LinkEntity(f.enemy);
    G_FowInit(); G_FowConnectPlayer(0);
    G_UseItem(f.hero, 0);
    T_NOT_NULL(player->client->menu.on_location_selected);
    if (!player->client->menu.on_location_selected) { G_FowShutdown(); re_done(&f); return; }
    G_ClientCommand(player, 3, point_click);
    T_NULL(player->client->menu.on_location_selected);
    T_EQ(G_ItemCharges(item), 0);
    uint32_t moved = 0;
    FOR_LOOP(i, 13) if (Vector2_distance(&owned[i]->s.origin2, &source) > 500.0f) moved++;
    T_EQ(moved, 12);
    T_FEQ(Vector2_distance(&owned[12]->s.origin2, &source), 0.0f, 0.001f);
    T_FEQ(f.enemy->s.origin2.x, source.x, 0.001f);
    T_FEQ(f.enemy->s.origin2.y, source.y, 0.001f);
    for (uint32_t i = 0; i < 12; i++) for (uint32_t j = i + 1; j < 12; j++)
        T_ASSERT(Vector2_distance(&owned[i]->s.origin2, &owned[j]->s.origin2) > 0.01f);
    G_FowShutdown(); re_done(&f);
}

TEST(retail_item_effect, spider_silk_targets_and_ensnares_an_enemy_flyer) {
    static UnitData_t const flyer_data = { .moveTypeName = "fly", .moveHeight = 180.0f };
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y2;X10\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"Dur1\"\nC;Y1;X5;K\"HeroDur1\"\nC;Y1;X6;K\"Rng1\"\nC;Y1;X7;K\"BuffID1\"\n"
        "C;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataB1\"\nC;Y1;X10;K\"DataC1\"\n"
        "C;Y2;X1;K\"AIwb\"\nC;Y2;X2;K\"AIwb\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X4;K\"20\"\nC;Y2;X5;K\"7\"\nC;Y2;X6;K\"400\"\nC;Y2;X7;K\"Bwea,Bweb\"\n"
        "C;Y2;X8;K\"0.6\"\nC;Y2;X9;K\"200\"\nC;Y2;X10;K\"128\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X4\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"uses\"\nC;Y1;X4;K\"perishable\"\n"
        "C;Y2;X1;K\"silk\"\nC;Y2;X2;K\"AIwb\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"true\"\nE\n";
    retailEffectFixture_t f;
    edict_t *player, *item;
    char number[16];
    cstring_t select[] = { "select", number };
    re_init(&f, ability_slk, items);
    player = &g_edicts[0];
    player->client->ps.number = 0;
    f.hero->s.player = 0;
    f.enemy->s.player = 1;
    f.enemy->targtype = TARG_AIR;
    f.enemy->aiflags |= AI_FLYING;
    f.enemy->unitinfo.FlyHeight = 180.0f;
    f.enemy->data.UnitData = &flyer_data;
    item = re_equip(&f, "silk", 0);
    G_GetItem(item)->charges = 1;
    G_SelectEntity(player->client, f.hero);
    abilityitem_t web = S_AbilityItem(FS_SLKKey("AIwb"));
    T_NOT_NULL(web.ability);
    if (!web.ability) { re_done(&f); return; }
    T_EQ(web.ability->proc, CAbilityWeb);
    G_UseItem(f.hero, 0);
    T_NOT_NULL(player->client->menu.on_entity_selected);
    snprintf(number, sizeof(number), "%u", f.enemy->s.number);
    G_ClientCommand(player, 2, select);
    T_NULL(player->client->menu.on_entity_selected);
    T_ASSERT(S_UnitIsEnsnared(f.enemy));
    T_EQ(G_UnitStatusLevel(f.enemy, FS_SLKKey("Bwea")), 1);
    T_ASSERT(!(f.enemy->aiflags & AI_FLYING));
    T_EQ(f.enemy->targtype, TARG_GROUND);
    level.time += 1000;
    S_RunAbilityUpdates(f.enemy);
    T_FEQ(f.enemy->unitinfo.FlyHeight, 0.0f, 0.001f);
    T_EQ(G_ItemCharges(item), 0);
    re_done(&f);
}

/* Wand of Shadowsight must enter unit targeting from the inventory item path,
 * then grant its caster temporary vision of the chosen target. */
TEST(retail_item_effect, wand_of_shadowsight_targets_unit_from_inventory) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y2;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Dur1\"\n"
        "C;Y1;X4;K\"HeroDur1\"\nC;Y1;X5;K\"DataA1\"\n"
        "C;Y1;X6;K\"BuffID1\"\nC;Y1;X7;K\"levels\"\n"
        "C;Y2;X1;K\"Ashs\"\nC;Y2;X2;K\"Ashs\"\n"
        "C;Y2;X3;K\"5\"\nC;Y2;X4;K\"5\"\n"
        "C;Y2;X5;K\"0\"\nC;Y2;X6;K\"Bshs\"\nC;Y2;X7;K\"1\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"perishable\"\n"
        "C;Y2;X1;K\"wshs\"\nC;Y2;X2;K\"Ashs\"\nC;Y2;X3;K\"true\"\nE\n";
    retailEffectFixture_t f;
    edict_t *player, *item;
    char number[16];
    cstring_t select[] = { "select", number };
    re_init(&f, ability_slk, items);
    player = &g_edicts[0];
    player->client->ps.number = 0;
    game.clients[0].ps.rdflags &= ~RDF_NOFOG;
    f.hero->s.player = 0;
    f.hero->runtime.sight_radius.day = f.hero->runtime.sight_radius.night = 600.0f;
    f.enemy->s.player = 1;
    f.enemy->s.origin2 = (vec2_t){ 512, 0 };
    f.enemy->s.origin.x = 512;
    f.enemy->runtime.sight_radius.day = f.enemy->runtime.sight_radius.night = 0;
    f.enemy->unit_state->armor_value = 8.0f;
    G_SelectEntity(player->client, f.hero);
    item = re_equip(&f, "wshs", 0);
    G_GetItem(item)->charges = 3;
    T_NOT_NULL(G_ItemAbilityList(item));
    T_NOT_NULL(FindAbilityForCommand("Ashs"));
    T_ASSERT(S_AbilityHasCommand(FindAbilityForCommand("Ashs")));
    G_FowInit(); G_FowConnectPlayer(0); G_FowConnectPlayer(2); G_FowUpdate();
    T_ASSERT(G_FowPlayerCanSeeEntity(0, f.enemy));

    G_UseItem(f.hero, 0);
    T_NOT_NULL(player->client->menu.on_entity_selected);
    if (!player->client->menu.on_entity_selected) { G_FowShutdown(); re_done(&f); return; }
    T_EQ(G_ItemCharges(item), 3);
    snprintf(number, sizeof(number), "%u", f.enemy->s.number);
    G_ClientCommand(player, 2, select);
    T_NULL(player->client->menu.on_entity_selected);
    T_EQ(G_ItemCharges(item), 2);
    f.hero->runtime.sight_radius.day = f.hero->runtime.sight_radius.night = 0;
    f.enemy->s.origin2 = (vec2_t){ 1024, 0 };
    f.enemy->s.origin.x = 1024;
    G_FowUpdate();
    T_ASSERT(S_UnitHasStatus(f.enemy, FS_SLKKey("Bshs")));
    T_EQ(unit_findstatus(f.enemy, FS_SLKKey("Bshs"))->data, 1);
    T_FEQ(G_UnitArmorValue(f.enemy), 8.0f, 0.001f);
    T_ASSERT(G_FowPlayerCanSeeEntity(0, f.enemy));
    T_ASSERT(!G_FowPlayerCanSeeEntity(2, f.enemy));

    level.time += 5000;
    G_RunEntity(f.enemy);
    G_FowUpdate();
    T_ASSERT(!S_UnitHasStatus(f.enemy, FS_SLKKey("Bshs")));
    T_ASSERT(!G_FowPlayerCanSeeEntity(0, f.enemy));
    G_FowShutdown();
    re_done(&f);
}

TEST(retail_item_effect, talisman_of_evasion_causes_attacks_to_miss_using_item_data) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y2;X3\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\n"
        "C;Y2;X1;K\"AIev\"\nC;Y2;X2;K\"AEev\"\nC;Y2;X3;K\"1\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"evtl\"\nC;Y2;X2;K\"AIev\"\nE\n";
    retailEffectFixture_t f;
    re_init(&f, ability_slk, items);
    f.enemy->unit_state->attack1.type = ATK_NORMAL;
    f.enemy->unit_state->attack1.targetsAllowed = TARG_GROUND;
    float const initial_health = f.hero->health.value;
    S_ResolveAttackHit(f.enemy, f.hero, 10);
    T_FEQ(f.hero->health.value, initial_health - 10.0f, 0.001f);
    re_equip(&f, "evtl", 0);
    f.hero->health.value = initial_health;
    S_ResolveAttackHit(f.enemy, f.hero, 10);
    T_FEQ(f.hero->health.value, initial_health, 0.001f);
    re_done(&f);
}



TEST(retail_item_effect, pnvu_click_has_timed_invulnerability_and_cooldown) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y4;X11\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs\"\n"
        "C;Y1;X5;K\"Dur1\"\nC;Y1;X6;K\"HeroDur1\"\n"
        "C;Y1;X7;K\"Cool1\"\nC;Y1;X8;K\"BuffID1\"\n"
        "C;Y1;X9;K\"DataA1\"\nC;Y1;X10;K\"DataC1\"\nC;Y1;X11;K\"DataD1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\n"
        "C;Y2;X3;K1\nC;Y2;X9;K6\nC;Y2;X10;K1\nC;Y2;X11;K1\n"
        "C;Y3;X1;K\"AIvu\"\nC;Y3;X2;K\"AAsm\"\n"
        "C;Y3;X3;K1\nC;Y3;X4;K\"vuln,invu\"\n"
        "C;Y3;X5;K2\nC;Y3;X6;K2\nC;Y3;X7;K8\nC;Y3;X8;K\"Bvul\"\n"
        "C;Y4;X1;K\"A001\"\nC;Y4;X2;K\"A001\"\n"
        "C;Y4;X3;K1\nC;Y4;X4;K\"ground,enemy,vuln\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X6\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y1;X3;K\"uses\"\nC;Y1;X4;K\"usable\"\n"
        "C;Y1;X5;K\"perishable\"\nC;Y1;X6;K\"cooldownID\"\n"
        "C;Y2;X1;K\"pnvu\"\nC;Y2;X2;K\"AIvu\"\n"
        "C;Y2;X3;K2\nC;Y2;X4;K1\nC;Y2;X5;K0\nC;Y2;X6;K\"AIvu\"\nE\n";
    retailEffectFixture_t f;
    edict_t *player, *potion;
    re_init(&f, ability_slk, items);
    player = G_GetPlayerEntityByNumber(0);
    T_NOT_NULL(player);
    if (!player || !player->client) { re_done(&f); return; }
    G_SelectEntity(player->client, f.hero);
    potion = re_equip(&f, "pnvu", 0);
    G_GetItem(potion)->charges = 2;
    T_ASSERT(!S_UnitInvulnerable(f.hero));
    G_UseItem(f.hero, 0);
    T_ASSERT(S_UnitHasStatus(f.hero, FS_SLKKey("Bvul")));
    T_ASSERT(S_UnitInvulnerable(f.hero));
    T_EQ(G_GetItem(potion)->charges, 1);
    T_ASSERT(!S_SpellCooldownReady(f.hero, G_ItemCooldownCode(potion, FS_SLKKey("AIvu"))));
    T_ASSERT(!S_SpellAllowsTarget(FS_SLKKey("A001"), f.enemy, f.hero));
    T_ASSERT(!S_SpellDamage(f.hero, f.enemy, 17));
    G_UseItem(f.hero, 0);
    T_EQ(G_GetItem(potion)->charges, 1); /* no consumption on cooldown */
    G_SetUnitFlag(f.hero, UNIT_FLAG_INVULNERABLE, true);
    re_run_frame_at(f.hero, level.time + 2001);
    T_ASSERT(!S_UnitHasStatus(f.hero, FS_SLKKey("Bvul")));
    T_ASSERT(S_UnitInvulnerable(f.hero)); /* independent owner survives */
    G_SetUnitFlag(f.hero, UNIT_FLAG_INVULNERABLE, false);
    T_ASSERT(!S_UnitInvulnerable(f.hero));
    T_ASSERT(S_SpellAllowsTarget(FS_SLKKey("A001"), f.enemy, f.hero));
    re_done(&f);
}

/* Nonstock fire damage and radius catch accidental inheritance of ANpi's
 * 220 radius or organic-only targeting. Dropping the source must stop pulses. */

TEST(retail_item_effect, clfm_item_immolation_pulses_and_stops_on_drop) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y3;X8\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs\"\n"
        "C;Y1;X5;K\"Area1\"\nC;Y1;X6;K\"DataA1\"\n"
        "C;Y1;X7;K\"BuffID1\"\nC;Y1;X8;K\"DataC1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\n"
        "C;Y2;X3;K1\nC;Y2;X6;K6\nC;Y2;X8;K1\n"
        "C;Y3;X1;K\"AIcf\"\nC;Y3;X2;K\"ANpi\"\n"
        "C;Y3;X3;K1\nC;Y3;X4;K\"ground,enemy,neutral\"\n"
        "C;Y3;X5;K96\nC;Y3;X6;K13\nC;Y3;X7;K\"BIcf\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"clfm\"\nC;Y2;X2;K\"AIcf\"\nE\n";
    retailEffectFixture_t f;
    edict_t *mechanical;
    re_init(&f, ability_slk, items);
    mechanical = alloc_test_unit(FS_SLKKey("hfoo"), 72, 0);
    mechanical->s.player = 1;
    mechanical->svflags |= SVF_MONSTER;
    mechanical->spawn_time = level.time;
    mechanical->targtype = TARG_MECHANICAL;
    mechanical->health.value = mechanical->health.max_value = 500;
    { edict_t *item = re_equip(&f, "clfm", 0); G_GetItem(item)->droppable_set = true; G_GetItem(item)->droppable = true; }
    T_ASSERT(S_UnitHasStatus(f.hero, FS_SLKKey("BIcf")));
    level.time += 1000; S_RunAbilityUpdates(f.hero);
    T_FEQ(f.enemy->health.value, 487.0f, 0.001f);
    T_FEQ(mechanical->health.value, 487.0f, 0.001f);
    T_ASSERT(G_DropItem(f.hero, 0));
    T_ASSERT(!S_UnitHasStatus(f.hero, FS_SLKKey("BIcf")));
    level.time += 1000; S_RunAbilityUpdates(f.hero);
    T_FEQ(f.enemy->health.value, 487.0f, 0.001f);
    T_FEQ(mechanical->health.value, 487.0f, 0.001f);
    re_done(&f);
}

/* AIad is an item alias whose code='aura'; the generic AHad-family parent
 * cannot be used to determine either ownership or the armor bonus. */

TEST(retail_item_effect, lion_horn_provides_data_driven_devotion_aura) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y3;X8\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs\"\n"
        "C;Y1;X5;K\"Area1\"\nC;Y1;X6;K\"DataA1\"\n"
        "C;Y1;X7;K\"BuffID1\"\nC;Y1;X8;K\"DataC1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\n"
        "C;Y2;X3;K1\nC;Y2;X6;K6\nC;Y2;X8;K1\n"
        "C;Y3;X1;K\"AIad\"\nC;Y3;X2;K\"aura\"\n"
        "C;Y3;X3;K1\nC;Y3;X4;K\"air,ground,friend,self,vuln,invu\"\n"
        "C;Y3;X5;K900\nC;Y3;X6;K2.25\nC;Y3;X7;K\"BHad\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"lhst\"\nC;Y2;X2;K\"AIad\"\nE\n";
    retailEffectFixture_t f;
    edict_t *ally;
    re_init(&f, ability_slk, items);
    ally = alloc_test_unit(FS_SLKKey("hfoo"), 100, 0);
    ally->s.player = f.hero->s.player;
    ally->svflags |= SVF_MONSTER;
    ally->targtype = TARG_GROUND;
    ally->spawn_time = level.time;
    T_FEQ(S_DevotionArmorBonus(ally), 0.0f, 0.001f);
    { edict_t *item = re_equip(&f, "lhst", 0); G_GetItem(item)->droppable_set = true; G_GetItem(item)->droppable = true; }
    auras_begin();
    T_FEQ(S_DevotionArmorBonus(ally), 2.25f, 0.001f);
    T_ASSERT(G_DropItem(f.hero, 0));
    /* 1.29.2 keeps a removed aura until 4 s after it last helped (#1695, item-aura-linger.j). */
    T_FEQ(S_DevotionArmorBonus(ally), 2.25f, 0.001f);
    level.time += AURA_UPDATE_MS;
    T_FEQ(S_DevotionArmorBonus(ally), 2.25f, 0.001f);
    level.time += AURA_UPDATE_MS;
    T_FEQ(S_DevotionArmorBonus(ally), 0.0f, 0.001f);
    re_done(&f);
}

/* Chain dispel is unit-targeted and reads DataC, not the Priest's Area
 * dispel count. A nonstock 2-unit chain must not touch the third status. */

TEST(retail_item_effect, wneu_chain_dispel_is_bounded_by_authored_target_count) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y3;X8\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs\"\n"
        "C;Y1;X5;K\"Area1\"\nC;Y1;X6;K\"DataC1\"\n"
        "C;Y1;X7;K\"DataA1\"\nC;Y1;X8;K\"DataB1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K1\nC;Y2;X6;K1\nC;Y2;X7;K6\n"
        "C;Y3;X1;K\"AIdc\"\nC;Y3;X2;K\"AIdc\"\nC;Y3;X3;K1\n"
        "C;Y3;X4;K\"air,ground,enemy,vuln\"\n"
        "C;Y3;X5;K150\nC;Y3;X6;K2\nC;Y3;X7;K0\nC;Y3;X8;K0\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"wneu\"\nC;Y2;X2;K\"AIdc\"\nE\n";
    retailEffectFixture_t f;
    edict_t *second, *third;
    abilityitem_t spell;
    spellTarget_t target;
    abilityCall_t call;
    edict_t *item;
    re_init(&f, ability_slk, items);
    f.hero_abilities.abilList = "AInv,AIdc";
    second = alloc_test_unit(FS_SLKKey("hfoo"), 128, 0);
    third = alloc_test_unit(FS_SLKKey("hfoo"), 192, 0);
    second->s.player = third->s.player = 1;
    second->svflags |= SVF_MONSTER;
    third->svflags |= SVF_MONSTER;
    second->targtype = third->targtype = TARG_GROUND;
    second->spawn_time = third->spawn_time = level.time;
    T_ASSERT(unit_addtimedstatus(f.enemy, "B000", 1, 30));
    T_ASSERT(unit_addtimedstatus(second, "B001", 1, 30));
    T_ASSERT(unit_addtimedstatus(third, "B002", 1, 30));
    /* An enemy loses what does it good. No row tells these buffs' side, so their producer does. */
    unit_findstatus(f.enemy, FS_SLKKey("B000"))->buff_flags |= WC3_STATUS_BUFF_POSITIVE;
    unit_findstatus(second, FS_SLKKey("B001"))->buff_flags |= WC3_STATUS_BUFF_POSITIVE;
    unit_findstatus(third, FS_SLKKey("B002"))->buff_flags |= WC3_STATUS_BUFF_POSITIVE;
    item = re_equip(&f, "wneu", 0);
    G_GetItem(item)->droppable_set = true; G_GetItem(item)->droppable = true;
    spell = S_AbilityItem(FS_SLKKey("AIdc"));
    T_FEQ(S_SpellData(FS_SLKKey("AIdc"), 1, 3), 2.0f, 0.001f);
    T_FEQ(S_SpellNumber(FS_SLKKey("AIdc"), ABILITY_NUMBER_AREA, 1), 150.0f, 0.001f);
    target = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = f.enemy);
    call = MAKE(abilityCall_t, .item = &spell, .target = &target);
    T_ASSERT(S_AbilityMessage(f.hero, A_VALIDATE, &call));
    T_ASSERT(S_SpellIsEnemy(f.hero, second));
    T_ASSERT(S_SpellAllowsAreaTarget(FS_SLKKey("AIdc"), f.hero, second));
    T_ASSERT(S_AbilityMessage(f.hero, A_EXECUTE, &call));
    T_ASSERT(!S_UnitHasStatus(f.enemy, FS_SLKKey("B000")));
    T_ASSERT(!S_UnitHasStatus(second, FS_SLKKey("B001")));
    T_ASSERT(S_UnitHasStatus(third, FS_SLKKey("B002")));
    T_ASSERT(G_DropItem(f.hero, 0));
    re_done(&f);
}


/* All four shdt abilities are inherited from ItemData, not a special-case
 * inventory item type. The stock values are data assertions; the nonstock
 * fire value proves the shared AIcf handler also owns shield flames. */

TEST(retail_item_effect, shield_of_deathlord_has_four_reversible_item_effects) {
    char const *ability_slk =
        "ID;PWXL;N;EBB;Y6;X9\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\n"
        "C;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\n"
        "C;Y1;X5;K\"Area1\"\nC;Y1;X6;K\"targs\"\n"
        "C;Y1;X7;K\"BuffID1\"\nC;Y1;X8;K\"DataC1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\n"
        "C;Y2;X3;K1\nC;Y2;X4;K6\nC;Y2;X8;K1\n"
        "C;Y3;X1;K\"AIlf\"\nC;Y3;X2;K\"AIml\"\nC;Y3;X3;K1\nC;Y3;X4;K150\n"
        "C;Y4;X1;K\"AImz\"\nC;Y4;X2;K\"AImm\"\nC;Y4;X3;K1\nC;Y4;X4;K100\n"
        "C;Y5;X1;K\"AId0\"\nC;Y5;X2;K\"AIde\"\nC;Y5;X3;K1\nC;Y5;X4;K10\n"
        "C;Y6;X1;K\"AIcf\"\nC;Y6;X2;K\"ANpi\"\nC;Y6;X3;K1\n"
        "C;Y6;X4;K7\nC;Y6;X5;K160\n"
        "C;Y6;X6;K\"ground,enemy,neutral\"\nC;Y6;X7;K\"BIcf\"\nE\n";
    char const *items =
        "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\n"
        "C;Y2;X1;K\"shdt\"\nC;Y2;X2;K\"AIlf,AImz,AId0,AIcf\"\nE\n";
    retailEffectFixture_t f;
    float defense;
    re_init(&f, ability_slk, items);
    defense = G_UnitArmorValue(f.hero);
    { edict_t *item = re_equip(&f, "shdt", 0); G_GetItem(item)->droppable_set = true; G_GetItem(item)->droppable = true; }
    T_FEQ(f.hero->health.max_value, 650.0f, 0.001f);
    T_FEQ(f.hero->mana.max_value, 600.0f, 0.001f);
    T_FEQ(G_UnitArmorValue(f.hero), defense + 10.0f, 0.001f);
    T_ASSERT(S_UnitHasStatus(f.hero, FS_SLKKey("BIcf")));
    level.time += 1000;
    S_RunAbilityUpdates(f.hero);
    T_FEQ(f.enemy->health.value, 493.0f, 0.001f);
    T_ASSERT(G_DropItem(f.hero, 0));
    T_FEQ(f.hero->health.max_value, 500.0f, 0.001f);
    T_FEQ(f.hero->mana.max_value, 500.0f, 0.001f);
    T_FEQ(G_UnitArmorValue(f.hero), defense, 0.001f);
    T_ASSERT(!S_UnitHasStatus(f.hero, FS_SLKKey("BIcf")));
    re_done(&f);
}

/* Stock-shaped rows from ability_audit -raw (ROC and TFT agree): AIsx/AIs2 share code AIas (DataA 0.15/0.2),
 * AIms DataA 60, AIva DataA 0.5 with targs air,ground,enemy, AIaa DataA 3, AIrm DataA 0.5 and its lesser alias AIrn
 * 0.25. A0hs/A0bt/A0ms/A0dm/A0sb are map aliases with non-stock DataA, the way X Hero Siege and Burbenog TD author
 * their shop items. */
static char const *const re_bonus_abilities =
    "ID;PWXL;N;EBB;Y14;X8\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"levels\"\n"
    "C;Y1;X6;K\"DataC1\"\nC;Y1;X7;K\"DataD1\"\nC;Y1;X8;K\"DataE1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K\"6\"\nC;Y2;X5;K1\nC;Y2;X6;K1\nC;Y2;X7;K1\nC;Y2;X8;K1\n"
    "C;Y3;X1;K\"AIsx\"\nC;Y3;X2;K\"AIas\"\nC;Y3;X3;K\"0.15\"\nC;Y3;X4;K\"_\"\nC;Y3;X5;K1\n"
    "C;Y4;X1;K\"AIs2\"\nC;Y4;X2;K\"AIas\"\nC;Y4;X3;K\"0.2\"\nC;Y4;X4;K\"_\"\nC;Y4;X5;K1\n"
    "C;Y5;X1;K\"A0hs\"\nC;Y5;X2;K\"AIas\"\nC;Y5;X3;K\"0.35\"\nC;Y5;X5;K1\n"
    "C;Y6;X1;K\"AIms\"\nC;Y6;X2;K\"AIms\"\nC;Y6;X3;K\"60\"\nC;Y6;X4;K\"_\"\nC;Y6;X5;K1\n"
    "C;Y7;X1;K\"A0bt\"\nC;Y7;X2;K\"AIms\"\nC;Y7;X3;K\"110\"\nC;Y7;X5;K1\n"
    "C;Y8;X1;K\"AIva\"\nC;Y8;X2;K\"AIva\"\nC;Y8;X3;K\"0.5\"\nC;Y8;X4;K\"air,ground,enemy\"\nC;Y8;X5;K1\n"
    "C;Y9;X1;K\"A0ms\"\nC;Y9;X2;K\"AIva\"\nC;Y9;X3;K\"0.25\"\nC;Y9;X4;K\"air,ground,enemy\"\nC;Y9;X5;K1\n"
    "C;Y10;X1;K\"AIaa\"\nC;Y10;X2;K\"AIaa\"\nC;Y10;X3;K\"3\"\nC;Y10;X4;K\"_\"\nC;Y10;X5;K1\n"
    "C;Y11;X1;K\"A0dm\"\nC;Y11;X2;K\"AIaa\"\nC;Y11;X3;K\"7\"\nC;Y11;X5;K1\n"
    "C;Y12;X1;K\"AIrm\"\nC;Y12;X2;K\"AIrm\"\nC;Y12;X3;K\"0.5\"\nC;Y12;X4;K\"_\"\nC;Y12;X5;K1\n"
    "C;Y13;X1;K\"AIrn\"\nC;Y13;X2;K\"AIrm\"\nC;Y13;X3;K\"0.25\"\nC;Y13;X4;K\"_\"\nC;Y13;X5;K1\n"
    "C;Y14;X1;K\"A0sb\"\nC;Y14;X2;K\"AIrm\"\nC;Y14;X3;K\"0.75\"\nC;Y14;X5;K1\nE\n";
static char const *const re_bonus_items =
    "ID;PWXL;N;EBB;Y12;X5\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"powerup\"\nC;Y1;X4;K\"usable\"\nC;Y1;X5;K\"droppable\"\n"
    "C;Y2;X1;K\"gcel\"\nC;Y2;X2;K\"AIsx\"\nC;Y2;X5;K1\n"
    "C;Y3;X1;K\"I0hs\"\nC;Y3;X2;K\"A0hs\"\nC;Y3;X5;K1\n"
    "C;Y4;X1;K\"bspd\"\nC;Y4;X2;K\"AIms\"\nC;Y4;X5;K1\n"
    "C;Y5;X1;K\"I0bt\"\nC;Y5;X2;K\"A0bt\"\nC;Y5;X5;K1\n"
    "C;Y6;X1;K\"modt\"\nC;Y6;X2;K\"AIva\"\nC;Y6;X5;K1\n"
    "C;Y7;X1;K\"I0ms\"\nC;Y7;X2;K\"A0ms\"\nC;Y7;X5;K1\n"
    "C;Y8;X1;K\"I0dm\"\nC;Y8;X2;K\"A0dm\"\nC;Y8;X3;K1\nC;Y8;X4;K1\n"
    "C;Y9;X1;K\"I0gs\"\nC;Y9;X2;K\"AIs2\"\nC;Y9;X5;K1\n"
    "C;Y10;X1;K\"I0aa\"\nC;Y10;X2;K\"AIaa\"\nC;Y10;X3;K1\nC;Y10;X4;K1\n"
    "C;Y11;X1;K\"rwiz\"\nC;Y11;X2;K\"AIrm\"\nC;Y11;X5;K1\n"
    "C;Y12;X1;K\"I0sb\"\nC;Y12;X2;K\"A0sb\"\nC;Y12;X5;K1\nE\n";

void attack_melee_cooldown(edict_t *ent);

/* The weapon cooldown a swing commits, in seconds: the observable Gloves of Haste shorten. */
static float re_swing_cooldown(edict_t *hero) {
    hero->unit_state->attack_cooldown_end_time = 0;
    hero->currentmove = NULL;
    attack_melee_cooldown(hero);
    return (hero->unit_state->attack_cooldown_end_time - G_Time()) / 1000.0f;
}

TEST(retail_item_effect, gloves_of_haste_attack_speed_adds_up_and_leaves_with_the_item) {
    retailEffectFixture_t f;
    re_init(&f, re_bonus_abilities, re_bonus_items);
    f.hero->unit_state->hero.agi = 0;
    f.hero->unit_state->attack1.cooldown = 2.0f;
    f.hero->unit_state->attack1.damagePoint = 0.5f;
    T_FEQ(re_swing_cooldown(f.hero), 1.5f, 0.002f);
    re_equip(&f, "gcel", 0);
    T_FEQ(unit_status_modifier_total(f.hero, WC3_STATUS_MOD_ATTACK_SPEED_PERCENT), 0.15f, 0.001f);
    T_FEQ(re_swing_cooldown(f.hero), 1.5f / 1.15f, 0.002f);
    re_equip(&f, "gcel", 1);
    re_equip(&f, "I0hs", 2);
    re_equip(&f, "I0gs", 3);
    T_FEQ(unit_status_modifier_total(f.hero, WC3_STATUS_MOD_ATTACK_SPEED_PERCENT), 0.85f, 0.001f);
    T_FEQ(re_swing_cooldown(f.hero), 1.5f / 1.85f, 0.002f);
    T_ASSERT(G_DropItem(f.hero, 0));
    T_ASSERT(G_DropItem(f.hero, 2));
    T_FEQ(unit_status_modifier_total(f.hero, WC3_STATUS_MOD_ATTACK_SPEED_PERCENT), 0.35f, 0.001f);
    T_ASSERT(G_DropItem(f.hero, 1));
    T_ASSERT(G_DropItem(f.hero, 3));
    T_EQ(f.hero->unit_state->passive_count, 0u);
    T_FEQ(re_swing_cooldown(f.hero), 1.5f, 0.002f);
    re_done(&f);
}

TEST(retail_item_effect, boots_of_speed_take_the_strongest_copy_and_add_to_base_speed) {
    retailEffectFixture_t f;
    float base;
    re_init(&f, re_bonus_abilities, re_bonus_items);
    f.hero->unitinfo.MoveSpeed = 270.0f;
    base = unit_movedistance(f.hero);
    re_equip(&f, "bspd", 0);
    T_FEQ(unit_movedistance(f.hero), base * 330.0f / 270.0f, 0.01f);
    re_equip(&f, "bspd", 1);
    T_FEQ(unit_movedistance(f.hero), base * 330.0f / 270.0f, 0.01f);
    re_equip(&f, "I0bt", 2);
    T_FEQ(unit_movedistance(f.hero), base * 380.0f / 270.0f, 0.01f);
    T_ASSERT(G_DropItem(f.hero, 2));
    T_ASSERT(G_DropItem(f.hero, 0));
    T_FEQ(unit_movedistance(f.hero), base * 330.0f / 270.0f, 0.01f);
    T_ASSERT(G_DropItem(f.hero, 1));
    T_FEQ(unit_movedistance(f.hero), base, 0.01f);
    re_done(&f);
}

TEST(retail_item_effect, mask_of_death_heals_by_damage_dealt_to_units_not_buildings) {
    retailEffectFixture_t f;
    re_init(&f, re_bonus_abilities, re_bonus_items);
    f.hero->unit_state->attack1.range = 600.0f; /* ranged: Vampiric Aura would not apply, the item does */
    f.hero->health.value = 100.0f;
    re_equip(&f, "I0ms", 0);
    S_ResolveAttackHit(f.hero, f.enemy, 40);
    T_FEQ(f.hero->health.value, 100.0f + (500.0f - f.enemy->health.value) * 0.25f, 0.01f);
    re_equip(&f, "modt", 1);
    f.hero->health.value = 100.0f; f.enemy->health.value = 500.0f;
    S_ResolveAttackHit(f.hero, f.enemy, 40);
    T_ASSERT(f.enemy->health.value < 500.0f);
    T_FEQ(f.hero->health.value, 100.0f + (500.0f - f.enemy->health.value) * 0.5f, 0.01f);
    f.enemy->targtype = TARG_STRUCTURE;
    f.hero->health.value = 100.0f; f.enemy->health.value = 500.0f;
    S_ResolveAttackHit(f.hero, f.enemy, 40);
    T_FEQ(f.hero->health.value, 100.0f, 0.01f);
    f.enemy->targtype = TARG_GROUND;
    T_ASSERT(G_DropItem(f.hero, 0));
    T_ASSERT(G_DropItem(f.hero, 1));
    f.hero->health.value = 100.0f; f.enemy->health.value = 500.0f;
    S_ResolveAttackHit(f.hero, f.enemy, 40);
    T_FEQ(f.hero->health.value, 100.0f, 0.01f);
    re_done(&f);
}

TEST(retail_item_effect, permanent_damage_gain_is_consumed_and_adds_authored_base_damage) {
    retailEffectFixture_t f;
    uint32_t base;
    re_init(&f, re_bonus_abilities, re_bonus_items);
    f.hero->unit_state->attack1.numberOfDice = 1;
    f.hero->unit_state->attack1.damageBase = 20;
    base = f.hero->unit_state->attack1.damageBase;
    T_ASSERT(S_ItemTypePowerup(f.hero, FS_SLKKey("I0aa"), G_ItemData(FS_SLKKey("I0aa"))).ability);
    T_ASSERT(S_ItemTypePowerup(f.hero, FS_SLKKey("I0aa"), G_ItemData(FS_SLKKey("I0aa"))).ability->proc ==
             CAbilityAttackMod);
    { abilityitem_t use = S_AbilityItem(FS_SLKKey("A0dm"));
      T_ASSERT(use.ability && use.ability->proc == CAbilityAttackMod);
      T_ASSERT(use.ability->proc(f.hero, A_ITEM_USE, &(abilityCall_t){ .item = &use })); }
    T_EQ(f.hero->unit_state->attack1.damageBase, base + 7u);
    { abilityitem_t use = S_AbilityItem(FS_SLKKey("AIaa"));
      T_ASSERT(use.ability->proc(f.hero, A_ITEM_USE, &(abilityCall_t){ .item = &use })); }
    T_EQ(f.hero->unit_state->attack1.damageBase, base + 10u);
    re_done(&f);
}

TEST(retail_item_effect, held_speed_bonuses_survive_death_and_follow_unit_add_ability) {
    retailEffectFixture_t f;
    abilityitem_t boots;
    re_init(&f, re_bonus_abilities, re_bonus_items);
    re_equip(&f, "gcel", 0);
    re_equip(&f, "I0bt", 1);
    T_ASSERT(G_UnitIsHero(f.hero));
    f.hero->die = unit_die; /* the allocator skips SP_SpawnUnit, which installs it */
    T_Damage(f.hero, f.enemy, 100000);
    T_ASSERT(M_IsDead(f.hero));
    T_ASSERT(G_ReviveHero(f.hero, 0.0f, 0.0f));
    T_ASSERT(G_InventoryItem(f.hero, 0) && G_InventoryItem(f.hero, 1));
    T_FEQ(unit_status_modifier_total(f.hero, WC3_STATUS_MOD_ATTACK_SPEED_PERCENT), 0.15f, 0.001f);
    T_FEQ(unit_status_modifier_total(f.hero, WC3_STATUS_MOD_MOVE_SPEED_FLAT), 110.0f, 0.001f);
    boots = S_AbilityItem(FS_SLKKey("AIms"));
    T_ASSERT(boots.ability && boots.ability->proc == CAbilityMoveSpeedBonus);
    T_ASSERT(boots.ability->proc(f.enemy, A_ENABLE, &(abilityCall_t){ .item = &boots }));
    T_FEQ(unit_status_modifier_total(f.enemy, WC3_STATUS_MOD_MOVE_SPEED_FLAT), 60.0f, 0.001f);
    T_ASSERT(boots.ability->proc(f.enemy, A_DISABLE, &(abilityCall_t){ .item = &boots }));
    T_FEQ(unit_status_modifier_total(f.enemy, WC3_STATUS_MOD_MOVE_SPEED_FLAT), 0.0f, 0.001f);
    T_ASSERT(!boots.ability->proc(f.enemy, A_DISABLE, &(abilityCall_t){ .item = &boots }));
    re_done(&f);
}

/* Stock-shaped rows from ability_audit -raw (ROC and TFT agree): AIsi DataA 500 targs _; AIrc DataA 7 (delay after
 * death), DataB 500 (restored life), DataC -1 (restored mana, -1 keeps the current mana); ankh uses 1, perishable,
 * cooldownID AIrc. A01W and A06W are BattleShips Allstars 2.90F's aliases: its spyglass sees 1000 farther and its
 * ankh comes back with no mana (irc3 0); the delay and life here are non-stock so a hardcoded value cannot pass. */
static char const *const re_sight_ankh_abilities =
    "ID;PWXL;N;EBB;Y6;X9\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"levels\"\n"
    "C;Y1;X6;K\"DataC1\"\nC;Y1;X7;K\"DataD1\"\nC;Y1;X8;K\"DataE1\"\nC;Y1;X9;K\"DataB1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K\"6\"\nC;Y2;X5;K1\nC;Y2;X6;K1\nC;Y2;X7;K1\nC;Y2;X8;K1\n"
    "C;Y3;X1;K\"AIsi\"\nC;Y3;X2;K\"AIsi\"\nC;Y3;X3;K\"500\"\nC;Y3;X4;K\"_\"\nC;Y3;X5;K1\n"
    "C;Y4;X1;K\"A01W\"\nC;Y4;X2;K\"AIsi\"\nC;Y4;X3;K\"1000\"\nC;Y4;X5;K1\n"
    "C;Y5;X1;K\"AIrc\"\nC;Y5;X2;K\"AIrc\"\nC;Y5;X3;K\"7\"\nC;Y5;X4;K\"_\"\nC;Y5;X5;K1\nC;Y5;X6;K\"-1\"\nC;Y5;X9;K\"500\"\n"
    "C;Y6;X1;K\"A06W\"\nC;Y6;X2;K\"AIrc\"\nC;Y6;X3;K\"3\"\nC;Y6;X5;K1\nC;Y6;X6;K\"0\"\nC;Y6;X9;K\"250\"\nE\n";
static char const *const re_sight_ankh_items =
    "ID;PWXL;N;EBB;Y5;X9\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"uses\"\nC;Y1;X4;K\"perishable\"\nC;Y1;X5;K\"droppable\"\n"
    "C;Y1;X6;K\"pawnable\"\nC;Y1;X7;K\"goldcost\"\nC;Y1;X8;K\"cooldownID\"\nC;Y1;X9;K\"class\"\n"
    "C;Y2;X1;K\"I0si\"\nC;Y2;X2;K\"AIsi\"\nC;Y2;X5;K1\nC;Y2;X6;K1\nC;Y2;X7;K100\n"
    "C;Y3;X1;K\"I01W\"\nC;Y3;X2;K\"A01W\"\nC;Y3;X5;K1\nC;Y3;X6;K1\nC;Y3;X7;K100\n"
    "C;Y4;X1;K\"ankh\"\nC;Y4;X2;K\"AIrc\"\nC;Y4;X3;K1\nC;Y4;X4;K1\nC;Y4;X5;K1\nC;Y4;X6;K1\nC;Y4;X7;K800\n"
    "C;Y4;X8;K\"AIrc\"\nC;Y4;X9;K\"Charged\"\n"
    "C;Y5;X1;K\"I03U\"\nC;Y5;X2;K\"A06W\"\nC;Y5;X3;K1\nC;Y5;X4;K1\nC;Y5;X5;K1\nC;Y5;X6;K1\nC;Y5;X7;K800\n"
    "C;Y5;X8;K\"AIrc\"\nC;Y5;X9;K\"Charged\"\nE\n";

void CM_SetupTestWorldBounds(box2_t const *bounds);

/* A charged item as a shop hands it over: its ItemData row bound and the authored charges loaded. */
static edict_t *re_equip_charged(retailEffectFixture_t *f, cstring_t item_id, uint32_t slot) {
    edict_t *item = re_equip(f, item_id, slot);
    item->data.ItemData = G_ItemData(item->class_id);
    G_SetItemCharges(item, (uint32_t)item->data.ItemData->uses);
    return item;
}

/* Sells the item in slot to a neutral shop with Apit standing next to the hero, through the shop's own path. */
static bool re_pawn(retailEffectFixture_t *f, uint32_t slot) {
    static UnitAbilities_t const pawnshop = { .abilList = "Apit", .heroAbilList = "" };
    static UnitProfile_t const wares = { .sellItems = "ankh" };
    edict_t *shop = alloc_test_unit(FS_SLKKey("hfoo"), f->hero->s.origin2.x + 32, f->hero->s.origin2.y);
    shop->data.UnitAbilities = &pawnshop;
    shop->data.UnitProfile = &wares;
    shop->s.player = PLAYER_NEUTRAL_PASSIVE; shop->collision = 32.0f; shop->spawn_time = G_Time();
    gi.LinkEntity(shop);
    g_edicts[0].client->ps.number = 0;
    return G_ShopPawnItem(&(shopPawnItemParams_t){ .clent = &g_edicts[0], .shop = shop, .carrier = f->hero,
        .item = G_InventoryItem(f->hero, slot) });
}

/* Whether player 0's fog shows the cell d east of the hero. */
static bool re_sees(retailEffectFixture_t *f, float d) {
    G_FowUpdate();
    return level.fow.players[0].visible[G_FowWorldToCellY(f->hero->s.origin2.y) * level.fow.width +
        G_FowWorldToCellX(f->hero->s.origin2.x + d)] != 0;
}

TEST(retail_item_effect, sight_bonus_item_extends_fog_sight_while_held) {
    retailEffectFixture_t f;
    cstring_t filename = Test_TempPath("save-sight-bonus.bin");
    int index;
    re_init(&f, re_sight_ankh_abilities, re_sight_ankh_items);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {0.0f, 0.0f}, .max = {4096.0f, 4096.0f}));
    game.constants.gameDayHours = 24.0f; game.constants.gameDayLength = 480.0f;
    game.constants.dawnTimeGameHours = 6.0f; game.constants.duskTimeGameHours = 18.0f;
    level.timeofday = (timeOfDay_t){ .elapsed = 240.0f };
    G_FowInit(); G_FowConnectPlayer(0);
    f.hero->s.origin2 = (vec2_t){ 1024.0f, 1024.0f };
    f.hero->s.origin.x = f.hero->s.origin.y = 1024.0f;
    f.hero->runtime.sight_radius.day = f.hero->runtime.sight_radius.night = 300.0f;
    gi.LinkEntity(f.hero);
    T_ASSERT(re_sees(&f, 200.0f));
    T_ASSERT(!re_sees(&f, 700.0f));
    re_equip(&f, "I0si", 0);
    T_ASSERT(re_sees(&f, 700.0f));
    T_ASSERT(!re_sees(&f, 1200.0f));
    re_equip(&f, "I01W", 1);
    T_ASSERT(re_sees(&f, 1200.0f));
    T_ASSERT(G_DropItem(f.hero, 1));
    T_ASSERT(!re_sees(&f, 1200.0f));
    T_ASSERT(re_sees(&f, 700.0f));
    /* The bonus is the item's, not the life's: it is there again when the hero comes back. */
    f.hero->die = unit_die;
    T_Damage(f.hero, f.enemy, 100000);
    T_ASSERT(M_IsDead(f.hero));
    T_ASSERT(G_ReviveHero(f.hero, 1024.0f, 1024.0f));
    T_ASSERT(re_sees(&f, 700.0f));
    index = f.hero - g_edicts;
    T_ASSERT(WriteGame(filename));
    T_ASSERT(G_DropItem(f.hero, 0));
    T_ASSERT(ReadGame(filename));
    f.hero = g_edicts + index;
    T_ASSERT(re_sees(&f, 700.0f));
    T_ASSERT(re_pawn(&f, 0));
    T_NULL(G_InventoryItem(f.hero, 0));
    T_ASSERT(!re_sees(&f, 700.0f));
    T_ASSERT(re_sees(&f, 200.0f));
    remove(filename);
    G_FowShutdown();
    re_done(&f);
}

/* The thinker that brings the hero back, run by the per-entity scheduler at the given time. */
static void re_run_reincarnation(uint32_t time) {
    level.time = time;
    FILTER_EDICTS(e, e->inuse && e->think == reincarnation_think) G_RunEntity(e);
}

TEST(retail_item_effect, ankh_brings_the_hero_back_once_with_authored_life_and_mana) {
    retailEffectFixture_t f;
    cstring_t filename = Test_TempPath("save-item-reincarnation.bin");
    edict_t *ankh;
    uint32_t died;
    int index;
    re_init(&f, re_sight_ankh_abilities, re_sight_ankh_items);
    f.hero->die = unit_die;
    f.hero->health.max_value = 800.0f; f.hero->health.value = 800.0f;
    f.hero->mana.value = 120.0f;
    ankh = re_equip_charged(&f, "ankh", 0);
    T_EQ(S_AbilityItem(FS_SLKKey("AIrc")).ability->proc, CAbilityItemReincarnation);
    T_EQ(G_ItemCharges(ankh), 1u);
    died = G_Time();
    uint32_t const queued = level.events.write;
    T_Damage(f.hero, f.enemy, 100000);
    T_ASSERT(M_IsDead(f.hero));
    /* A hero its Ankh brings back does not die for triggers (t_reincarnation_death.c). */
    for (uint32_t i = queued; i < level.events.write; i++)
        T_ASSERT(G_QueuedEvent(i)->edict != f.hero || (G_QueuedEvent(i)->type != EVENT_UNIT_DEATH &&
                 G_QueuedEvent(i)->type != EVENT_PLAYER_UNIT_DEATH));
    /* The ankh is used up at death and goes away. */
    T_NULL(G_InventoryItem(f.hero, 0));
    G_RunEvents();
    G_RunConsumedItemFrees();
    T_ASSERT(!G_IsItem(ankh));
    re_run_reincarnation(died + 6900);
    T_ASSERT(M_IsDead(f.hero));
    re_run_reincarnation(died + 7000);
    T_ASSERT(!M_IsDead(f.hero));
    T_FEQ(f.hero->health.value, 500.0f, 0.01f);
    T_FEQ(f.hero->mana.value, 120.0f, 0.01f);
    /* Without an ankh the next death is final. */
    T_Damage(f.hero, f.enemy, 100000);
    re_run_reincarnation(G_Time() + 60000);
    T_ASSERT(M_IsDead(f.hero));

    /* BattleShips' ankh: 3 seconds, 250 life, no mana; the reincarnation survives a save. */
    T_ASSERT(G_ReviveHero(f.hero, 0.0f, 0.0f));
    f.hero->mana.value = 120.0f;
    re_equip_charged(&f, "I03U", 2);
    died = G_Time();
    T_Damage(f.hero, f.enemy, 100000);
    T_NULL(G_InventoryItem(f.hero, 2));
    index = f.hero - g_edicts;
    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    f.hero = g_edicts + index;
    re_run_reincarnation(died + 2900);
    T_ASSERT(M_IsDead(f.hero));
    re_run_reincarnation(died + 3000);
    T_ASSERT(!M_IsDead(f.hero));
    T_FEQ(f.hero->health.value, 250.0f, 0.01f);
    T_FEQ(f.hero->mana.value, 0.0f, 0.01f);
    remove(filename);

    /* An ankh dropped or sold before death does nothing. */
    re_equip_charged(&f, "ankh", 0);
    T_ASSERT(G_DropItem(f.hero, 0));
    re_equip_charged(&f, "ankh", 1);
    T_ASSERT(re_pawn(&f, 1));
    T_Damage(f.hero, f.enemy, 100000);
    re_run_reincarnation(G_Time() + 60000);
    T_ASSERT(M_IsDead(f.hero));
    /* Fix: the test left its ItemData and AbilityData rows installed, so a shop test sharing its shard found the
     * stock item gone ("has no model") and refused every sale. */
    re_done(&f);
}

/* Mana regenerated over one 100 ms server tick, through the real per-entity physics step. */
static float re_mana_tick(edict_t *hero) {
    hero->mana.value = 50.0f;
    G_RunEntity(hero);
    return hero->mana.value - 50.0f;
}

TEST(retail_item_effect, sobi_mask_adds_fractions_of_normal_mana_regeneration_while_held) {
    retailEffectFixture_t f;
    UnitBalance_t balance;
    abilityitem_t lesser;
    re_init(&f, re_bonus_abilities, re_bonus_items);
    balance = *f.hero->data.UnitBalance;
    balance.baseMana = 50.0f;
    balance.manaRegen = 0.5f;
    f.hero->data.UnitBalance = &balance;
    f.hero->mana.max_value = 200.0f;
    f.hero->unit_state->hero.intel = 10;           /* 10 * 0.05: normal regen is 0.5 + 0.5 = 1 mana/sec */
    f.hero->unit_state->mana_regen_bonus = 1.0f;   /* an upgrade's flat bonus: not part of "normal", never scaled */
    T_FEQ(re_mana_tick(f.hero), 0.2f, 0.001f);
    re_equip(&f, "rwiz", 0);
    T_FEQ(re_mana_tick(f.hero), 0.25f, 0.001f);    /* (1 * 1.5 + 1) / 10 */
    re_equip(&f, "I0sb", 1);
    T_FEQ(re_mana_tick(f.hero), 0.325f, 0.001f);   /* fractions add: 1 * (1 + 0.5 + 0.75) + 1 */
    T_ASSERT(G_DropItem(f.hero, 0));
    T_FEQ(re_mana_tick(f.hero), 0.275f, 0.001f);
    T_ASSERT(G_DropItem(f.hero, 1));
    T_EQ(f.hero->unit_state->passive_count, 0u);
    T_FEQ(re_mana_tick(f.hero), 0.2f, 0.001f);
    lesser = S_AbilityItem(FS_SLKKey("AIrn"));
    T_ASSERT(lesser.ability && lesser.ability->proc == CAbilityItemRegenMana);
    T_ASSERT(lesser.ability->proc(f.hero, A_ENABLE, &(abilityCall_t){ .item = &lesser }));
    T_FEQ(re_mana_tick(f.hero), 0.225f, 0.001f);
    T_ASSERT(lesser.ability->proc(f.hero, A_DISABLE, &(abilityCall_t){ .item = &lesser }));
    T_FEQ(re_mana_tick(f.hero), 0.2f, 0.001f);
    re_done(&f);
}

#endif /* BZ_TESTS */
