#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "../units/unit_form.h"
#include "t_utils.h"

void SP_monster_unit(edict_t *self);

/* Issue #2824: custom war3map.w3u / war3map.w3a copies of units and abilities
 * must follow authored AbilityData / UnitData fields instead of hardcoded stock
 * class_id or ability rawcode checks in skills/. Retail 1.29.2 measurements
 * verified every rule covered below. */

#define CUS(a, b, c, d) MAKEFOURCC(a, b, c, d)

static void cus_run_frames(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

static uint32_t cus_count_living(uint32_t class_id, uint32_t player) {
    uint32_t count = 0;
    FILTER_EDICTS(ent, ent->inuse && !M_IsDead(ent) && ent->class_id == class_id && ent->s.player == player)
        count++;
    return count;
}

static edict_t *cus_find_living(uint32_t class_id, uint32_t player) {
    FILTER_EDICTS(ent, ent->inuse && !M_IsDead(ent) && ent->class_id == class_id && ent->s.player == player)
        return ent;
    return NULL;
}

static edict_t *cus_spawn_unit(uint32_t class_id, uint32_t player, float x, float y) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    SP_SpawnUnit(unit);
    SP_monster_unit(unit);
    unit->stand = unit_stand;
    unit->die = unit_die;
    unit->think = monster_think;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = 500.0f;
    unit->mana.value = unit->mana.max_value = 500.0f;
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

#define CUS_DUR 6u // frames; past Phoenix Morphing's Dur, 0.5 s, all a type that walks takes to turn into its egg and back
#define CUS_HATCH 100u // frames; its HeroDur, 10 s

/* Custom Phoenix (h001) + Egg (h002) via custom Aphx (A001) and AHpx (A002),
 * plus a non-hphx unit carrying stock Aphx (retail 1.29.2 turns it into hpxe). */
TEST(wc3_custom_unit_skills, custom_phoenix_morph_rebirth_and_recast) {
    static char const abil_slk[] =
        "ID;PWXL;N;E\nB;X8;Y5;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\n"
        "C;X5;K\"UnitID1\"\nC;X6;K\"Dur1\"\nC;X7;K\"HeroDur1\"\nC;X8;K\"checkDep\"\n"
        "C;X1;Y2;K\"AHpx\"\nC;X2;K\"AHpx\"\nC;X3;K1\nC;X4;K1\nC;X5;K\"hphx\"\nC;X6;K0\nC;X7;K0\nC;X8;K0\n"
        "C;X1;Y3;K\"Aphx\"\nC;X2;K\"Aphx\"\nC;X3;K1\nC;X4;K\"hphx\"\nC;X5;K\"hpxe\"\nC;X6;K0.5\nC;X7;K10\nC;X8;K0\n"
        "C;X1;Y4;K\"A001\"\nC;X2;K\"Aphx\"\nC;X3;K1\nC;X4;K\"h001\"\nC;X5;K\"h002\"\nC;X6;K0.5\nC;X7;K10\nC;X8;K0\n"
        "C;X1;Y5;K\"A002\"\nC;X2;K\"AHpx\"\nC;X3;K1\nC;X4;K1\nC;X5;K\"h001\"\nC;X6;K0\nC;X7;K0\nC;X8;K0\nE\n";
    static char const uabil_slk[] =
        "ID;PWXL;N;E\nB;X2;Y6;D0\n"
        "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
        "C;X1;Y2;K\"h001\"\nC;X2;K\"A001\"\n"
        "C;X1;Y3;K\"h002\"\nC;X2;K\"A001\"\n"
        "C;X1;Y4;K\"h003\"\nC;X2;K\"Aphx\"\n"
        "C;X1;Y5;K\"hphx\"\nC;X2;K\"Aphx\"\n"
        "C;X1;Y6;K\"hpxe\"\nC;X2;K\"Aphx\"\nE\n";
    static char const ubal_slk[] =
        "ID;PWXL;N;E\nB;X3;Y6;D0\n"
        "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"HP\"\nC;X3;K\"spd\"\n"
        "C;X1;Y2;K\"h001\"\nC;X2;K1250\nC;X3;K320\n"
        "C;X1;Y3;K\"h002\"\nC;X2;K200\nC;X3;K0\n"
        "C;X1;Y4;K\"h003\"\nC;X2;K420\nC;X3;K270\n"
        "C;X1;Y5;K\"hphx\"\nC;X2;K1250\nC;X3;K320\n"
        "C;X1;Y6;K\"hpxe\"\nC;X2;K200\nC;X3;K0\nE\n";
    static char const uui_slk[] =
        "ID;PWXL;N;E\nB;X2;Y6;D0\n"
        "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\n"
        "C;X1;Y2;K\"h001\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
        "C;X1;Y3;K\"h002\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
        "C;X1;Y4;K\"h003\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
        "C;X1;Y5;K\"hphx\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
        "C;X1;Y6;K\"hpxe\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\nE\n";

    reset_entities();
    setup_test_world();
    level.time = 1000;
    slkTestData_t *ab = parse_slk_string(abil_slk), *ua = parse_slk_string(uabil_slk);
    slkTestData_t *ub = parse_slk_string(ubal_slk), *uu = parse_slk_string(uui_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab);
    slkTestData_t *old_ua = G_SetSLKRows("UnitAbilities", ua);
    slkTestData_t *old_ub = G_SetSLKRows("UnitBalance", ub);
    slkTestData_t *old_uu = G_SetSLKRows("UnitUI", uu);

    edict_t *hero = cus_spawn_unit(CUS('H','b','l','m'), 0, 0.0f, 0.0f);
    hero->unit_state->ranks[0] = MAKE(heroability_t, .code = CUS('A','0','0','2'), .level = 1);

    S_SummonPhoenix(hero, CUS('A','0','0','2'));
    edict_t *bird = cus_find_living(CUS('h','0','0','1'), 0);
    T_NOT_NULL(bird);
    if (bird) {
        unit_die(bird, NULL);
        cus_run_frames(CUS_DUR);
        T_EQ(bird->class_id, CUS('h','0','0','2')); /* the unit itself (#3077) */
        T_ASSERT(!M_IsDead(bird));
        T_ASSERT(bird->owner == hero);
        T_EQ(bird->phoenix_owner_spawn_time, hero->spawn_time);
        cus_run_frames(CUS_HATCH + CUS_DUR);
        T_EQ(bird->class_id, CUS('h','0','0','1'));
        T_FEQ(bird->health.value, bird->health.max_value, 0.1f);
        T_ASSERT(bird->owner == hero);
        T_EQ(bird->phoenix_owner_spawn_time, hero->spawn_time);

        /* A recast kills the old one for good, alive, as its egg and on the way to it. */
        FOR_LOOP(step, 3) {
            edict_t *old = cus_find_living(CUS('h','0','0','1'), 0);
            T_NOT_NULL(old);
            if (!old) break;
            if (step) unit_die(old, NULL);
            if (step == 1) cus_run_frames(CUS_DUR);
            T_ASSERT(!G_UnitDied(old));
            S_SummonPhoenix(hero, CUS('A','0','0','2'));
            T_ASSERT(G_UnitDied(old));
            T_EQ(cus_count_living(CUS('h','0','0','1'), 0), 1u);
            T_EQ(cus_count_living(CUS('h','0','0','2'), 0), 0u);
        }
    }

    /* Retail 1.29.2: stock Aphx turns any other type into hpxe. */
    edict_t *carrier = cus_spawn_unit(CUS('h','0','0','3'), 0, 200.0f, 0.0f);
    unit_die(carrier, NULL);
    cus_run_frames(CUS_DUR);
    T_EQ(carrier->class_id, CUS('h','p','x','e'));
    T_ASSERT(!M_IsDead(carrier));

    G_SetSLKRows("UnitUI", old_uu); free_slk_rows(uu);
    G_SetSLKRows("UnitBalance", old_ub); free_slk_rows(ub);
    G_SetSLKRows("UnitAbilities", old_ua); free_slk_rows(ua);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab);
    reset_entities();
}

/* Custom Storm, Earth, and Fire (A003/A004) spawns authored DataA unitList
 * and reforms at the last surviving entry in reverse list order (retail 1.29.2). */
TEST(wc3_custom_unit_skills, custom_brewmaster_split_uses_authored_unit_list) {
    static char const abil_slk[] =
        "ID;PWXL;N;E\nB;X7;Y4;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\n"
        "C;X5;K\"Dur1\"\nC;X6;K\"HeroDur1\"\nC;X7;K\"BuffID1\"\n"
        "C;X1;Y2;K\"ANef\"\nC;X2;K\"ANef\"\nC;X3;K1\nC;X4;K\"npn1,npn2,npn3\"\nC;X5;K5\nC;X6;K5\nC;X7;K\"BNef\"\n"
        "C;X1;Y3;K\"A003\"\nC;X2;K\"ANef\"\nC;X3;K1\nC;X4;K\"n001,n002,n003\"\nC;X5;K5\nC;X6;K5\nC;X7;K\"BNef\"\n"
        "C;X1;Y4;K\"A004\"\nC;X2;K\"ANef\"\nC;X3;K1\nC;X4;K\"n001,n002\"\nC;X5;K4\nC;X6;K4\nC;X7;K\"BNef\"\nE\n";
    static char const ubal_slk[] =
        "ID;PWXL;N;E\nB;X3;Y4;D0\n"
        "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"HP\"\nC;X3;K\"spd\"\n"
        "C;X1;Y2;K\"n001\"\nC;X2;K600\nC;X3;K300\n"
        "C;X1;Y3;K\"n002\"\nC;X2;K600\nC;X3;K300\n"
        "C;X1;Y4;K\"n003\"\nC;X2;K600\nC;X3;K300\nE\n";
    static char const uui_slk[] =
        "ID;PWXL;N;E\nB;X2;Y4;D0\n"
        "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\n"
        "C;X1;Y2;K\"n001\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
        "C;X1;Y3;K\"n002\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
        "C;X1;Y4;K\"n003\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\nE\n";

    reset_entities();
    setup_test_world();
    level.time = 1000;
    slkTestData_t *ab = parse_slk_string(abil_slk), *ub = parse_slk_string(ubal_slk);
    slkTestData_t *uu = parse_slk_string(uui_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab);
    slkTestData_t *old_ub = G_SetSLKRows("UnitBalance", ub);
    slkTestData_t *old_uu = G_SetSLKRows("UnitUI", uu);

    edict_t *hero = cus_spawn_unit(CUS('N','p','b','m'), 0, 0.0f, 0.0f);
    hero->unit_state->ranks[0] = MAKE(heroability_t, .code = CUS('A','0','0','3'), .level = 1);
    abilityitem_t item = S_AbilityItem(CUS('A','0','0','3'));
    abilityCall_t call = MAKE(abilityCall_t, .item = &item);
    T_ASSERT(S_AbilityMessage(hero, A_VALIDATE, &call));
    T_ASSERT(S_AbilityMessage(hero, A_EXECUTE, &call));

    edict_t *u1 = cus_find_living(CUS('n','0','0','1'), 0);
    edict_t *u2 = cus_find_living(CUS('n','0','0','2'), 0);
    edict_t *u3 = cus_find_living(CUS('n','0','0','3'), 0);
    T_NOT_NULL(u1);
    T_NOT_NULL(u2);
    T_NOT_NULL(u3);
    T_EQ(cus_count_living(CUS('n','p','n','2'), 0), 0u);
    T_EQ(cus_count_living(CUS('n','p','n','3'), 0), 0u);
    if (u1 && u2 && u3) {
        u1->s.origin2 = (vec2_t){ 100.0f, 0.0f };
        u2->s.origin2 = (vec2_t){ 300.0f, 0.0f };
        u3->s.origin2 = (vec2_t){ 500.0f, 0.0f };
        level.time += 5100;
        cus_run_frames(2);
        T_ASSERT(!M_IsDead(hero) && G_UnitIsWorldActive(hero));
        /* Retail 1.29.2 priority: last DataA entry (n003 at x=500). */
        T_FEQ(hero->s.origin2.x, 500.0f, 64.0f);
        T_ASSERT(M_IsDead(u1) && M_IsDead(u2) && M_IsDead(u3));
    }

    /* Two-unit custom ANef (A004): killing both kills the hidden hero. */
    edict_t *hero2 = cus_spawn_unit(CUS('N','p','b','m'), 0, 0.0f, 200.0f);
    hero2->unit_state->ranks[0] = MAKE(heroability_t, .code = CUS('A','0','0','4'), .level = 1);
    abilityitem_t item2 = S_AbilityItem(CUS('A','0','0','4'));
    abilityCall_t call2 = MAKE(abilityCall_t, .item = &item2);
    T_ASSERT(S_AbilityMessage(hero2, A_VALIDATE, &call2));
    T_ASSERT(S_AbilityMessage(hero2, A_EXECUTE, &call2));
    T_EQ(cus_count_living(CUS('n','0','0','1'), 0), 1u);
    T_EQ(cus_count_living(CUS('n','0','0','2'), 0), 1u);
    T_EQ(cus_count_living(CUS('n','0','0','3'), 0), 0u);
    edict_t *a1 = cus_find_living(CUS('n','0','0','1'), 0);
    edict_t *a2 = cus_find_living(CUS('n','0','0','2'), 0);
    if (a1) unit_die(a1, NULL);
    if (a2) unit_die(a2, NULL);
    cus_run_frames(2);
    T_ASSERT(M_IsDead(hero2));

    G_SetSLKRows("UnitUI", old_uu); free_slk_rows(uu);
    G_SetSLKRows("UnitBalance", old_ub); free_slk_rows(ub);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab);
    reset_entities();
}

/* Custom Mountain Giant (e001) and custom Arsk/Assk aliases follow checkDep / Requires,
 * not literal emtg class_id (retail 1.29.2). */
TEST(wc3_custom_unit_skills, custom_resistant_and_hardened_skin_follow_research) {
    static char const abil_slk[] =
        "ID;PWXL;N;E\nB;X8;Y6;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"checkDep\"\n"
        "C;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\nC;X7;K\"DataC1\"\nC;X8;K\"Dur1\"\n"
        "C;X1;Y2;K\"Arsk\"\nC;X2;K\"Arsk\"\nC;X3;K1\nC;X4;K1\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K0\n"
        "C;X1;Y3;K\"Assk\"\nC;X2;K\"Assk\"\nC;X3;K1\nC;X4;K1\nC;X5;K100\nC;X6;K3\nC;X7;K12\nC;X8;K0\n"
        "C;X1;Y4;K\"A005\"\nC;X2;K\"Assk\"\nC;X3;K1\nC;X4;K0\nC;X5;K100\nC;X6;K3\nC;X7;K12\nC;X8;K0\n"
        "C;X1;Y5;K\"A015\"\nC;X2;K\"Arsk\"\nC;X3;K1\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K0\n"
        "C;X1;Y6;K\"A016\"\nC;X2;K\"Assk\"\nC;X3;K1\nC;X4;K1\nC;X5;K100\nC;X6;K3\nC;X7;K10\nC;X8;K0\nE\n";
    static char const upg_slk[] =
        "ID;PWXL;N;E\nB;X2;Y3;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"maxlevel\"\n"
        "C;X1;Y2;K\"Rers\"\nC;X2;K1\n"
        "C;X1;Y3;K\"Rehs\"\nC;X2;K1\nE\n";
    static char const uabil_slk[] =
        "ID;PWXL;N;E\nB;X2;Y4;D0\n"
        "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
        "C;X1;Y2;K\"e001\"\nC;X2;K\"Arsk,Assk\"\n"
        "C;X1;Y3;K\"e002\"\nC;X2;K\"A005,A015\"\n"
        "C;X1;Y4;K\"e007\"\nC;X2;K\"A016\"\nE\n";
    static char const ubal_slk[] =
        "ID;PWXL;N;E\nB;X3;Y4;D0\n"
        "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"HP\"\nC;X3;K\"upgrades\"\n"
        "C;X1;Y2;K\"e001\"\nC;X2;K1600\nC;X3;K\"Rers,Rehs\"\n"
        "C;X1;Y3;K\"e002\"\nC;X2;K420\nC;X3;K\"_\"\n"
        "C;X1;Y4;K\"e007\"\nC;X2;K420\nC;X3;K\"_\"\nE\n";
    static char const abil_cfg[] =
        "[Arsk]\nRequires=Rers\n[Assk]\nRequires=Rehs\n[A016]\nRequires=Rehs\n";

    reset_entities();
    setup_test_world();
    level.time = 1000;
    slkTestData_t *ab = parse_slk_string(abil_slk), *up = parse_slk_string(upg_slk);
    slkTestData_t *ua = parse_slk_string(uabil_slk), *ub = parse_slk_string(ubal_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab);
    slkTestData_t *old_up = G_SetSLKRows("UpgradeData", up);
    slkTestData_t *old_ua = G_SetSLKRows("UnitAbilities", ua);
    slkTestData_t *old_ub = G_SetSLKRows("UnitBalance", ub);
    T_ASSERT(G_TestPushAbilityConfig(abil_cfg));

    gameClient_t *owner = G_GetPlayerClientByNumber(0);
    int32_t prev_rers = G_GetPlayerTechResearchedLevel(owner, CUS('R','e','r','s'));
    int32_t prev_rehs = G_GetPlayerTechResearchedLevel(owner, CUS('R','e','h','s'));
    G_SetPlayerTechResearched(owner, CUS('R','e','r','s'), 0);
    G_SetPlayerTechResearched(owner, CUS('R','e','h','s'), 0);

    edict_t *giant = cus_spawn_unit(CUS('e','0','0','1'), 0, 0.0f, 0.0f);
    edict_t *free_unit = cus_spawn_unit(CUS('e','0','0','2'), 0, 100.0f, 0.0f);
    edict_t *gated_custom = cus_spawn_unit(CUS('e','0','0','7'), 0, 200.0f, 0.0f);

    /* Unresearched custom Mountain Giant must NOT get Resistant or Hardened Skin. */
    T_ASSERT(!S_UnitIsResistant(giant));
    T_FEQ(S_HardenedSkinDamage(giant, 20.0f), 20.0f, 0.01f);
    /* Custom checkDep=0 aliases work immediately without research. */
    T_ASSERT(S_UnitIsResistant(free_unit));
    T_FEQ(S_HardenedSkinDamage(free_unit, 20.0f), 8.0f, 0.01f);
    /* Custom checkDep=1 Requires=Rehs alias is gated until Rehs is researched. */
    T_FEQ(S_HardenedSkinDamage(gated_custom, 20.0f), 20.0f, 0.01f);

    G_SetPlayerTechResearched(owner, CUS('R','e','r','s'), 1);
    G_SetPlayerTechResearched(owner, CUS('R','e','h','s'), 1);
    T_ASSERT(S_UnitIsResistant(giant));
    T_FEQ(S_HardenedSkinDamage(giant, 20.0f), 8.0f, 0.01f);
    T_FEQ(S_HardenedSkinDamage(gated_custom, 20.0f), 10.0f, 0.01f);

    G_SetPlayerTechResearched(owner, CUS('R','e','r','s'), prev_rers);
    G_SetPlayerTechResearched(owner, CUS('R','e','h','s'), prev_rehs);
    G_TestPopAbilityConfig();
    G_SetSLKRows("UnitBalance", old_ub); free_slk_rows(ub);
    G_SetSLKRows("UnitAbilities", old_ua); free_slk_rows(ua);
    G_SetSLKRows("UpgradeData", old_up); free_slk_rows(up);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab);
    reset_entities();
}

/* Custom Necromancer (u003): starts with Raise Dead off for computer (blank auto),
 * keeps level-1 Arai usable before Rusm in TFT, and ranks up with Rusm. */
TEST(wc3_custom_unit_skills, custom_necromancer_autocast_and_rusm_rank) {
    static char const abil_slk[] =
        "ID;PWXL;N;E\nB;X11;Y2;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\n"
        "C;X5;K\"DataA1\"\nC;X6;K\"DataC1\"\nC;X7;K\"UnitID1\"\n"
        "C;X8;K\"DataA2\"\nC;X9;K\"DataB2\"\nC;X10;K\"DataC2\"\nC;X11;K\"DataD2\"\n"
        "C;X1;Y2;K\"Arai\"\nC;X2;K\"Arai\"\nC;X3;K2\nC;X4;K\"dead\"\n"
        "C;X5;K2\nC;X6;K\"uske\"\nC;X7;K\"uske\"\nC;X8;K1\nC;X9;K1\nC;X10;K\"uske\"\nC;X11;K\"uskm\"\nE\n";
    static char const upg_slk[] =
        "ID;PWXL;N;E\nB;X5;Y2;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"maxlevel\"\nC;X3;K\"effect1\"\nC;X4;K\"base1\"\nC;X5;K\"code1\"\n"
        "C;X1;Y2;K\"Rusm\"\nC;X2;K1\nC;X3;K\"rlev\"\nC;X4;K1\nC;X5;K\"Arai\"\nE\n";
    static char const uabil_slk[] =
        "ID;PWXL;N;E\nB;X3;Y2;D0\n"
        "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"auto\"\nC;X3;K\"abilList\"\n"
        "C;X1;Y2;K\"u003\"\nC;X2;K\"_\"\nC;X3;K\"Arai\"\nE\n";
    static char const ubal_slk[] =
        "ID;PWXL;N;E\nB;X3;Y4;D0\n"
        "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"HP\"\nC;X3;K\"upgrades\"\n"
        "C;X1;Y2;K\"u003\"\nC;X2;K305\nC;X3;K\"Rusm\"\n"
        "C;X1;Y3;K\"uske\"\nC;X2;K180\nC;X3;K\"_\"\n"
        "C;X1;Y4;K\"uskm\"\nC;X2;K145\nC;X3;K\"_\"\nE\n";
    static char const uui_slk[] =
        "ID;PWXL;N;E\nB;X2;Y4;D0\n"
        "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\n"
        "C;X1;Y2;K\"u003\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
        "C;X1;Y3;K\"uske\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
        "C;X1;Y4;K\"uskm\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\nE\n";

    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeComputer;
    ((mapInfo_t *)level.mapinfo)->players[0].used = true;
    slkTestData_t *ab = parse_slk_string(abil_slk), *up = parse_slk_string(upg_slk);
    slkTestData_t *ua = parse_slk_string(uabil_slk), *ub = parse_slk_string(ubal_slk);
    slkTestData_t *uu = parse_slk_string(uui_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab);
    slkTestData_t *old_up = G_SetSLKRows("UpgradeData", up);
    slkTestData_t *old_ua = G_SetSLKRows("UnitAbilities", ua);
    slkTestData_t *old_ub = G_SetSLKRows("UnitBalance", ub);
    slkTestData_t *old_uu = G_SetSLKRows("UnitUI", uu);
    T_ASSERT(G_TestPushAbilityConfig("[Arai]\nOrder=raisedead\nOrderon=raisedeadon\nOrderoff=raisedeadoff\n"));

    gameClient_t *owner = G_GetPlayerClientByNumber(0);
    int32_t prev_rusm = G_GetPlayerTechResearchedLevel(owner, CUS('R','u','s','m'));
    G_SetPlayerTechResearched(owner, CUS('R','u','s','m'), 0);

    edict_t *necro = cus_spawn_unit(CUS('u','0','0','3'), 0, 0.0f, 0.0f);
    T_ASSERT(!G_UnitAutocastIsOn(necro, CUS('A','r','a','i')));
    if (gi.CvarString && atoi(gi.CvarString("fs_expansion", "0")) != 0) {
        T_ASSERT(G_UnitAbilityResearchAvailable(necro, CUS('A','r','a','i')));
        G_SetPlayerTechResearched(owner, CUS('R','u','s','m'), 1);
        static UnitWeapons_t const wpn = { .acquisitionRange = 600.0f };
        static UnitData_t const corpse_data = { .deathType = 3 };
        necro->data.UnitWeapons = &wpn;
        edict_t *corpse = cus_spawn_unit(CUS('h','f','o','o'), 0, 100.0f, 0.0f);
        corpse->data.UnitData = &corpse_data;
        unit_die(corpse, necro);
        abilityitem_t item = S_AbilityItem(CUS('A','r','a','i'));
        abilityCall_t call = MAKE(abilityCall_t, .item = &item);
        T_ASSERT(S_AbilityMessage(necro, A_EXECUTE, &call));
        /* Level 2 raises 1 uske + 1 uskm instead of 2 uske. */
        T_EQ(cus_count_living(CUS('u','s','k','m'), 0), 1u);
    }

    G_SetPlayerTechResearched(owner, CUS('R','u','s','m'), prev_rusm);
    G_TestPopAbilityConfig();
    G_SetSLKRows("UnitUI", old_uu); free_slk_rows(uu);
    G_SetSLKRows("UnitBalance", old_ub); free_slk_rows(ub);
    G_SetSLKRows("UnitAbilities", old_ua); free_slk_rows(ua);
    G_SetSLKRows("UpgradeData", old_up); free_slk_rows(up);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab);
    reset_entities();
}

/* A custom Druid of the Talon (e005 -> e006 via custom Arav A009) keeps a switch for each form as the stock one does
 * (#3324, crow-landing-autocast.j): the first takeoff finds the crow's default on, the first landing of a unit made as
 * a crow finds the druid's off. The silent takeoff this test asked for with Reec is 1.29.2's without it. */
TEST(wc3_custom_unit_skills, custom_talon_keeps_an_autocast_for_each_form) {
    static char const abil_slk[] =
        "ID;PWXL;N;E\nB;X5;Y4;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\nC;X5;K\"UnitID1\"\n"
        "C;X1;Y2;K\"A009\"\nC;X2;K\"Arav\"\nC;X3;K1\nC;X4;K\"e005\"\nC;X5;K\"e006\"\n"
        "C;X1;Y3;K\"Afae\"\nC;X2;K\"Afae\"\nC;X3;K1\nC;X4;K4\nC;X5;K\"\"\n"
        "C;X1;Y4;K\"Afa2\"\nC;X2;K\"Afae\"\nC;X3;K1\nC;X4;K4\nC;X5;K\"\"\nE\n";
    static char const uabil_slk[] =
        "ID;PWXL;N;E\nB;X3;Y3;D0\n"
        "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"auto\"\nC;X3;K\"abilList\"\n"
        "C;X1;Y2;K\"e005\"\nC;X2;K\"Afae\"\nC;X3;K\"A009,Afae\"\n"
        "C;X1;Y3;K\"e006\"\nC;X2;K\"Afae\"\nC;X3;K\"A009,Afa2\"\nE\n";

    reset_entities();
    setup_test_world();
    level.time = 1000;
    slkTestData_t *ab = parse_slk_string(abil_slk), *ua = parse_slk_string(uabil_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab);
    slkTestData_t *old_ua = G_SetSLKRows("UnitAbilities", ua);
    T_ASSERT(G_TestPushAbilityConfig(
        "[Afae]\nOrder=faeriefire\nOrderon=faeriefireon\nOrderoff=faeriefireoff\n"
        "[Afa2]\nOrder=faeriefire\nOrderon=faeriefireon\nOrderoff=faeriefireoff\n"));

    gameClient_t *owner = G_GetPlayerClientByNumber(0);
    int32_t prev_reec = G_GetPlayerTechResearchedLevel(owner, CUS('R','e','e','c'));
    G_SetPlayerTechResearched(owner, CUS('R','e','e','c'), 1);

    edict_t *crow = cus_spawn_unit(CUS('e','0','0','6'), 0, 0.0f, 0.0f);
    G_SetUnitAutocast(crow, CUS('A','f','a','2'), false);
    uint32_t const before = level.events.write;
    G_ApplyFormAutocast(crow, CUS('e','0','0','5'));
    T_ASSERT(G_UnitAutocastIsOn(crow, CUS('A','f','a','2')));
    T_ASSERT(level.events.write > before);

    edict_t *druid = cus_spawn_unit(CUS('e','0','0','5'), 0, 100.0f, 0.0f);
    uint32_t const before_land = level.events.write;
    G_ApplyFormAutocast(druid, CUS('e','0','0','6'));
    T_ASSERT(!G_UnitAutocastIsOn(druid, CUS('A','f','a','e')));
    T_EQ(level.events.write, before_land);

    G_SetPlayerTechResearched(owner, CUS('R','e','e','c'), prev_reec);

    G_TestPopAbilityConfig();
    G_SetSLKRows("UnitAbilities", old_ua); free_slk_rows(ua);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab);
    reset_entities();
}

/* Custom Town Hall repair/construction completion resumes gold mining based on
 * gold-return capability (Argl/Argd), not hardcoded htow (retail 1.29.2). */
TEST(wc3_custom_unit_skills, custom_town_hall_repair_completion_resumes_harvest) {
    static char const abil_slk[] =
        "ID;PWXL;N;E\nB;X9;Y3;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\n"
        "C;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\nC;X7;K\"DataE1\"\nC;X8;K\"Rng1\"\nC;X9;K\"targs1\"\n"
        "C;X1;Y2;K\"Ahrp\"\nC;X2;K\"Arep\"\nC;X3;K0.35\nC;X4;K1.5\nC;X5;K0\nC;X6;K0.15\nC;X7;K0\nC;X8;K50\nC;X9;K\"ground,structure,friend,mechanical,nonancient\"\n"
        "C;X1;Y3;K\"Ahar\"\nC;X2;K\"Ahar\"\nC;X3;K10\nC;X4;K1\nC;X5;K10\nC;X6;K1\nC;X7;K0\nC;X8;K128\nC;X9;K\"tree,alive\"\nE\n";
    static char const uabil_slk[] =
        "ID;PWXL;N;E\nB;X2;Y4;D0\n"
        "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
        "C;X1;Y2;K\"h004\"\nC;X2;K\"Abdl,Argl\"\n"
        "C;X1;Y3;K\"h005\"\nC;X2;K\"Abdl,Argl\"\n"
        "C;X1;Y4;K\"h006\"\nC;X2;K\"Abdl\"\nE\n";
    static char const ubal_slk[] =
        "ID;PWXL;N;E\nB;X6;Y5;D0\n"
        "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"HP\"\nC;X3;K\"isbldg\"\nC;X4;K\"type\"\nC;X5;K\"bldtm\"\nC;X6;K\"spd\"\n"
        "C;X1;Y2;K\"h004\"\nC;X2;K100\nC;X3;K1\nC;X4;K\"TownHall,Mechanical\"\nC;X5;K1\n"
        "C;X1;Y3;K\"h005\"\nC;X2;K100\nC;X3;K1\nC;X4;K\"Mechanical\"\nC;X5;K1\n"
        "C;X1;Y4;K\"h006\"\nC;X2;K100\nC;X3;K1\nC;X4;K\"TownHall,Mechanical\"\nC;X5;K1\n"
        "C;X1;Y5;K\"hpea\"\nC;X2;K220\nC;X3;K0\nC;X4;K\"Peon\"\nC;X5;K15\nC;X6;K190\nE\n";

    uint32_t const types[3] = { CUS('h','0','0','4'), CUS('h','0','0','5'), CUS('h','0','0','6') };
    bool const expect_harvest[3] = { true, true, false };

    FOR_LOOP(i, 3) {
        reset_entities();
        setup_test_world();
        level.time = 1000;
        slkTestData_t *ab = parse_slk_string(abil_slk);
        slkTestData_t *ua = parse_slk_string(uabil_slk), *ub = parse_slk_string(ubal_slk);
        slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab);
        slkTestData_t *old_ua = G_SetSLKRows("UnitAbilities", ua);
        slkTestData_t *old_ub = G_SetSLKRows("UnitBalance", ub);

        static UnitAbilities_t const mine_ab = { .abilList = "Agld" };
        static UnitAbilities_t const pea_ab = { .abilList = "Ahar,Ahrp" };
        edict_t *mine = cus_spawn_unit(CUS('n','g','o','l'), PLAYER_NEUTRAL_PASSIVE, 256.0f, 0.0f);
        mine->data.UnitAbilities = &mine_ab;
        mine->resources = 12500;
        mine->targtype = TARG_STRUCTURE;
        edict_t *hall = cus_spawn_unit(types[i], 0, 0.0f, 0.0f);
        hall->health.max_value = 100.0f;
        hall->health.value = 99.0f;
        hall->targtype = TARG_STRUCTURE;
        edict_t *peasant = cus_spawn_unit(CUS('h','p','e','a'), 0, 32.0f, 0.0f);
        peasant->data.UnitAbilities = &pea_ab;
        peasant->unitinfo.MoveSpeed = 190.0f;
        peasant->collision = 16.0f;
        peasant->movetype = MOVETYPE_STEP;
        T_ASSERT(G_IssueUnitTargetOrder(peasant, "repair", hall, false, 0));
        cus_run_frames(40);
        T_FEQ(hall->health.value, hall->health.max_value, 0.5f);
        T_EQ(peasant->goalentity == mine, expect_harvest[i]);

        G_SetSLKRows("UnitBalance", old_ub); free_slk_rows(ub);
        G_SetSLKRows("UnitAbilities", old_ua); free_slk_rows(ua);
        G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab);
    }
    reset_entities();
}

/* Custom Dreadlord Inferno (A010 based on AUin) prepares its pending custom Infernal
 * before landing and attributes blast damage/stun to it; custom Blizzard (A012 based
 * on AHbz) inherits Dur interval fallback via G_AbilityCode. */
TEST(wc3_custom_unit_skills, custom_inferno_and_custom_blizzard_use_base_code) {
    static char const abil_slk[] =
        "ID;PWXL;N;E\nB;X13;Y3;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\n"
        "C;X5;K\"DataB1\"\nC;X6;K\"DataC1\"\nC;X7;K\"DataF1\"\nC;X8;K\"Area1\"\n"
        "C;X9;K\"Dur1\"\nC;X10;K\"HeroDur1\"\nC;X11;K\"Cast1\"\nC;X12;K\"UnitID1\"\nC;X13;K\"targs1\"\n"
        "C;X1;Y2;K\"A010\"\nC;X2;K\"AUin\"\nC;X3;K1\nC;X4;K50\nC;X5;K180\nC;X6;K1.0\n"
        "C;X7;K0\nC;X8;K250\nC;X9;K4\nC;X10;K2\nC;X11;K0\nC;X12;K\"n004\"\nC;X13;K\"ground,enemy\"\n"
        "C;X1;Y3;K\"A012\"\nC;X2;K\"AHbz\"\nC;X3;K1\nC;X4;K3\nC;X5;K30\nC;X6;K4\n"
        "C;X7;K150\nC;X8;K200\nC;X9;K1.0\nC;X10;K1.0\nC;X11;K0\nC;X12;K\"\"\nC;X13;K\"ground,enemy\"\nE\n";

    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    slkTestData_t *ab = parse_slk_string(abil_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab);

    edict_t *caster = cus_spawn_unit(CUS('U','d','r','e'), 0, 0.0f, 0.0f);
    edict_t *enemy = cus_spawn_unit(CUS('h','f','o','o'), 1, 200.0f, 0.0f);
    vec2_t pt = { 260.0f, 0.0f };

    S_InfernoLand(caster, CUS('A','0','1','0'), 1, &pt);
    /* Pending custom Infernal n004 must already exist before the 1.0 s delay expires. */
    edict_t *pending = NULL;
    FILTER_EDICTS(u, u->inuse && u->class_id == CUS('n','0','0','4') && u->owner == caster)
        pending = u;
    T_NOT_NULL(pending);
    if (pending) {
        pending->health.value = pending->health.max_value = 1500.0f;
        T_ASSERT(pending->s.renderfx & RF_HIDDEN);
    }
    level.time += 1100;
    cus_run_frames(2);
    if (pending) T_ASSERT(!(pending->s.renderfx & RF_HIDDEN));
    heroabilitystatus_t const *stun = unit_findstatus(enemy, CUS('B','s','t','u'));
    T_NOT_NULL(stun);
    if (stun) T_EQ(stun->source_ability, CUS('A','0','1','0'));

    /* Custom Blizzard A012 with Cast1=0, Dur1=1.0 must inherit wave_interval = 1.0 s. */
    edict_t *mage = cus_spawn_unit(CUS('H','a','m','g'), 0, 0.0f, 200.0f);
    mage->unit_state->ranks[0] = MAKE(heroability_t, .code = CUS('A','0','1','2'), .level = 1);
    T_ASSERT(S_CastPointTargetSpell(mage, CUS('A','0','1','2'), &pt));
    edict_t *bz_thinker = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == CUS('A','0','1','2') && S_SpellChannelOwner(ent) == mage)
        bz_thinker = ent;
    T_NOT_NULL(bz_thinker);
    if (bz_thinker) T_FEQ(bz_thinker->wait, 1.0f, 0.01f);

    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab);
    reset_entities();
}

/* Ancestral Spirit (Aast) uses UNIT_TYPE_TAUREN classification (retail 1.29.2),
 * not hardcoded otau/ospm/ospw class_id. */
TEST(wc3_custom_unit_skills, ancestral_spirit_uses_tauren_classification) {
    static char const abil_slk[] =
        "ID;PWXL;N;E\nB;X8;Y2;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\n"
        "C;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\nC;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\n"
        "C;X1;Y2;K\"Aast\"\nC;X2;K\"Aast\"\nC;X3;K\"ground,player,dead\"\nC;X4;K250\n"
        "C;X5;K30\nC;X6;K350\nC;X7;K1.0\nC;X8;K0.25\nE\n";
    static UnitAbilities_t const walker_ab = { .abilList = "Aast" };
    static UnitData_t const corpse_data = { .deathType = 3 };
    static UnitBalance_t const tauren_bal = { .foodUsed = 2, .type = "Tauren" };
    static UnitBalance_t const plain_bal = { .foodUsed = 5, .type = "" };

    reset_entities();
    setup_test_world();
    level.time = 1000;
    slkTestData_t *ab = parse_slk_string(abil_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab);
    gameClient_t *owner = G_GetPlayerClientByNumber(0);
    int32_t prev_rowt = G_GetPlayerTechResearchedLevel(owner, CUS('R','o','w','t'));
    G_SetPlayerTechResearched(owner, CUS('R','o','w','t'), 2);
    owner->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;

    edict_t *walker = cus_spawn_unit(CUS('o','s','p','m'), 0, 0.0f, 0.0f);
    walker->data.UnitAbilities = &walker_ab;

    /* Closer otau with Tauren classification cleared must be refused. */
    edict_t *stripped = cus_spawn_unit(CUS('o','t','a','u'), 0, 50.0f, 0.0f);
    stripped->data.UnitData = &corpse_data;
    stripped->data.UnitBalance = &plain_bal;
    unit_die(stripped, walker);

    /* Custom Footman with Tauren classification must be selected. */
    edict_t *custom_tauren = cus_spawn_unit(CUS('o','0','0','1'), 0, 120.0f, 0.0f);
    custom_tauren->data.UnitData = &corpse_data;
    custom_tauren->data.UnitBalance = &tauren_bal;
    unit_die(custom_tauren, walker);

    abilityitem_t item = S_AbilityItem(CUS('A','a','s','t'));
    T_EQ(S_AncestralSpiritTarget(walker, &item, false), custom_tauren);

    G_SetPlayerTechResearched(owner, CUS('R','o','w','t'), prev_rowt);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab);
    reset_entities();
}

/* Swept siblings: custom Burrow (Abur), Bear Form (Abrf) + Bear Roar (Ara2),
 * and Spirit Walker Form (Acpf) resolve endpoints from DataA1/UnitID1. */
TEST(wc3_custom_unit_skills, custom_morph_siblings_burrow_bear_and_walker) {
    static char const abil_slk[] =
        "ID;PWXL;N;E\nB;X10;Y5;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"checkDep\"\n"
        "C;X5;K\"DataA1\"\nC;X6;K\"UnitID1\"\nC;X7;K\"Dur1\"\nC;X8;K\"Cool1\"\nC;X9;K\"Area1\"\nC;X10;K\"BuffID1\"\n"
        "C;X1;Y2;K\"A006\"\nC;X2;K\"Abur\"\nC;X3;K1\nC;X4;K0\nC;X5;K\"u001\"\nC;X6;K\"u002\"\nC;X7;K0\nC;X8;K0\nC;X9;K0\nC;X10;K\"\"\n"
        "C;X1;Y3;K\"A007\"\nC;X2;K\"Abrf\"\nC;X3;K1\nC;X4;K0\nC;X5;K\"e003\"\nC;X6;K\"e004\"\nC;X7;K0\nC;X8;K0\nC;X9;K0\nC;X10;K\"\"\n"
        "C;X1;Y4;K\"A008\"\nC;X2;K\"Acpf\"\nC;X3;K1\nC;X4;K0\nC;X5;K\"o003\"\nC;X6;K\"o004\"\nC;X7;K0\nC;X8;K0\nC;X9;K0\nC;X10;K\"\"\n"
        "C;X1;Y5;K\"Ara2\"\nC;X2;K\"Aroa\"\nC;X3;K1\nC;X4;K1\nC;X5;K0.25\nC;X6;K\"\"\nC;X7;K45\nC;X8;K0\nC;X9;K500\nC;X10;K\"Broa\"\nE\n";
    static char const upg_slk[] =
        "ID;PWXL;N;E\nB;X2;Y2;D0\nC;X1;Y1;K\"alias\"\nC;X2;K\"maxlevel\"\nC;X1;Y2;K\"Reeb\"\nC;X2;K1\nE\n";
    static char const uabil_slk[] =
        "ID;PWXL;N;E\nB;X2;Y7;D0\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
        "C;X1;Y2;K\"u001\"\nC;X2;K\"A006\"\nC;X1;Y3;K\"u002\"\nC;X2;K\"A006\"\n"
        "C;X1;Y4;K\"e003\"\nC;X2;K\"A007\"\nC;X1;Y5;K\"e004\"\nC;X2;K\"A007,Ara2\"\n"
        "C;X1;Y6;K\"o003\"\nC;X2;K\"A008\"\nC;X1;Y7;K\"o004\"\nC;X2;K\"A008\"\nE\n";
    static char const ubal_slk[] =
        "ID;PWXL;N;E\nB;X2;Y7;D0\nC;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"HP\"\n"
        "C;X1;Y2;K\"u001\"\nC;X2;K500\nC;X1;Y3;K\"u002\"\nC;X2;K500\n"
        "C;X1;Y4;K\"e003\"\nC;X2;K500\nC;X1;Y5;K\"e004\"\nC;X2;K500\n"
        "C;X1;Y6;K\"o003\"\nC;X2;K500\nC;X1;Y7;K\"o004\"\nC;X2;K500\nE\n";
    static char const uui_slk[] =
        "ID;PWXL;N;E\nB;X2;Y7;D0\nC;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\n"
        "C;X1;Y2;K\"u001\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
        "C;X1;Y3;K\"u002\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
        "C;X1;Y4;K\"e003\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
        "C;X1;Y5;K\"e004\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
        "C;X1;Y6;K\"o003\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
        "C;X1;Y7;K\"o004\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\nE\n";
    static char const abil_cfg[] =
        "[A006]\nOrder=burrow\nUnorder=unburrow\n[A007]\nOrder=bearform\nUnorder=unbearform\n"
        "[A008]\nOrder=corporealform\nUnorder=uncorporealform\n[Ara2]\nRequires=Reeb\n";

    reset_entities();
    setup_test_world();
    level.time = 1000;
    slkTestData_t *ab = parse_slk_string(abil_slk), *up = parse_slk_string(upg_slk);
    slkTestData_t *ua = parse_slk_string(uabil_slk), *ub = parse_slk_string(ubal_slk);
    slkTestData_t *uu = parse_slk_string(uui_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab), *old_up = G_SetSLKRows("UpgradeData", up);
    slkTestData_t *old_ua = G_SetSLKRows("UnitAbilities", ua), *old_ub = G_SetSLKRows("UnitBalance", ub);
    slkTestData_t *old_uu = G_SetSLKRows("UnitUI", uu);
    T_ASSERT(G_TestPushAbilityConfig(abil_cfg));

    gameClient_t *owner = G_GetPlayerClientByNumber(0);
    int32_t prev_reeb = G_GetPlayerTechResearchedLevel(owner, CUS('R','e','e','b'));
    G_SetPlayerTechResearched(owner, CUS('R','e','e','b'), 0);

    edict_t *fiend = cus_spawn_unit(CUS('u','0','0','1'), 0, 0.0f, 0.0f);
    T_ASSERT(S_CastNoTargetSpell(fiend, CUS('A','0','0','6')));
    T_EQ(fiend->class_id, CUS('u','0','0','2'));
    T_ASSERT(fiend->runtime.flags & UNIT_BALANCE_PERMANENT_INVISIBLE);
    T_ASSERT(S_CastNoTargetSpell(fiend, CUS('A','0','0','6')));
    T_EQ(fiend->class_id, CUS('u','0','0','1'));

    edict_t *druid = cus_spawn_unit(CUS('e','0','0','3'), 0, 100.0f, 0.0f);
    T_ASSERT(S_CastNoTargetSpell(druid, CUS('A','0','0','7')));
    T_EQ(druid->class_id, CUS('e','0','0','4'));
    abilityitem_t roar_item = S_AbilityItem(CUS('A','r','a','2'));
    abilityCall_t roar_call = MAKE(abilityCall_t, .item = &roar_item);
    T_ASSERT(!S_AbilityMessage(druid, A_EXECUTE, &roar_call));
    T_NULL(unit_findstatus(druid, CUS('B','r','o','a')));
    G_SetPlayerTechResearched(owner, CUS('R','e','e','b'), 1);
    T_ASSERT(S_AbilityMessage(druid, A_EXECUTE, &roar_call));
    T_NOT_NULL(unit_findstatus(druid, CUS('B','r','o','a')));
    T_ASSERT(S_CastNoTargetSpell(druid, CUS('A','0','0','7')));
    T_EQ(druid->class_id, CUS('e','0','0','3'));

    edict_t *walker = cus_spawn_unit(CUS('o','0','0','3'), 0, 200.0f, 0.0f);
    T_ASSERT(S_CastNoTargetSpell(walker, CUS('A','0','0','8')));
    T_EQ(walker->class_id, CUS('o','0','0','4'));
    T_ASSERT(S_CastNoTargetSpell(walker, CUS('A','0','0','8')));
    T_EQ(walker->class_id, CUS('o','0','0','3'));

    G_SetPlayerTechResearched(owner, CUS('R','e','e','b'), prev_reeb);
    G_TestPopAbilityConfig();
    G_SetSLKRows("UnitUI", old_uu); free_slk_rows(uu);
    G_SetSLKRows("UnitBalance", old_ub); free_slk_rows(ub);
    G_SetSLKRows("UnitAbilities", old_ua); free_slk_rows(ua);
    G_SetSLKRows("UpgradeData", old_up); free_slk_rows(up);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab);
    reset_entities();
}

/* Swept siblings: custom Robo-Goblin (ANrg) and custom Demolisher Burning Oil (Abof). */
TEST(wc3_custom_unit_skills, custom_tinker_robogoblin_and_burning_oil) {
    static char const abil_slk[] =
        "ID;PWXL;N;E\nB;X10;Y4;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"checkDep\"\n"
        "C;X5;K\"DataA1\"\nC;X6;K\"UnitID1\"\nC;X7;K\"Dur1\"\nC;X8;K\"DataE1\"\nC;X9;K\"DataF1\"\nC;X10;K\"Cool1\"\n"
        "C;X1;Y2;K\"A011\"\nC;X2;K\"ANrg\"\nC;X3;K1\nC;X4;K0\nC;X5;K\"N001\"\nC;X6;K\"N002\"\nC;X7;K0\nC;X8;K10\nC;X9;K7\nC;X10;K0\n"
        "C;X1;Y3;K\"Abof\"\nC;X2;K\"Abof\"\nC;X3;K1\nC;X4;K1\nC;X5;K6\nC;X6;K\"\"\nC;X7;K2.5\nC;X8;K1\nC;X9;K0\nC;X10;K0\n"
        "C;X1;Y4;K\"A018\"\nC;X2;K\"Abof\"\nC;X3;K1\nC;X4;K0\nC;X5;K6\nC;X6;K\"\"\nC;X7;K2.5\nC;X8;K1\nC;X9;K0\nC;X10;K0\nE\n";
    static char const upg_slk[] =
        "ID;PWXL;N;E\nB;X2;Y2;D0\nC;X1;Y1;K\"alias\"\nC;X2;K\"maxlevel\"\nC;X1;Y2;K\"Robf\"\nC;X2;K1\nE\n";
    static char const uabil_slk[] =
        "ID;PWXL;N;E\nB;X3;Y5;D0\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\nC;X3;K\"heroAbilList\"\n"
        "C;X1;Y2;K\"N001\"\nC;X2;K\"\"\nC;X3;K\"A011\"\nC;X1;Y3;K\"N002\"\nC;X2;K\"\"\nC;X3;K\"A011\"\n"
        "C;X1;Y4;K\"o006\"\nC;X2;K\"Abof\"\nC;X3;K\"\"\nC;X1;Y5;K\"o007\"\nC;X2;K\"A018\"\nC;X3;K\"\"\nE\n";
    static char const ubal_slk[] =
        "ID;PWXL;N;E\nB;X4;Y5;D0\nC;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"HP\"\nC;X3;K\"STR\"\nC;X4;K\"def\"\n"
        "C;X1;Y2;K\"N001\"\nC;X2;K500\nC;X3;K20\nC;X4;K2\nC;X1;Y3;K\"N002\"\nC;X2;K500\nC;X3;K20\nC;X4;K2\n"
        "C;X1;Y4;K\"o006\"\nC;X2;K425\nC;X3;K0\nC;X4;K2\nC;X1;Y5;K\"o007\"\nC;X2;K425\nC;X3;K0\nC;X4;K2\nE\n";
    static char const uui_slk[] =
        "ID;PWXL;N;E\nB;X2;Y5;D0\nC;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\n"
        "C;X1;Y2;K\"N001\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
        "C;X1;Y3;K\"N002\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
        "C;X1;Y4;K\"o006\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\n"
        "C;X1;Y5;K\"o007\"\nC;X2;K\"units\\\\human\\\\Footman\\\\Footman\"\nE\n";
    static char const abil_cfg[] = "[A011]\nOrder=robogoblin\nUnorder=unrobogoblin\n[Abof]\nRequires=Robf\n";

    reset_entities();
    setup_test_world();
    level.time = 1000;
    slkTestData_t *ab = parse_slk_string(abil_slk), *up = parse_slk_string(upg_slk);
    slkTestData_t *ua = parse_slk_string(uabil_slk), *ub = parse_slk_string(ubal_slk);
    slkTestData_t *uu = parse_slk_string(uui_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab), *old_up = G_SetSLKRows("UpgradeData", up);
    slkTestData_t *old_ua = G_SetSLKRows("UnitAbilities", ua), *old_ub = G_SetSLKRows("UnitBalance", ub);
    slkTestData_t *old_uu = G_SetSLKRows("UnitUI", uu);
    T_ASSERT(G_TestPushAbilityConfig(abil_cfg));

    gameClient_t *owner = G_GetPlayerClientByNumber(0);
    int32_t prev_robf = G_GetPlayerTechResearchedLevel(owner, CUS('R','o','b','f'));
    G_SetPlayerTechResearched(owner, CUS('R','o','b','f'), 0);

    edict_t *tinker = cus_spawn_unit(CUS('N','0','0','1'), 0, 0.0f, 0.0f);
    tinker->unit_state->hero.level = 6;
    tinker->unit_state->ranks[0] = MAKE(heroability_t, .code = CUS('A','0','1','1'), .level = 1);
    T_EQ(S_TinkerRoboStrBonus(tinker), 0);
    T_FEQ(S_TinkerRoboArmor(tinker), 0.0f, 0.01f);
    T_ASSERT(S_CastNoTargetSpell(tinker, CUS('A','0','1','1')));
    T_EQ(tinker->class_id, CUS('N','0','0','2'));
    T_EQ(S_TinkerRoboStrBonus(tinker), 10);
    T_FEQ(S_TinkerRoboArmor(tinker), 7.0f, 0.01f);
    S_TinkerBeforeRevive(tinker);
    T_EQ(tinker->class_id, CUS('N','0','0','1'));

    edict_t *cat_gated = cus_spawn_unit(CUS('o','0','0','6'), 0, 100.0f, 0.0f);
    edict_t *cat_free = cus_spawn_unit(CUS('o','0','0','7'), 0, 200.0f, 0.0f);
    T_ASSERT(!S_BurningOilEnabled(cat_gated));
    T_ASSERT(S_BurningOilEnabled(cat_free));
    G_SetPlayerTechResearched(owner, CUS('R','o','b','f'), 1);
    T_ASSERT(S_BurningOilEnabled(cat_gated));

    G_SetPlayerTechResearched(owner, CUS('R','o','b','f'), prev_robf);
    G_TestPopAbilityConfig();
    G_SetSLKRows("UnitUI", old_uu); free_slk_rows(uu);
    G_SetSLKRows("UnitBalance", old_ub); free_slk_rows(ub);
    G_SetSLKRows("UnitAbilities", old_ua); free_slk_rows(ua);
    G_SetSLKRows("UpgradeData", old_up); free_slk_rows(up);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab);
    reset_entities();
}

/* Custom computer Priest (h012) still uses Heal after healoff (retail 1.29.2). */
TEST(wc3_custom_unit_skills, custom_computer_priest_heals_after_healoff) {
    static char const abil_slk[] =
        "ID;PWXL;N;E\nB;X8;Y2;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\n"
        "C;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\nC;X7;K\"Rng1\"\nC;X8;K\"DataA1\"\n"
        "C;X1;Y2;K\"A019\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K\"air,ground,friend,organic,self\"\n"
        "C;X5;K5\nC;X6;K1\nC;X7;K250\nC;X8;K25\nE\n";
    static char const uabil_slk[] =
        "ID;PWXL;N;E\nB;X3;Y2;D0\n"
        "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"auto\"\nC;X3;K\"abilList\"\n"
        "C;X1;Y2;K\"h012\"\nC;X2;K\"A019\"\nC;X3;K\"A019\"\nE\n";

    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeComputer;
    gameClient_t *owner = G_GetPlayerClientByNumber(0);
    int32_t prev_ctrl = owner->jass.controller;
    owner->jass.controller = 1; /* MAP_CONTROL_COMPUTER */
    slkTestData_t *ab = parse_slk_string(abil_slk), *ua = parse_slk_string(uabil_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab);
    slkTestData_t *old_ua = G_SetSLKRows("UnitAbilities", ua);
    T_ASSERT(G_TestPushAbilityConfig("[A019]\nOrder=heal\nOrderon=healon\nOrderoff=healoff\n"));

    edict_t *priest = cus_spawn_unit(CUS('h','0','1','2'), 0, 0.0f, 0.0f);
    edict_t *ally = cus_spawn_unit(CUS('h','f','o','o'), 0, 100.0f, 0.0f);
    ally->health.max_value = 420.0f;
    ally->health.value = 100.0f;
    T_ASSERT(G_IssueImmediateOrderById(priest, G_OrderId("healoff")));
    T_ASSERT(!G_UnitAutocastIsOn(priest, CUS('A','0','1','9')));
    cus_run_frames(15);
    T_ASSERT(ally->health.value > 110.0f);

    owner->jass.controller = prev_ctrl;
    G_TestPopAbilityConfig();
    G_SetSLKRows("UnitAbilities", old_ua); free_slk_rows(ua);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab);
    reset_entities();
}

#endif
