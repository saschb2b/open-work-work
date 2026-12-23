#ifdef BZ_TESTS
/*
 * t_phoenix_fire.c — whom Phoenix Fire shoots and how long its burn keeps it back (#3113).
 *
 * 1.29.2 (tools/parity/probes/phoenix-fire.j): a Phoenix leaves a unit that burns alone, whoever lit it, and shoots it
 * again once the burn is over. A missile already in the air still lands. A unit has one burn, whatever its buff is
 * called, and one that lasts at least as long takes it over. Its first tick falls with the hit, and a Hero burns for Dur,
 * not HeroDur. Here a Phoenix shot the same unit every 0.5 s and each lit a burn of its own.
 */
#include "t_utils.h"
#include "../skills/s_skills.h"

#define PXF_FIRE FS_SLKKey("Apxf")
#define PXF_BURN FS_SLKKey("Bpxf")

/* 20, then 2 a second for 3 s, each 0.5 s. XPxa is a naval map's cannon, whose burn ends as it begins, XPxb a slower one;
 * XPxd burns for 1 a second in 2 s and under another buff. */
static char const pxf_rows[] =
    "ID;PWXL;N;E\nB;X11;Y5;D0\n"
    "C;Y5;X1;K\"XPxb\"\nC;X2;K\"Apxf\"\nC;X3;K1\nC;X4;K\"ground,air,enemy\"\nC;X5;K500\nC;X6;K0.7\n"
    "C;X7;K7\nC;X8;K0\nC;X9;K0.01\nC;X10;K0.01\nC;X11;K\"Bpxf\"\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Area1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"Dur1\"\nC;X10;K\"HeroDur1\"\nC;X11;K\"BuffID1\"\n"
    "C;Y2;X1;K\"Apxf\"\nC;X2;K\"Apxf\"\nC;X3;K1\nC;X4;K\"ground,air,enemy\"\nC;X5;K500\nC;X6;K0.5\n"
    "C;X7;K20\nC;X8;K2\nC;X9;K3\nC;X10;K1\nC;X11;K\"Bpxf\"\n"
    "C;Y3;X1;K\"XPxa\"\nC;X2;K\"Apxf\"\nC;X3;K1\nC;X4;K\"ground,air,enemy\"\nC;X5;K500\nC;X6;K0.5\n"
    "C;X7;K25\nC;X8;K0\nC;X9;K0.01\nC;X10;K0.01\nC;X11;K\"Bpxf\"\n"
    "C;Y4;X1;K\"XPxd\"\nC;X2;K\"Apxf\"\nC;X3;K1\nC;X4;K\"ground,air,enemy\"\nC;X5;K500\nC;X6;K0.5\n"
    "C;X7;K8\nC;X8;K1\nC;X9;K2\nC;X10;K2\nC;X11;K\"Bslo\"\nE\n";

static slkTestData_t *pxf_old, *pxf_new;

static void pxf_begin(void) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    pxf_new = parse_slk_string(pxf_rows), pxf_old = G_SetSLKRows("AbilityData", pxf_new);
}

static void pxf_end(void) {
    reset_entities();
    G_SetSLKRows("AbilityData", pxf_old); free_slk_rows(pxf_new);
}

static edict_t *pxf_unit(uint32_t player, float x, UnitAbilities_t const *skills) {
    edict_t *unit = alloc_test_unit(player ? FS_SLKKey("hfoo") : FS_SLKKey("hphx"), x, 0.0f);
    if (skills) unit->data.UnitAbilities = skills;
    unit->s.player = player, unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = 1000.0f;
    unit->unit_state->armor_value = 0.0f;
    return unit;
}

/* A beat of `bird`'s clock; the missile it sends at `target`, NULL for none. */
static edict_t *pxf_shot(edict_t *bird, edict_t const *target) {
    FILTER_EDICTS(ent, ent->inuse && ent->owner == bird && ent->currentmove && ent->movetype == MOVETYPE_FLYMISSILE)
        G_FreeEdict(ent);
    bird->phoenix_fire_next_ms[0] = level.time;
    S_RunAbilityUpdates(bird);
    FILTER_EDICTS(ent, ent->inuse && ent->owner == bird && ent->movetype == MOVETYPE_FLYMISSILE && ent->goalentity == target)
        return ent;
    return NULL;
}

static void pxf_land(edict_t *missile) { if (missile) missile->currentmove->endfunc(missile); }

static UnitAbilities_t const pxf_bird = { .abilList = "Apxf" }, pxf_cannon = { .abilList = "XPxa" },
                              pxf_weak = { .abilList = "XPxd" };

static uint32_t pxf_burns(edict_t const *unit) {
    uint32_t burns = 0;
    FOR_LOOP(i, MAX_UNIT_STATUSES) burns += unit->unit_state->statuses[i].level != 0;
    return burns;
}

TEST(wc3_phoenix_fire, a_burning_unit_is_left_alone_until_the_burn_ends) {
    pxf_begin();
    edict_t *bird = pxf_unit(0, 0.0f, &pxf_bird), *target = pxf_unit(1, 100.0f, NULL), *late;
    pxf_land(pxf_shot(bird, target));
    T_FEQ(target->health.value, 980.0f, 0.01f);
    unit_updatestatuses(target);
    T_FEQ(target->health.value, 978.0f, 0.01f); /* the first tick with the hit */
    level.time = 2000; unit_updatestatuses(target);
    T_FEQ(target->health.value, 976.0f, 0.01f);
    T_NULL(pxf_shot(bird, target));
    late = pxf_unit(1, 300.0f, NULL); /* one that does not burn is shot at once, also further off */
    T_NOT_NULL(pxf_shot(bird, late));
    G_FreeEdict(late);
    level.time = 3900; unit_updatestatuses(target);
    T_NULL(pxf_shot(bird, target));
    level.time = 4000; unit_updatestatuses(target);
    T_FEQ(target->health.value, 974.0f, 0.01f); /* three ticks in three seconds */
    T_NOT_NULL(pxf_shot(bird, target));
    pxf_end();
}

static uint32_t pxf_missiles(edict_t const *bird) {
    uint32_t count = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->owner == bird && ent->movetype == MOVETYPE_FLYMISSILE) count++;
    return count;
}

/* The clock runs from a cooldown after the ability came and beats whether there is a target or not. */
TEST(wc3_phoenix_fire, the_clock_beats_once_per_cooldown) {
    pxf_begin();
    edict_t *bird = pxf_unit(0, 0.0f, &pxf_bird);
    S_RunAbilityUpdates(bird);
    pxf_unit(1, 100.0f, NULL);
    level.time = 1400; S_RunAbilityUpdates(bird);
    T_EQ(pxf_missiles(bird), 0u);
    level.time = 1500; S_RunAbilityUpdates(bird);
    T_EQ(pxf_missiles(bird), 1u);
    level.time = 2060; S_RunAbilityUpdates(bird); /* a late turn does not shift the beats after it */
    T_EQ(pxf_missiles(bird), 2u);
    level.time = 2500; S_RunAbilityUpdates(bird);
    T_EQ(pxf_missiles(bird), 3u);
    level.time = 9000; S_RunAbilityUpdates(bird); /* beats lost while it was stunned are not made up for */
    level.time = 9100; S_RunAbilityUpdates(bird);
    T_EQ(pxf_missiles(bird), 4u);
    pxf_end();
}

TEST(wc3_phoenix_fire, two_phoenixes_share_one_burn) {
    pxf_begin();
    edict_t *bird = pxf_unit(0, 0.0f, &pxf_bird), *mate = pxf_unit(0, 50.0f, &pxf_bird), *target = pxf_unit(1, 100.0f, NULL);
    edict_t *first = pxf_shot(bird, target), *second = pxf_shot(mate, target);
    T_ASSERT(first && second);
    pxf_land(first);
    level.time = 1200; unit_updatestatuses(target);
    pxf_land(second); /* was in the air: it lands, renews the burn and makes it its own, and the tick stays where it was */
    T_FEQ(target->health.value, 958.0f, 0.01f);
    T_EQ(pxf_burns(target), 1u);
    T_ASSERT(S_SpellStatusSource(unit_findstatus(target, PXF_BURN)) == mate);
    level.time = 2000; unit_updatestatuses(target);
    T_FEQ(target->health.value, 956.0f, 0.01f);
    T_NULL(pxf_shot(bird, target));
    T_NULL(pxf_shot(mate, target));
    level.time = 4100; unit_updatestatuses(target);
    T_NULL(pxf_shot(bird, target)); /* the renewed burn runs to 4.2 s */
    level.time = 4200; unit_updatestatuses(target);
    T_NOT_NULL(pxf_shot(bird, target));
    pxf_end();
}

TEST(wc3_phoenix_fire, the_burn_that_lasts_longer_stays) {
    FOR_LOOP(weak_first, 2) {
        pxf_begin();
        edict_t *bird = pxf_unit(0, 0.0f, &pxf_bird), *weak = pxf_unit(0, 50.0f, &pxf_weak), *target = pxf_unit(1, 100.0f, NULL);
        edict_t *first = pxf_shot(weak_first ? weak : bird, target), *second = pxf_shot(weak_first ? bird : weak, target);
        T_ASSERT(first && second);
        pxf_land(first);
        level.time = 1200; unit_updatestatuses(target);
        pxf_land(second);
        float const life = target->health.value;
        T_EQ(pxf_burns(target), 1u);
        T_NOT_NULL(unit_findstatus(target, PXF_BURN));
        level.time = 2000; unit_updatestatuses(target);
        T_FEQ(life - target->health.value, 2.0f, 0.01f); /* the stronger one's tick alone, when the first was due */
        level.time = 3500; unit_updatestatuses(target);
        T_NULL(pxf_shot(weak, target)); /* its own burn would have been over by now */
        pxf_end();
    }
}

TEST(wc3_phoenix_fire, a_hero_burns_as_long_as_anyone) {
    pxf_begin();
    edict_t *bird = pxf_unit(0, 0.0f, &pxf_bird), *hero = pxf_unit(1, 100.0f, NULL);
    hero->class_id = FS_SLKKey("Hpal");
    T_ASSERT(G_UnitIsHero(hero));
    pxf_land(pxf_shot(bird, hero));
    level.time = 3900; unit_updatestatuses(hero); /* Dur 3, HeroDur 1 */
    T_NOT_NULL(unit_findstatus(hero, PXF_BURN));
    level.time = 4000; unit_updatestatuses(hero);
    T_NULL(unit_findstatus(hero, PXF_BURN));
    pxf_end();
}

TEST(wc3_phoenix_fire, a_dispelled_unit_is_shot_at_once) {
    pxf_begin();
    edict_t *bird = pxf_unit(0, 0.0f, &pxf_bird), *target = pxf_unit(1, 100.0f, NULL);
    pxf_land(pxf_shot(bird, target));
    level.time = 1500;
    T_NULL(pxf_shot(bird, target));
    unit_removestatus(target, unit_findstatus(target, PXF_BURN), STATUS_REMOVE_DISPEL);
    T_NOT_NULL(pxf_shot(bird, target));
    pxf_end();
}

/* The burn of 0.01 s a naval map gives its cannons is over before the next shot, in the frame it was lit too. */
TEST(wc3_phoenix_fire, a_cannons_spark_keeps_no_shot_back) {
    pxf_begin();
    edict_t *ship = pxf_unit(0, 0.0f, &pxf_cannon), *mate = pxf_unit(0, 50.0f, &pxf_cannon), *target = pxf_unit(1, 100.0f, NULL);
    pxf_land(pxf_shot(ship, target));
    T_NOT_NULL(pxf_shot(mate, target));
    level.time = 1500; unit_updatestatuses(target);
    T_NOT_NULL(pxf_shot(ship, target));
    pxf_end();
}

/* #3191, "two cannons": each form of a unit's own beats once per its own cooldown, one its type lists or one a script
 * added. They shared one clock, so only the first ever fired. */
TEST(wc3_phoenix_fire, every_cannon_of_a_unit_has_its_clock) {
    static UnitAbilities_t const pair = { .abilList = "XPxa,XPxb" };
    FOR_LOOP(added, 2) {
        pxf_begin();
        edict_t *ship = pxf_unit(0, 0.0f, added ? &pxf_cannon : &pair);
        if (added) ship->unit_state->overrides.added[0] = FS_SLKKey("XPxb"), ARRAY_COUNT(ship->unit_state->overrides.added) = 1;
        pxf_unit(1, 100.0f, NULL);
        uint32_t shots[2] = { 0 };
        for (uint32_t ms = 0; ms <= 2100; ms += FRAMETIME, level.time += FRAMETIME) {
            S_RunAbilityUpdates(ship);
            FILTER_EDICTS(ent, ent->inuse && ent->owner == ship && ent->movetype == MOVETYPE_FLYMISSILE) {
                shots[ent->class_id == FS_SLKKey("XPxb")]++;
                G_FreeEdict(ent);
            }
        }
        T_EQ(shots[0], 4u); /* each 0.5 s */
        T_EQ(shots[1], 3u); /* each 0.7 s */
        pxf_end();
    }
}
#endif
