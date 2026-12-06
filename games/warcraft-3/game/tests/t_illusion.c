#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Stock Item Illusions (AIil: DataA 0 dealt, DataB 2 taken, Dur 60, BIil), a map alias of it with its own factors
 * and timer, and a Mirror Image alias whose DataB/DataC are the images' dealt and taken factors. */
static cstring_t illusion_slk =
    "ID;PWXL;N;EBB;Y4;X9\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"Dur1\"\nC;Y1;X5;K\"DataA1\"\n"
    "C;Y1;X6;K\"DataB1\"\nC;Y1;X7;K\"DataC1\"\nC;Y1;X8;K\"BuffID1\"\nC;Y1;X9;K\"Rng1\"\n"
    "C;Y2;X1;K\"AIil\"\nC;Y2;X2;K\"AIil\"\nC;Y2;X3;K\"ground,air,friend,self\"\nC;Y2;X4;K\"60\"\nC;Y2;X5;K\"0\"\n"
    "C;Y2;X6;K\"2\"\nC;Y2;X7;K\"0\"\nC;Y2;X8;K\"BIil\"\nC;Y2;X9;K\"500\"\n"
    "C;Y3;X1;K\"A0IL\"\nC;Y3;X2;K\"AIil\"\nC;Y3;X3;K\"ground,air,friend,self\"\nC;Y3;X4;K\"5\"\nC;Y3;X5;K\"0.5\"\n"
    "C;Y3;X6;K\"3\"\nC;Y3;X7;K\"0\"\nC;Y3;X8;K\"BIil\"\nC;Y3;X9;K\"500\"\n"
    "C;Y4;X1;K\"A0MI\"\nC;Y4;X2;K\"AOmi\"\nC;Y4;X3;K\"\"\nC;Y4;X4;K\"5\"\nC;Y4;X5;K\"2\"\n"
    "C;Y4;X6;K\"0.25\"\nC;Y4;X7;K\"1.5\"\nC;Y4;X8;K\"BOmi\"\nC;Y4;X9;K\"0\"\nE\n";

/* A world with the caster and the unit it copies (player 0) and an enemy (player 1), each with 300 life. */
static edict_t *illusion_world(edict_t **target, edict_t **enemy) {
    edict_t *caster;
    reset_entities();
    setup_test_world();
    caster = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    *target = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 64, 0);
    *enemy = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 300, 0);
    caster->s.player = (*target)->s.player = 0;
    (*enemy)->s.player = 1;
    FOR_LOOP(i, 3) {
        edict_t *u = i == 0 ? caster : i == 1 ? *target : *enemy;
        u->svflags |= SVF_MONSTER;
        u->health.value = u->health.max_value = 300.0f;
    }
    return caster;
}

/* Cast `alias` from the caster and return the illusion it made (the newest AI_ILLUSION edict). */
static edict_t *illusion_cast(edict_t *caster, cstring_t alias, edict_t *target) {
    abilityitem_t item = S_AbilityItem(FS_SLKKey(alias));
    spellTarget_t st = target ? MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = target) : MAKE(spellTarget_t, .type = SPELL_TARGET_NONE);
    abilityCall_t call = MAKE(abilityCall_t, .item = &item, .target = &st);
    uint32_t const before = globals.num_edicts;
    if (!item.ability || !S_AbilityMessage(caster, A_EXECUTE, &call)) return NULL;
    for (uint32_t i = globals.num_edicts; i-- > before;)
        if (globals.edicts[i].inuse && (globals.edicts[i].aiflags & AI_ILLUSION)) return globals.edicts + i;
    return NULL;
}

/* One attack hit through the real hit path; returns the life the victim lost. */
static float illusion_hit(edict_t *attacker, edict_t *victim, int damage) {
    float const before = victim->health.value;
    S_ResolveAttackHit(attacker, victim, damage);
    return before - victim->health.value;
}

/* Wand of Illusion (stock): an illusion of the targeted friend, the caster's, that deals no damage and takes double,
 * carries BIil, and is a summon without food, experience or bounty. */
TEST(wc3_illusion, wand_illusion_deals_and_takes_damage_by_stock_data) {
    slkTestData_t *rows = parse_slk_string(illusion_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *target, *enemy, *caster = illusion_world(&target, &enemy);
    edict_t *image = illusion_cast(caster, "AIil", target);
    T_NOT_NULL(image);
    if (image) {
        T_EQ(image->class_id, target->class_id);
        T_EQ(image->s.player, caster->s.player);
        T_ASSERT(image->owner == caster);
        T_NOT_NULL(unit_findstatus(image, MAKEFOURCC('B','I','i','l')));
        T_NOT_NULL(unit_findstatus(image, MAKEFOURCC('B','T','L','F')));
        T_FEQ(illusion_hit(image, enemy, 20), 0.0f, 0.01f);
        T_FEQ(illusion_hit(enemy, image, 10), 20.0f, 0.01f);
        /* splash and other secondary damage enter through T_Damage, not the primary hit */
        T_Damage(enemy, image, 20);
        T_FEQ(enemy->health.value, 300.0f, 0.01f);
        /* the unit it copies keeps its own damage */
        T_FEQ(illusion_hit(target, enemy, 20), 20.0f, 0.01f);
        T_FEQ(illusion_hit(enemy, target, 10), 10.0f, 0.01f);
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* A map's Wand of Illusion alias with its own factors (0.5 dealt, 3 taken) and a 5 s timer: the illusion follows
 * that row, and dies when the timer runs out. */
TEST(wc3_illusion, wand_alias_factors_and_timer_come_from_its_row) {
    slkTestData_t *rows = parse_slk_string(illusion_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *target, *enemy, *caster = illusion_world(&target, &enemy);
    edict_t *image = illusion_cast(caster, "A0IL", target);
    T_NOT_NULL(image);
    if (image) {
        T_FEQ(illusion_hit(image, enemy, 20), 10.0f, 0.01f);
        T_FEQ(illusion_hit(enemy, image, 10), 30.0f, 0.01f);
        level.time += 4900;
        unit_updatestatuses(image);
        T_ASSERT(!M_IsDead(image));
        level.time += 200;
        unit_updatestatuses(image);
        T_ASSERT(M_IsDead(image));
        T_ASSERT(!M_IsDead(target));
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* A dispel removes the illusion's buff and so destroys the illusion, at the next status update, even a friendly
 * one; the unit it copies only loses its buffs. */
TEST(wc3_illusion, dispel_destroys_an_illusion_but_not_the_unit_it_copies) {
    slkTestData_t *rows = parse_slk_string(illusion_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *target, *enemy, *caster = illusion_world(&target, &enemy);
    edict_t *image = illusion_cast(caster, "AIil", target);
    T_NOT_NULL(image);
    if (image) {
        T_ASSERT(S_DispelUnitMagic(image) > 0);
        T_NULL(unit_findstatus(image, MAKEFOURCC('B','I','i','l')));
        level.time += 100;
        unit_updatestatuses(image);
        T_ASSERT(M_IsDead(image));
        S_DispelUnitMagic(target);
        unit_updatestatuses(target);
        T_ASSERT(!M_IsDead(target));
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* Mirror Image reads its images' factors from DataB (dealt) and DataC (taken), not from Item Illusions' columns. */
TEST(wc3_illusion, mirror_image_factors_come_from_data_b_and_c) {
    slkTestData_t *rows = parse_slk_string(illusion_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *target, *enemy, *caster = illusion_world(&target, &enemy);
    uint32_t const before = globals.num_edicts;
    uint32_t images = 0;
    T_NOT_NULL(illusion_cast(caster, "A0MI", NULL));
    for (uint32_t i = before; i < globals.num_edicts; i++) {
        edict_t *image = globals.edicts + i;
        if (!image->inuse || !(image->aiflags & AI_ILLUSION)) continue;
        T_NOT_NULL(unit_findstatus(image, MAKEFOURCC('B','O','m','i')));
        T_FEQ(illusion_hit(image, enemy, 20), 5.0f, 0.01f);
        T_FEQ(illusion_hit(enemy, image, 10), 15.0f, 0.01f);
        images++;
    }
    T_EQ(images, 2);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* Killing an illusion gives the killer no bounty, where the unit it copies does; it carries none of its items. */
TEST(wc3_illusion, an_illusion_gives_no_bounty_and_has_no_items) {
    static UnitBalance_t const bounty = { .goldBountyBase = 6, .maxHealth = 300.0f };
    slkTestData_t *rows = parse_slk_string(illusion_slk), *old = G_SetSLKRows("AbilityData", rows);
    gameClient_t *receiver = game.clients + 1, *owner = game.clients;
    edict_t *target, *enemy, *caster = illusion_world(&target, &enemy);
    edict_t *image = illusion_cast(caster, "AIil", target);
    T_NOT_NULL(image);
    if (image) {
        owner->ps.number = 0, receiver->ps.number = 1;
        owner->ps.stats[PLAYERSTATE_GIVES_BOUNTY] = 1;
        receiver->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 10;
        receiver->ps.stats[PLAYERSTATE_GOLD_UPKEEP_RATE] = 100;
        image->data.UnitBalance = target->data.UnitBalance = &bounty;
        FOR_LOOP(slot, G_InventoryCapacity(image))
            T_NULL(G_InventoryItem(image, slot));
        unit_die(image, enemy);
        T_EQ(receiver->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 10);
        unit_die(target, enemy);
        T_EQ(receiver->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 16);
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
