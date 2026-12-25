/* What a computer's scrolls, wands and stones wait for (#1651, #1652, #1653): an enemy that strikes the carrier or a friend who
 * calls, one that comes near, or the item's own clock. 1.29.2 measured with tools/parity/probes/ai-item-rules.j, whose rounds
 * are named beside the tests (docs/games/warcraft-3/ai-item-rules.md). Ours went over every pack once a second and used
 * whatever suited a fight, for the carrier alone. */
#include "../ai/bot_items.h"
#include "../ai/bot_notice.h"
#include "../g_save.h"

enum {
    ICN_FOOT = MAKEFOURCC('h','f','o','o'),
    ICN_LOOK = 5, // frames between two looks for who has come near
};

static ItemData_t icn_stone = IC_CHARGED("AIin", "AIin", 1);
static ItemData_t icn_image = IC_CHARGED("AIil", "AIil", 3);
static ItemData_t icn_soul = IC_CHARGED("AIso", "AIso", 1);
static ItemData_t icn_negate = IC_CHARGED("AIdi", "AIdi", 3);
static ItemData_t icn_egg = IC_CHARGED("AIfd", "AIfs", 1);
static ItemData_t icn_staff = { .abilList = "ANpr", .cooldownID = "ANpr", .usable = true };
static ItemData_t icn_steal = IC_CHARGED("Aste", "Aste", 3);
static ItemData_t icn_curse = IC_CHARGED("AIdc", "AIdc", 3);
static ItemData_t icn_blood = IC_CHARGED("AIpv", "AIpv", 1);
static ItemData_t icn_night = { .abilList = "AIct", .cooldownID = "AIct", .usable = true };
static ItemData_t icn_cloud = { .abilList = "AIfg", .cooldownID = "Aclf", .usable = true };
static ItemData_t icn_rod = IC_CHARGED("AIco", "AIco", 1);

static icFix_t icn_begin(void) {
    icFix_t f = ic_install();
    game.clients[IC_BOT].jass.ai_difficulty = WC3_AI_DIFFICULTY_NORMAL;
    G_BotNoticeReset();
    return f;
}

static void icn_end(icFix_t f) {
    game.clients[IC_BOT].jass.ai_difficulty = WC3_AI_DIFFICULTY_NEWBIE;
    ic_restore(f);
}

/* One who stands and goes for nobody by itself. */
static edict_t *icn_idle(uint32_t class_id, float x, uint32_t player) {
    edict_t *unit = ic_unit(class_id, x, player);
    unit->runtime.acquisition_range = 0;
    return unit;
}

/* The computer's Paladin at the origin with one item, as quiet. */
static edict_t *icn_carrier(ItemData_t *data, edict_t **item) {
    edict_t *hero = ic_hero(0, IC_BOT, 1.0f);
    hero->runtime.acquisition_range = 0;
    *item = ic_give(hero, data);
    T_NOT_NULL(*item);
    return hero;
}

static edict_t *icn_foe_hero(float x, uint32_t rank) {
    edict_t *foe = ic_hero(x, IC_ENEMY, 1.0f);
    foe->runtime.acquisition_range = 0;
    foe->unit_state->hero.level = rank;
    return foe;
}

static void icn_put(edict_t *unit, float x) {
    unit->s.origin2.x = x;
    gi.LinkEntity(unit);
}

/* guard-alone, guard-friend, guard-friend-850 and guard-friend-1000. */
TEST(wc3_bot_item_notice, protection_is_read_for_a_friend_who_calls) {
    static struct { float at; bool read; } const cases[] = {
        { 0, false },
        { 100, true },
        { 850, true },
        { 1000, false },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        icFix_t f = icn_begin();
        edict_t *scroll, *hero = icn_carrier(&ic_guard, &scroll);
        edict_t *mate = cases[i].at > 0 ? icn_idle(ICN_FOOT, cases[i].at, IC_BOT) : hero;
        edict_t *foe = icn_idle(IC_FOE, cases[i].at + 100, IC_ENEMY);
        T_ASSERT(ic_run(1));
        S_ResolveAttackHit(foe, mate, 10);
        T_EQ(ic_left(hero, scroll), cases[i].read ? 0 : 1);
        icn_end(f);
    }
}

/* beast-three and beast-two: the carrier counts. An enemy close to death is not worth it. */
TEST(wc3_bot_item_notice, the_beast_is_read_for_three_who_fight) {
    static struct { uint32_t mates; float life; bool read; } const cases[] = {
        { 1, 1000, false },
        { 2, 1000, true },
        { 2, 190, false },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        icFix_t f = icn_begin();
        edict_t *hero = ic_hero(0, IC_BOT, 1.0f), *scroll = ic_give(hero, &ic_beast), *mate = NULL;
        FOR_LOOP(n, cases[i].mates) mate = ic_unit(ICN_FOOT, 180.0f + 60.0f * (float)n, IC_BOT);
        ic_unit(IC_FOE, 90, IC_ENEMY)->health.value = cases[i].life;
        FOR_LOOP(n, IC_WAIT) if (ic_left(hero, scroll)) T_ASSERT(ic_run(1));
        T_EQ(ic_left(hero, scroll), cases[i].read ? 0 : 1);
        T_EQ(ic_buffed(mate, MAKEFOURCC('B','r','o','a')), cases[i].read);
        icn_end(f);
    }
}

/* speed-knight and speed-footman. Ours never drank it. */
TEST(wc3_bot_item_notice, a_potion_of_speed_answers_a_faster_foe) {
    FOR_LOOP(faster, 2) {
        icFix_t f = icn_begin();
        edict_t *potion, *hero = icn_carrier(&ic_speed, &potion), *foe = icn_idle(IC_FOE, 90, IC_ENEMY);
        foe->unitinfo.MoveSpeed = hero->unitinfo.MoveSpeed + 80.0f * (float)faster;
        T_ASSERT(ic_run(1));
        S_ResolveAttackHit(foe, hero, 10);
        T_EQ(ic_left(hero, potion), 1 - faster);
        icn_end(f);
    }
}

/* magic-level-three and magic-level-two. Ours never drank it. */
TEST(wc3_bot_item_notice, an_anti_magic_potion_is_for_a_hero_with_spells) {
    static struct { uint32_t rank; float mana; bool image, drunk; } const cases[] = {
        { 3, 60, false, true },
        { 2, 60, false, false },
        { 3, 40, false, false },
        { 3, 60, true, false },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        icFix_t f = icn_begin();
        edict_t *potion, *hero = icn_carrier(&ic_magic, &potion), *foe = icn_foe_hero(90, cases[i].rank);
        foe->mana.value = cases[i].mana;
        if (cases[i].image) foe->aiflags |= AI_ILLUSION;
        T_ASSERT(ic_run(1));
        S_ResolveAttackHit(foe, hero, 10);
        T_EQ(ic_left(hero, potion), cases[i].drunk ? 0 : 1);
        icn_end(f);
    }
}

/* shield-round-friend and shield-knot: the lightning burns three enemies on the ground and no other friend, whoever wears it. */
TEST(wc3_bot_item_notice, a_lightning_shield_goes_where_three_enemies_stand) {
    static struct { float mate; uint32_t foes; bool on_foe, used; } const cases[] = {
        { 340, 3, false, true },
        { 340, 2, false, false },
        { -300, 3, true, true },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        icFix_t f = icn_begin();
        edict_t *wand, *hero = icn_carrier(&ic_shield, &wand), *mate = icn_idle(ICN_FOOT, cases[i].mate, IC_BOT);
        edict_t *foe = icn_idle(IC_FOE, 380, IC_ENEMY); /* the one in the middle */
        icn_idle(IC_FOE, 300, IC_ENEMY);
        if (cases[i].foes > 2) icn_idle(IC_FOE, 460, IC_ENEMY);
        T_ASSERT(ic_run(1));
        S_ResolveAttackHit(foe, mate, 10);
        T_ASSERT(ic_run(10));
        T_EQ(ic_left(hero, wand), cases[i].used ? 1 : 2);
        T_EQ(ic_buffed(cases[i].on_foe ? foe : mate, MAKEFOURCC('B','l','s','h')), cases[i].used);
        icn_end(f);
    }
}

/* wind-stands-650 and wind-hero: nobody has to strike first. The wand reaches 600, its carrier looks 100 farther. */
TEST(wc3_bot_item_notice, the_wand_of_the_wind_takes_who_comes_near) {
    icFix_t f = icn_begin();
    edict_t *wand, *hero = icn_carrier(&ic_wind, &wand);
    T_ASSERT(ic_run(ICN_LOOK));
    edict_t *foe = icn_idle(IC_FOE, 720, IC_ENEMY);
    T_ASSERT(ic_run(2 * ICN_LOOK));
    T_EQ(ic_left(hero, wand), 3);
    T_ASSERT(!G_GetCurrentOrderId(hero));
    icn_put(foe, 712);
    T_ASSERT(ic_spent(hero, wand, 3));
    T_ASSERT(hero->s.origin2.x > 50);
    T_ASSERT(ic_buffed(foe, MAKEFOURCC('B','c','y','c')) || ic_buffed(foe, MAKEFOURCC('B','c','y','2')));
    icn_end(f);
}

TEST(wc3_bot_item_notice, the_wand_of_the_wind_spares_heroes_and_the_weak) {
    icFix_t f = icn_begin();
    edict_t *wand, *hero = icn_carrier(&ic_wind, &wand);
    T_ASSERT(ic_run(ICN_LOOK));
    edict_t *weak = icn_idle(IC_FOE, 300, IC_ENEMY), *rival = icn_foe_hero(400, 1);
    weak->health.value = 400;
    T_ASSERT(ic_run(2 * ICN_LOOK));
    S_ResolveAttackHit(rival, hero, 10);
    S_ResolveAttackHit(weak, hero, 10);
    T_ASSERT(ic_run(ICN_LOOK));
    T_EQ(ic_left(hero, wand), 3);
    weak->health.value = 402;
    S_ResolveAttackHit(weak, hero, 10);
    T_ASSERT(ic_spent(hero, wand, 3));
    icn_end(f);
}

/* inferno-two and inferno-one, and one that runs on is gone as the Infernal lands. */
TEST(wc3_bot_item_notice, an_infernal_falls_on_two_who_stand) {
    static struct { uint32_t stand, walk; bool used; } const cases[] = {
        { 1, 0, false },
        { 1, 1, false },
        { 2, 0, true },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        icFix_t f = icn_begin();
        edict_t *stone, *hero = icn_carrier(&icn_stone, &stone);
        T_ASSERT(ic_run(ICN_LOOK));
        FOR_LOOP(n, cases[i].stand) icn_idle(IC_FOE, 500.0f + 60.0f * (float)n, IC_ENEMY);
        FOR_LOOP(n, cases[i].walk) T_ASSERT(G_IssuePointOrderById(icn_idle(IC_FOE, 440, IC_ENEMY), 851986, &(vec2_t){ 440, 900 }));
        T_ASSERT(ic_run(2 * ICN_LOOK));
        T_EQ(ic_left(hero, stone), cases[i].used ? 0 : 1);
        icn_end(f);
    }
}

/* book-friend-three and book-friend-two: the head count is taken round the one in need, here out of the carrier's own 500. */
TEST(wc3_bot_item_notice, a_figurine_comes_to_a_friends_aid) {
    FOR_LOOP(third, 2) {
        icFix_t f = icn_begin();
        edict_t *egg, *hero = icn_carrier(&icn_egg, &egg), *mate = icn_idle(ICN_FOOT, 700, IC_BOT), *foe = NULL;
        FOR_LOOP(n, 2 + third) foe = icn_idle(IC_FOE, 740.0f + 60.0f * (float)n, IC_ENEMY);
        T_ASSERT(ic_run(1));
        S_ResolveAttackHit(foe, mate, 10);
        T_EQ(ic_left(hero, egg), 1 - third);
        icn_end(f);
    }
}

/* preserve-friend-90 and preserve-friend-200. A Hero is saved earlier. SetGroupsFlee allows the one, SetHeroesFlee the other. */
TEST(wc3_bot_item_notice, the_staff_of_preservation_saves_a_dying_friend) {
    static struct { float life; bool hero; uint32_t flags; bool saved; } const cases[] = {
        { 90, false, BOT_GROUPS_FLEE, true },
        { 200, false, BOT_GROUPS_FLEE, false },
        { 90, false, BOT_HEROES_FLEE, false },
        { 190, true, BOT_HEROES_FLEE, true },
        { 190, true, BOT_GROUPS_FLEE, false },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        icFix_t f = icn_begin();
        edict_t *staff, *hero = icn_carrier(&icn_staff, &staff), *foe = icn_idle(IC_FOE, 400, IC_ENEMY);
        edict_t *hall = ic_hall(-3000, IC_BOT), *mate = cases[i].hero ? ic_hero(300, IC_BOT, 1.0f) : icn_idle(ICN_FOOT, 300, IC_BOT);
        mate->runtime.acquisition_range = 0;
        T_ASSERT(ic_run(1));
        level.bots[IC_BOT].flags = cases[i].flags;
        mate->health.value = cases[i].life + 10;
        S_ResolveAttackHit(foe, mate, 10);
        level.bots[IC_BOT].flags = 0; /* it stays where it is */
        T_ASSERT(ic_run(10));
        T_EQ(Vector2_distance(&mate->s.origin2, &hall->s.origin2) < 500.0f, cases[i].saved);
        T_ASSERT(hero->s.origin2.x > -500);
        icn_end(f);
    }
}

/* steal-mana: nothing of the 50 may be lost. */
TEST(wc3_bot_item_notice, mana_is_stolen_where_it_is_and_fits) {
    static struct { float theirs, missing; bool used; } const cases[] = {
        { 60, 60, true },
        { 40, 60, false },
        { 60, 40, false },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        icFix_t f = icn_begin();
        edict_t *wand, *hero = icn_carrier(&icn_steal, &wand), *foe = icn_idle(IC_FOE, 200, IC_ENEMY);
        foe->mana.max_value = 100, foe->mana.value = cases[i].theirs;
        hero->mana.value = hero->mana.max_value - cases[i].missing;
        T_ASSERT(ic_run(1));
        S_ResolveAttackHit(foe, hero, 10);
        T_ASSERT(ic_run(10));
        T_EQ(ic_left(hero, wand), cases[i].used ? 2 : 3);
        icn_end(f);
    }
}

/* neutralize-slowed and neutralize-nothing. */
TEST(wc3_bot_item_notice, neutralization_needs_something_to_take_away) {
    static uint32_t const sides[] = { 0, WC3_STATUS_BUFF_NEGATIVE, WC3_STATUS_BUFF_POSITIVE };
    FOR_LOOP(i, sizeof(sides) / sizeof(*sides)) {
        icFix_t f = icn_begin();
        edict_t *wand, *hero = icn_carrier(&icn_curse, &wand), *mate = icn_idle(ICN_FOOT, 200, IC_BOT);
        edict_t *foe = icn_idle(IC_FOE, 300, IC_ENEMY), *bearer = sides[i] == WC3_STATUS_BUFF_POSITIVE ? foe : mate;
        if (sides[i]) unit_applystatus(bearer, &(status_application_t){ .buff = "Bslo", .level = 1, .duration = 60, .buff_flags = sides[i] });
        T_ASSERT(ic_run(1));
        S_ResolveAttackHit(foe, mate, 10);
        T_ASSERT(ic_run(20));
        T_EQ(ic_left(hero, wand), sides[i] ? 2 : 3);
        T_ASSERT(!ic_buffed(bearer, MAKEFOURCC('B','s','l','o')));
        icn_end(f);
    }
}

/* negate-summoned and negate-footman, every two seconds since it came into the pack. One whom the 200 damage would kill many
 * times over is not worth a charge. */
TEST(wc3_bot_item_notice, negation_looks_round_for_the_summoned) {
    static struct { bool summoned; float life; bool used; } const cases[] = {
        { false, 1000, false },
        { true, 110, false },
        { true, 130, true },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        icFix_t f = icn_begin();
        T_ASSERT(ic_run(7));
        edict_t *wand, *hero = icn_carrier(&icn_negate, &wand), *foe = icn_idle(IC_FOE, 400, IC_ENEMY);
        foe->health.value = cases[i].life;
        if (cases[i].summoned) foe->script_unit_types |= 1u << WC3_UNIT_TYPE_SUMMONED;
        T_ASSERT(ic_run(19));
        T_EQ(level.bots[IC_BOT].aim_next, 0); /* no order at a target so far */
        T_ASSERT(ic_run(1));
        T_EQ(level.bots[IC_BOT].aim_next, cases[i].used ? level.time + 1000 : 0);
        T_ASSERT(ic_run(10));
        T_EQ(ic_left(hero, wand), cases[i].used ? 2 : 3);
        icn_end(f);
    }
}

/* illusion-hero-900, illusion-hero-1100 and illusion-footman-300, gem-hero-700 and gem-hero-900. Ours used neither (#1653). */
TEST(wc3_bot_item_notice, illusion_and_soul_gem_wait_for_an_enemy_hero) {
    static struct { bool gem, hero; float at; bool used; } const cases[] = {
        { false, true, 900, true },
        { false, true, 1100, false },
        { false, false, 300, false },
        { true, true, 700, true },
        { true, true, 900, false },
        { true, false, 300, false },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        icFix_t f = icn_begin();
        edict_t *item, *hero = icn_carrier(cases[i].gem ? &icn_soul : &icn_image, &item);
        uint32_t const charges = ic_left(hero, item);
        T_ASSERT(ic_run(ICN_LOOK));
        edict_t *foe = cases[i].hero ? icn_foe_hero(cases[i].at, 1) : icn_idle(IC_FOE, cases[i].at, IC_ENEMY);
        T_ASSERT(ic_run(20));
        T_EQ(ic_left(hero, item), charges - cases[i].used);
        if (cases[i].gem) T_EQ((foe->aiflags & AI_SOUL_TRAPPED) != 0, cases[i].used);
        uint32_t images = 0;
        FILTER_EDICTS(image, image->inuse && (image->aiflags & AI_ILLUSION)) images += image->s.player == IC_BOT && image->class_id == IC_HERO;
        T_EQ(images, !cases[i].gem && cases[i].used ? 1 : 0);
        icn_end(f);
    }
}

/* Read in the program alone: a hurt Hero that strikes with its hands, the Night Elves' stone by day, a tower that shoots and
 * a creature worth 350 (twice its gold and its lumber). */
TEST(wc3_bot_item_notice, vampirism_is_for_the_hurt_who_strike) {
    FOR_LOOP(hurt, 2) {
        icFix_t f = icn_begin();
        edict_t *hero = ic_hero(0, IC_BOT, hurt ? 0.9f : 1.0f), *potion = ic_give(hero, &icn_blood);
        edict_t *foe = icn_idle(IC_FOE, 90, IC_ENEMY);
        foe->unit_state->attack1.type = ATK_NONE;
        FOR_LOOP(n, 20) if (S_UnitAttackTarget(hero) != foe) T_ASSERT(ic_run(1));
        T_EQ(S_UnitAttackTarget(hero), foe);
        hero->health.value = hurt ? 900 : IC_LIFE;
        S_ResolveAttackHit(foe, hero, 10);
        T_EQ(ic_left(hero, potion), 1 - hurt);
        icn_end(f);
    }
}

TEST(wc3_bot_item_notice, a_moonstone_turns_the_night_elves_day_to_night) {
    static struct { playerRace_t race; float hour; bool used; } const cases[] = {
        { kPlayerRaceNightElf, 12, true },
        { kPlayerRaceNightElf, 2, false },
        { kPlayerRaceHuman, 12, false },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        icFix_t f = icn_begin();
        edict_t *stone, *hero = icn_carrier(&icn_night, &stone), *foe = icn_idle(IC_FOE, 90, IC_ENEMY);
        playerRace_t const race = game.clients[IC_BOT].ps.race;
        T_ASSERT(ic_run(1));
        game.clients[IC_BOT].ps.race = cases[i].race;
        G_SetTimeOfDay(cases[i].hour);
        G_UpdateTimeOfDay();
        T_EQ(G_IsNight(), cases[i].hour < 6);
        S_ResolveAttackHit(foe, hero, 10);
        T_EQ(!S_SpellCooldownReady(hero, G_ItemCooldownCode(stone, 0)), cases[i].used);
        game.clients[IC_BOT].ps.race = race;
        icn_end(f);
    }
}

TEST(wc3_bot_item_notice, clouds_blind_a_tower_that_shoots) {
    static struct { bool tower, shoots; uint32_t mates; bool used; } const cases[] = {
        { true, true, 1, true },
        { false, true, 1, false },
        { true, false, 1, false },
        { true, true, 0, false },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        icFix_t f = icn_begin();
        edict_t *horn, *hero = icn_carrier(&icn_cloud, &horn), *tower = icn_idle(IC_FOE, 600, IC_ENEMY);
        FOR_LOOP(n, cases[i].mates) icn_idle(ICN_FOOT, -100, IC_BOT);
        if (cases[i].tower) tower->s.flags |= EF_BUILDING, tower->aiflags |= AI_IMMOBILE, tower->movetype = MOVETYPE_NONE;
        if (cases[i].shoots) tower->unit_state->attack1.weapon = WPN_MISSILE, tower->unit_state->attack1.range = 700;
        T_ASSERT(ic_run(1));
        S_ResolveAttackHit(tower, hero, 10);
        T_ASSERT(ic_run(10));
        T_EQ(!S_SpellCooldownReady(hero, G_ItemCooldownCode(horn, 0)), cases[i].used);
        icn_end(f);
    }
}

TEST(wc3_bot_item_notice, a_rod_of_command_takes_a_dear_creature) {
    FOR_LOOP(dear, 2) {
        UnitBalance_t const price = { .goldCost = 120 + 10 * dear, .lumberCost = 95, .speed = 270 };
        icFix_t f = icn_begin();
        edict_t *rod, *hero = icn_carrier(&icn_rod, &rod), *foe = icn_idle(IC_FOE, 300, IC_ENEMY);
        foe->data.UnitBalance = &price;
        T_ASSERT(ic_run(1));
        S_ResolveAttackHit(foe, hero, 10);
        T_ASSERT(ic_run(10));
        T_EQ(ic_left(hero, rod), 1 - dear);
        T_EQ(foe->s.player, dear ? IC_BOT : IC_ENEMY);
        icn_end(f);
    }
}

/* A computer sends one unit a second at a target, an Easy one every three seconds, an Insane one as many as it likes
 * (0xacfa40). Ours sent each carrier at once. */
TEST(wc3_bot_item_notice, one_order_at_a_target_in_a_second) {
    static struct { uint32_t difficulty, pause; } const cases[] = {
        { WC3_AI_DIFFICULTY_NEWBIE, 3000 },
        { WC3_AI_DIFFICULTY_NORMAL, 1000 },
        { WC3_AI_DIFFICULTY_INSANE, 0 },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        icFix_t f = icn_begin();
        edict_t *wand, *hero = icn_carrier(&ic_wind, &wand), *mate = ic_hero(-1500, IC_BOT, 1.0f), *other = ic_give(mate, &ic_wind);
        edict_t *foe = icn_idle(IC_FOE, 300, IC_ENEMY), *rival = icn_idle(IC_FOE, -1200, IC_ENEMY);
        mate->runtime.acquisition_range = 0;
        T_ASSERT(ic_run(1));
        game.clients[IC_BOT].jass.ai_difficulty = cases[i].difficulty;
        S_ResolveAttackHit(foe, hero, 10);
        uint32_t const free = level.time + cases[i].pause;
        T_EQ(level.bots[IC_BOT].aim_next, free);
        while (level.time < free) {
            S_ResolveAttackHit(rival, mate, 1);
            T_EQ(level.bots[IC_BOT].aim_next, free);
            T_ASSERT(ic_run(1));
        }
        S_ResolveAttackHit(rival, mate, 1);
        T_EQ(level.bots[IC_BOT].aim_next, free + cases[i].pause);
        T_ASSERT(ic_spent(hero, wand, 3));
        T_ASSERT(ic_spent(mate, other, 3));
        icn_end(f);
    }
}

/* ai-item-rules.j without its StartMeleeAI: each room that needs no leave of the script's ended as with one. Ours left the
 * packs of such a computer alone. */
TEST(wc3_bot_item_notice, a_computer_without_a_script_uses_them_too) {
    enum { NOBODY, CARRIER, MATE };
    static struct { ItemData_t *data; uint32_t struck; } const cases[] = {
        { &ic_speed, CARRIER }, /* waits for a hit */
        { &ic_guard, MATE }, /* for a friend's call */
        { &icn_negate, NOBODY }, /* for its clock */
        { &ic_wind, NOBODY }, /* for who comes near */
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        icFix_t f = icn_begin();
        edict_t *item, *hero = icn_carrier(cases[i].data, &item), *mate = icn_idle(ICN_FOOT, 100, IC_BOT);
        uint32_t const charges = ic_left(hero, item);
        ic_frames(ICN_LOOK);
        edict_t *foe = icn_idle(IC_FOE, 300, IC_ENEMY);
        foe->unitinfo.MoveSpeed = 350;
        if (cases[i].data == &icn_negate) foe->script_unit_types |= 1u << WC3_UNIT_TYPE_SUMMONED;
        if (cases[i].struck) S_ResolveAttackHit(foe, cases[i].struck == MATE ? mate : hero, 10);
        ic_frames(20);
        T_EQ(ic_left(hero, item), charges - 1);
        T_NULL(level.bots[IC_BOT].vm);
        icn_end(f);
    }
}

/* A new map counts its units from one again. Marks of the one before must not pass for a look at them: its foe would be
 * nobody new. */
TEST(wc3_bot_item_notice, a_new_map_forgets_where_all_stood) {
    uint32_t const serial = level.edict_serial;
    FOR_LOOP(again, 2) {
        level.edict_serial = serial;
        icFix_t f = icn_begin();
        edict_t *wand, *hero = icn_carrier(&icn_image, &wand);
        T_ASSERT(ic_run(ICN_LOOK));
        icn_foe_hero(900, 1);
        T_ASSERT(ic_run(20));
        T_EQ(ic_left(hero, wand), 2);
        icn_end(f);
    }
}

/* Under a move it uses nothing that a notice or a look round offers (0xb4a4a0). What waits for a hit does not ask. */
TEST(wc3_bot_item_notice, a_carrier_on_its_way_uses_only_what_waits_for_a_hit) {
    FOR_LOOP(potion, 2) {
        icFix_t f = icn_begin();
        edict_t *item, *hero = icn_carrier(potion ? &ic_speed : &ic_wind, &item), *foe = icn_idle(IC_FOE, 300, IC_ENEMY);
        uint32_t const charges = ic_left(hero, item);
        foe->unitinfo.MoveSpeed = 350;
        T_ASSERT(ic_run(1));
        level.bots[IC_BOT].flags = 0;
        T_ASSERT(G_IssuePointOrderById(hero, 851986, &(vec2_t){ -900, 0 }));
        T_ASSERT(ic_run(3));
        S_ResolveAttackHit(foe, hero, 10);
        T_EQ(ic_left(hero, item), charges - potion);
        if (!potion) {
            T_ASSERT(ic_run(5));
            T_EQ(G_GetCurrentOrderId(hero), 851986);
            T_EQ(ic_left(hero, item), charges);
            order_stop(hero);
            S_ResolveAttackHit(foe, hero, 10);
            T_ASSERT(ic_spent(hero, item, charges));
        }
        icn_end(f);
    }
}

/* The clock of an item and the pause between two orders go on where the game was saved. */
TEST(wc3_bot_item_notice, a_save_keeps_the_items_beat_and_the_pause) {
    static UnitAbilities_t const pack = { .abilList = "AInv", .heroAbilList = "" };
    cstring_t const path = Test_TempPath("wc3-item-beat.sav");
    icFix_t f = icn_begin();
    ((mapInfo_t *)level.mapinfo)->fileFormat = 24;
    T_ASSERT(ic_run(7));
    edict_t *wand, *hero = icn_carrier(&icn_negate, &wand), *foe = icn_idle(IC_FOE, 400, IC_ENEMY);
    foe->script_unit_types |= 1u << WC3_UNIT_TYPE_SUMMONED;
    T_ASSERT(ic_run(10));
    uint32_t const at = hero->s.number, taken = G_ItemState(wand)->taken, aim = level.bots[IC_BOT].aim_next = level.time + 700;
    hero->data.UnitWeapons = foe->data.UnitWeapons = NULL;
    bool const saved = WriteGame(path);
    T_ASSERT(saved);
    G_BotShutdown();
    level.bots[IC_BOT].aim_next = G_GetItem(wand)->taken = 0;
    bool const loaded = saved && ReadGame(path);
    T_ASSERT(loaded);
    hero = g_edicts + at, wand = loaded ? G_InventoryItem(hero, 0) : NULL;
    T_NOT_NULL(wand);
    if (wand) {
        T_EQ(G_ItemState(wand)->taken, taken);
        T_EQ(level.bots[IC_BOT].aim_next, aim);
        wand->data.ItemData = &icn_negate; /* fixture rows are not part of the save */
        hero->data.UnitAbilities = &pack;
        T_ASSERT(ic_run(9));
        T_EQ(level.bots[IC_BOT].aim_next, aim);
        T_ASSERT(ic_run(1));
        T_EQ(level.time, taken + 2000);
        T_EQ(level.bots[IC_BOT].aim_next, level.time + 1000);
    }
    remove(path);
    icn_end(f);
}
