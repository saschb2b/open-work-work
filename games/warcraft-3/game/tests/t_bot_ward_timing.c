#ifdef BZ_TESTS

/* Issue #580: when a computer Hero places its Healing Wards. 1.29.2 measured with build/retail hwd1-hwd4.j (eight
 * computer Paladins of 1000 life with the item, each fighting a Footman of 20000 life, life held at 300 to 780; three
 * identical runs): every use fell on a whole multiple of 3 s since the item had come into the pack (ai-item-rules.j,
 * #1651; those had theirs from the map's start), whatever the AI's own start; none while the Hero's order was a move;
 * none while a live ward of its player stood in reach or the Hero still had the ward's Boar; a Hero that stood still
 * placed one every 33 s (the 30 s ward, its Boar's last 4 s instance, the next 3 s point).
 * Each test drives the ordinary thinkers and the bots' own frame entry; no test calls the ward policy itself. */

#include "t_utils.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);

enum {
    BWT_HERO = MAKEFOURCC('H','p','a','l'),
    BWT_FOE = MAKEFOURCC('n','o','g','r'),
    BWT_BOT = 2,     // player slot of the computer player whose script runs
    BWT_ENEMY = 1,   // player slot hostile to it
    BWT_LIFE = 1000, // hit points; every unit's maximum, as the measured Paladins'
    BWT_GRID = 30,   // frames; the 3 s after which, counted from the item's arrival, the measured wards went down
    BWT_GIVEN = 25,  // frame of game time at which most of the items here arrive
};

/* AIhw and Aoar as 1.29.2's AbilityData.slk has them, except the ward's unit: a Footman, a unit type the fixture data
 * has (it has no ohwd), which UnitAbilities below gives the ward's Aoar (Area 500, 2% a second, BuffID Boar). */
static char const bwt_ability_slk[] =
    "ID;PWXL;N;E\nB;X15;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cool1\"\nC;X5;K\"Rng1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"Dur1\"\nC;X8;K\"HeroDur1\"\nC;X9;K\"BuffID1\"\nC;X10;K\"UnitID1\"\nC;X11;K\"DataB1\"\nC;X12;K\"DataC1\"\n"
    "C;X13;K\"DataD1\"\nC;X14;K\"DataE1\"\nC;X15;K\"Area1\"\n"
    "C;X1;Y2;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K\"_\"\nC;X6;K6\nC;X11;K0\nC;X12;K1\nC;X13;K1\nC;X14;K1\n"
    "C;X1;Y3;K\"AIhw\"\nC;X2;K\"Ahwd\"\nC;X3;K\"_\"\nC;X4;K0\nC;X5;K500\nC;X7;K30\nC;X8;K30\nC;X9;K\"Bhwd\"\n"
    "C;X10;K\"hfoo\"\n"
    "C;X1;Y4;K\"Aoar\"\nC;X2;K\"Aoar\"\nC;X3;K\"ground,air,organic,vuln,invu,friend,neutral\"\nC;X6;K0.02\n"
    "C;X9;K\"Boar\"\nC;X11;K1\nC;X15;K500\n"
    "E\n";

static char const bwt_unit_slk[] =
    "ID;PWXL;N;E\nB;X3;Y2;D0\n"
    "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"auto\"\nC;X3;K\"abilList\"\n"
    "C;X1;Y2;K\"hfoo\"\nC;X2;K\"_\"\nC;X3;K\"Aoar\"\n"
    "E\n";

/* Healing Wards as ItemData.slk has them: three charges, cooldown group Ahwd. */
static ItemData_t bwt_wards = { .abilList = "AIhw", .cooldownID = "Ahwd", .uses = 3, .usable = true, .perishable = true };

static UnitWeapons_t const bwt_weapons = { .attacksEnabled = 1 };

/* The swapped-in tables of one test and what they replaced. */
typedef struct { slkTestData_t *abil, *units, *old_abil, *old_units; } bwtFix_t;

/* The world at `frame` of game time (level.time follows it as in a game started at 0). */
static bwtFix_t bwt_install(uint32_t frame) {
    bwtFix_t f = { parse_slk_string(bwt_ability_slk), parse_slk_string(bwt_unit_slk) };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    info = (mapInfo_t *)level.mapinfo; /* players in the game, so that they are each other's enemies */
    info->players[BWT_ENEMY].playerType = kPlayerTypeHuman;
    info->players[BWT_BOT].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    f.old_abil = G_SetSLKRows("AbilityData", f.abil);
    f.old_units = G_SetSLKRows("UnitAbilities", f.units);
    level.framenum = frame;
    level.time = frame * FRAMETIME;
    return f;
}

static void bwt_restore(bwtFix_t f) {
    G_BotStop(BWT_BOT);
    reset_entities();
    G_SetSLKRows("UnitAbilities", f.old_units);
    G_SetSLKRows("AbilityData", f.old_abil);
    free_slk_rows(f.units);
    free_slk_rows(f.abil);
}

/* A live ground unit on the ordinary thinker with a melee attack of 10, which acquires an enemy within 600. */
static edict_t *bwt_unit(uint32_t class_id, float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->spawn_time = level.time;
    unit->health.value = unit->health.max_value = BWT_LIFE;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f; unit->unitinfo.TurnSpeed = 1.0f;
    unit->collision = 16.0f;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = &bwt_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* A computer Paladin at `x` at `life` of its hit points, carrying Healing Wards, with an enemy at its side, whom the look
 * round has to meet before him (t_bot_items_ward.c). */
static edict_t *bwt_hero(float x, float life) {
    static UnitAbilities_t const abilities = { .abilList = "AInv", .heroAbilList = "" };
    static UnitBalance_t const balance = { .strength = 20 };
    edict_t *hero = bwt_unit(BWT_HERO, x, BWT_BOT), *item = alloc_test_unit(MAKEFOURCC('I','0','0','0'), x, 0);
    hero->data.UnitAbilities = &abilities;
    hero->data.UnitBalance = &balance;
    hero->mana.value = hero->mana.max_value = 155;
    hero->health.value = BWT_LIFE * life;
    item->targtype = TARG_ITEM;
    item->movetype = MOVETYPE_NONE;
    item->data.ItemData = &bwt_wards;
    G_AddItem(item);
    G_GetItem(item)->inventory_slot = -1;
    G_GetItem(item)->in_world = true;
    G_GetItem(item)->charges = (uint32_t)bwt_wards.uses;
    gi.LinkEntity(item);
    T_ASSERT(G_AddItemToSlot(hero, item, (uint32_t)G_FindFreeInventorySlot(hero)));
    T_NOT_NULL(bwt_unit(BWT_FOE, x - 90, BWT_ENEMY));
    return hero;
}

/* Charges left on the Healing Wards in `hero`'s pack, 0 once they are used up. */
static uint32_t bwt_left(edict_t *hero) {
    FOR_LOOP(slot, MAX_INVENTORY)
        if (G_InventoryItem(hero, slot)) return G_ItemCharges(G_InventoryItem(hero, slot));
    return 0;
}

/* Has `hero` been ordered to place a ward (its cast under way) since it had `charges`? */
static bool bwt_placing(edict_t *hero, uint32_t charges) {
    return bwt_left(hero) < charges || (hero->currentmove && hero->currentmove->proc == CAbilityHealingWard);
}

/* One game frame through the thinkers and the bots' own frame entry, with `held` heroes kept at `life`, as the probes
 * set their Paladins' life each second against the ward's healing. */
static bool bwt_frame(edict_t **held, uint32_t count, float life) {
    if (!level.bots[BWT_BOT].vm) {
        if (!start_test_computer(BWT_BOT)) return false;
        level.bots[BWT_BOT].flags |= BOT_HEROES_TAKE_ITEM;
    }
    FOR_LOOP(i, count) held[i]->health.value = BWT_LIFE * life;
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
    CM_ProcessPathJobs(65536);
    G_BotRunFrame();
    return level.bots[BWT_BOT].vm && !jass_rterror_pending(level.bots[BWT_BOT].vm);
}

/* Frames until `hero` is ordered to place a ward, at most `limit`; the frame number it was ordered on, or 0. */
static uint32_t bwt_next_use(edict_t *hero, uint32_t limit) {
    uint32_t const charges = bwt_left(hero);
    FOR_LOOP(i, limit) {
        if (!bwt_frame(&hero, 1, 0.5f)) return 0;
        if (bwt_placing(hero, charges)) return level.framenum;
    }
    return 0;
}

/* The live wards of `hero`. */
static edict_t *bwt_ward(edict_t const *hero) {
    FILTER_EDICTS(ward, ward->inuse && ward->owner == hero && ward->summon_ability && !M_IsDead(ward)) return ward;
    return NULL;
}

/* hwd1-4: a Paladin hurt 1.3 s before a 3 s point placed its ward on that point, not when the item policy's scan of
 * once a second came round. The points count from the item's arrival: ours took whole multiples of game time. */
TEST(wc3_bot_ward_timing, ward_goes_down_on_the_three_second_grid) {
    uint32_t const given = BWT_GRID + 13;
    bwtFix_t f = bwt_install(given);
    edict_t *hero = bwt_hero(0, 0.9f);

    FOR_LOOP(i, 17) T_ASSERT(bwt_frame(&hero, 1, 0.9f));
    T_EQ(bwt_next_use(hero, 3 * BWT_GRID), given + BWT_GRID);
    bwt_restore(f);
}

/* hwd1-4: no Paladin placed a ward while its order was a move (the flee legs); at the next point standing it did. */
TEST(wc3_bot_ward_timing, moving_hero_waits_for_the_next_point) {
    bwtFix_t f = bwt_install(BWT_GIVEN);
    edict_t *hero = bwt_hero(0, 0.5f);
    vec2_t const away = { 2000, 0 };

    FOR_LOOP(i, 20) T_ASSERT(bwt_frame(&hero, 1, 0.5f));
    T_ASSERT(unit_affectingcombat(hero) && !bwt_placing(hero, 3));
    T_ASSERT(G_IssuePointOrderById(hero, 851986, &away)); /* move, a second before the point */
    FOR_LOOP(i, 10) T_ASSERT(bwt_frame(&hero, 1, 0.5f));
    FILTER_EDICTS(foe, foe->inuse && foe->s.player == BWT_ENEMY) T_ASSERT(Vector2_distance(&hero->s.origin2, &foe->s.origin2) < 500);
    T_ASSERT(!bwt_placing(hero, 3));
    order_stop(hero);
    T_EQ(bwt_next_use(hero, 2 * BWT_GRID), BWT_GIVEN + 2 * BWT_GRID);
    bwt_restore(f);
}

/* hwd1-4: a live ward of the player in reach held a second Hero's back, wherever the first Hero went; out of its reach
 * the second placed its own at the next point once its Boar ran out. */
TEST(wc3_bot_ward_timing, ward_in_reach_holds_the_next_back) {
    bwtFix_t f = bwt_install(BWT_GIVEN);
    edict_t *first = bwt_hero(0, 0.5f), *second;
    edict_t *both[2] = { first };

    T_EQ(bwt_next_use(first, BWT_GRID), BWT_GIVEN + BWT_GRID);
    FOR_LOOP(i, 10) T_ASSERT(bwt_frame(&first, 1, 0.5f));
    T_NOT_NULL(bwt_ward(first));
    uint32_t const given = level.framenum;
    both[1] = second = bwt_hero(300, 0.5f);
    FOR_LOOP(i, 2 * BWT_GRID) T_ASSERT(bwt_frame(both, 2, 0.5f));
    T_ASSERT(!bwt_placing(second, 3));
    second->s.origin2.x = 1500; /* out of reach; its Boar instance runs 4 s on */
    gi.LinkEntity(second);
    FOR_LOOP(i, 10) T_ASSERT(bwt_frame(both, 2, 0.5f));
    T_ASSERT(S_RegenGridAmount(second, false) > 0.0f); /* Boar */
    T_ASSERT(!bwt_placing(second, 3));
    FOR_LOOP(i, 2 * BWT_GRID) {
        T_ASSERT(bwt_frame(both, 2, 0.5f));
        if (bwt_placing(second, 3)) break;
    }
    T_ASSERT(bwt_placing(second, 3));
    T_EQ((level.framenum - given) % BWT_GRID, 0);
    bwt_restore(f);
}

/* hwd2: Paladin 5 placed nothing at 12 s, 457 from a ward Paladin 1 had placed at that point, before it had Boar:
 * the ward's reach holds it back, not only the buff. */
TEST(wc3_bot_ward_timing, ward_in_reach_holds_back_before_its_boar) {
    bwtFix_t f = bwt_install(BWT_GIVEN);
    edict_t *first = bwt_hero(0, 0.5f), *second = bwt_hero(1500, 0.9f); /* fighting, over the cut */
    edict_t *both[2] = { first, second };

    T_EQ(bwt_next_use(first, BWT_GRID), BWT_GIVEN + BWT_GRID);
    FOR_LOOP(i, BWT_GRID - 1) T_ASSERT(bwt_frame(&first, 1, 0.5f));
    T_NOT_NULL(bwt_ward(first));
    T_ASSERT(unit_affectingcombat(second));
    second->s.origin2.x = 300; /* in reach of the first Hero's ward, under the cut; no check of it has come yet */
    gi.LinkEntity(second);
    T_ASSERT(bwt_frame(both, 2, 0.5f));
    T_EQ(level.framenum, BWT_GIVEN + 2 * BWT_GRID);
    T_EQ(S_RegenGridAmount(second, false), 0.0f);
    T_ASSERT(!bwt_placing(second, 3));
    bwt_restore(f);
}

/* hwd1-4: a Paladin that stood in its ward placed the next 33 s after the first: the ward lives 30 s, its last Boar
 * instance 4 s on, then the next 3 s point. */
TEST(wc3_bot_ward_timing, standing_hero_places_one_every_thirty_three_seconds) {
    bwtFix_t f = bwt_install(BWT_GIVEN);
    edict_t *hero = bwt_hero(0, 0.5f);

    T_EQ(bwt_next_use(hero, BWT_GRID), BWT_GIVEN + BWT_GRID);
    T_EQ(bwt_next_use(hero, 15 * BWT_GRID), BWT_GIVEN + 12 * BWT_GRID);
    bwt_restore(f);
}

#endif
