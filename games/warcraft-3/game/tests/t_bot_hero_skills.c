#ifdef BZ_TESTS
#include "t_utils.h"

/* Issue #2139: when a computer's script is asked which skill its Hero learns (SetHeroLevels), how often, and for which
 * level (GetHeroLevelAI). The rows are 1.29.2's, measured by tools/parity/probes/ai-hero-skills.j, whose callback
 * test_hero_skills.ai repeats: its lumber is 100 a question plus the level last asked for. */

#define HS_PLAYER 2 // player slot; the bot fixtures' usual computer player
#define HS_PALADIN MAKEFOURCC('H','p','a','l') // unit rawcode; the callback answers a skill for each of its levels
#define HS_KING MAKEFOURCC('H','m','k','g') // unit rawcode; the callback also learns Storm Bolt itself, as AMAI's does

static char const hs_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"hero\"\nC;Y1;X4;K\"levels\"\nC;Y1;X5;K\"reqLevel\"\nC;Y1;X6;K\"levelSkip\"\n"
    "C;Y2;X1;K\"AHhb\"\nC;Y2;X2;K\"AHhb\"\nC;Y2;X3;K1\nC;Y2;X4;K3\nC;Y2;X5;K1\nC;Y2;X6;K2\n"
    "C;Y3;X1;K\"AHds\"\nC;Y3;X2;K\"AHds\"\nC;Y3;X3;K1\nC;Y3;X4;K3\nC;Y3;X5;K1\nC;Y3;X6;K2\n"
    "C;Y4;X1;K\"AHre\"\nC;Y4;X2;K\"AHre\"\nC;Y4;X3;K1\nC;Y4;X4;K1\nC;Y4;X5;K6\nC;Y4;X6;K0\n"
    "C;Y5;X1;K\"AHtb\"\nC;Y5;X2;K\"AHtb\"\nC;Y5;X3;K1\nC;Y5;X4;K3\nC;Y5;X5;K1\nC;Y5;X6;K2\nE\n";
static UnitBalance_t const hs_balance = {
    .maxHealth = 650, .strength = 22, .agility = 13, .intelligence = 17, .primaryAttribute = "STR"
};

/* The Hero's level when it came into play or after SetHeroLevel, and what it and the script had then. */
typedef struct {
    uint32_t level, asked, last, points, ranks[3];
} hsRow_t;

static void hs_run(uint32_t class_id, cstring_t skills, hsRow_t const rows[4]) {
    UnitAbilities_t const tree = { .id = class_id, .heroAbilList = skills };
    slkTestData_t *data = parse_slk_string(hs_abilities);
    slkTestData_t *old = G_SetSLKRows("AbilityData", data);
    player_t *player = &game.clients[HS_PLAYER].ps;
    reset_entities();
    setup_test_world();
    player->stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    T_ASSERT(G_BotStart(player, "test_hero_skills.ai", BOT_MELEE));
    G_BotRunFrame();
    edict_t *hero = alloc_test_unit(class_id, 0.0f, 0.0f);
    hero->s.player = HS_PLAYER;
    hero->svflags |= SVF_MONSTER;
    hero->data.UnitBalance = &hs_balance;
    hero->data.UnitAbilities = &tree;
    hero->health.value = hero->health.max_value = 650.0f;
    G_HeroInitializeProgression(hero);
    G_BotUnitReady(hero);
    FOR_LOOP(i, 4) {
        hsRow_t const *row = rows + i;
        cstring_t list = skills;
        G_HeroSetLevel(hero, row->level);
        T_EQ(hero->unit_state->hero.level, row->level);
        T_EQ(player->stats[PLAYERSTATE_RESOURCE_LUMBER], (int32_t)(row->asked * 100 + row->last));
        T_EQ(hero->unit_state->hero.skillpoints, row->points);
        FOR_LOOP(n, 3) {
            uint32_t code;
            memcpy(&code, list, sizeof(code));
            T_EQ(G_UnitAbilityLevel(hero, code), row->ranks[n]);
            if (list[4]) list += 5;
        }
        T_EQ(level.bots[HS_PLAYER].hero_id, 0);
        T_EQ(level.bots[HS_PLAYER].hero_level, 0);
    }
    G_BotShutdown();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(data);
}

/* A Hero that gains three levels at once has three points, and the script is asked for one after the other, each for the
 * level at which a Hero that spends every point gets it. */
TEST(wc3_bot, a_script_picks_a_skill_for_every_level_its_hero_gains) {
    static hsRow_t const rows[4] = {
        { 1, 1, 1, 0, { 1, 0, 0 } },
        { 2, 2, 2, 0, { 1, 1, 0 } },
        { 3, 3, 3, 0, { 2, 1, 0 } },
        { 6, 6, 6, 0, { 3, 2, 1 } },
    };
    hs_run(HS_PALADIN, "AHhb,AHds,AHre", rows);
}

/* Storm Bolt's second rank needs level 3 and its third level 5. The point that finds no skill stays, and the script is
 * asked for it again with the next level. Fix: it was asked once a level gained, always for that level. */
TEST(wc3_bot, a_script_is_asked_for_a_heros_saved_points_until_none_is_spent) {
    static hsRow_t const rows[4] = {
        { 1, 1, 1, 0, { 1, 1, 1 } },
        { 2, 2, 2, 1, { 1, 1, 1 } },
        { 3, 4, 3, 1, { 2, 2, 2 } },
        { 6, 6, 4, 3, { 3, 3, 3 } },
    };
    hs_run(HS_KING, "AHtb", rows);
}

#endif
