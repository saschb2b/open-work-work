#ifdef BZ_TESTS
/*
 * t_summon_from_attack.c - a no-target summon clicked while the Hero attacks (#1300, #1301).
 *
 * The owner's Firelord in Footman Frenzy v5.0 AI (its Summon Lava Spawn is the stock ANlm with six levels) ignored the
 * summon button while it attacked an enemy in reach until clicked again and again, and a summon that went through out
 * of the attack started no cooldown, so the next click summoned again at once. In 1.29.2 the click is taken at once
 * and every finished cast starts the cooldown. The player's button click drives each case, through the attack's
 * swing, backswing and the pause between swings.
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define SFA_LAVA MAKEFOURCC('A', 'N', 'l', 'm')
#define SFA_WAIT 40 // frames; four seconds, past the hero's cast point and backswing

/* ANlm as 1.29.2's AbilityData.slk has it (no target list a no-target cast reads, 150 mana, 32 s cooldown, a 70 s
 * summon, and the unused fourth column: 35 s, 60 s), except its unit: a Footman, a unit type the fixture data has
 * (it has no nlv1). */
static char const sfa_abilities[] =
    "ID;PWXL;N;E\nB;X28;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Dur1\"\nC;X8;K\"HeroDur1\"\nC;X9;K\"DataA1\"\nC;X10;K\"UnitID1\"\nC;X11;K\"Cost2\"\nC;X12;K\"Cool2\"\n"
    "C;X13;K\"HeroDur2\"\nC;X14;K\"DataA2\"\nC;X15;K\"UnitID2\"\nC;X16;K\"Cost3\"\nC;X17;K\"Cool3\"\nC;X18;K\"HeroDur3\"\n"
    "C;X19;K\"DataA3\"\nC;X20;K\"UnitID3\"\nC;X21;K\"Dur2\"\nC;X22;K\"Dur3\"\nC;X23;K\"Cost4\"\nC;X24;K\"Cool4\"\n"
    "C;X25;K\"Dur4\"\nC;X26;K\"HeroDur4\"\nC;X27;K\"DataA4\"\nC;X28;K\"UnitID4\"\n"
    "C;X1;Y2;K\"ANlm\"\nC;X2;K\"ANlm\"\nC;X3;K3\nC;X4;K\"enemy,neutral,air,ground,ward\"\nC;X5;K150\nC;X6;K32\n"
    "C;X7;K70\nC;X8;K70\nC;X9;K1\nC;X10;K\"hfoo\"\nC;X11;K150\nC;X12;K32\nC;X13;K70\nC;X14;K1\nC;X15;K\"hfoo\"\n"
    "C;X16;K150\nC;X17;K32\nC;X18;K70\nC;X19;K1\nC;X20;K\"hfoo\"\nC;X21;K70\nC;X22;K70\nC;X23;K150\nC;X24;K35\n"
    "C;X25;K60\nC;X26;K60\nC;X27;K1\nC;X28;K\"hfoo\"\n"
    "E\n";

/* Footman Frenzy v5.0 AI's change to ANlm, as its war3map.w3a has it: six levels, Data B (Hwe2) raised at levels 2
 * to 6, nothing else per level. */
static unitModification_t sfa_mods[] = {
    { MAKEFOURCC('a','l','e','v'), mod_int, 0, 0, &(int32_t){ 6 } },
    { MAKEFOURCC('H','w','e','2'), mod_int, 2, 2, &(int32_t){ 2 } },
    { MAKEFOURCC('H','w','e','2'), mod_int, 3, 2, &(int32_t){ 3 } },
    { MAKEFOURCC('H','w','e','2'), mod_int, 4, 2, &(int32_t){ 4 } },
    { MAKEFOURCC('H','w','e','2'), mod_int, 5, 2, &(int32_t){ 5 } },
    { MAKEFOURCC('H','w','e','2'), mod_int, 6, 2, &(int32_t){ 6 } },
};
static unitData_t sfa_lava = { SFA_LAVA, 0, sizeof(sfa_mods) / sizeof(*sfa_mods), sfa_mods };

static UnitWeapons_t const sfa_weapons = { .attacksEnabled = 1 };

typedef struct { slkTestData_t *rows, *old; edict_t *hero, *foe, *player; } sfaWorld_t;

/* A fresh world: player 0's connected client with its Firelord selected, attacking an enemy Footman beside it that
 * strikes back. */
static sfaWorld_t sfa_begin(bool ordered, bool ranged) {
    sfaWorld_t w = { parse_slk_string(sfa_abilities) };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, 2) {
        edict_t *unit = alloc_test_unit(i ? MAKEFOURCC('h','f','o','o') : MAKEFOURCC('N','f','i','r'), 90.0f * i, 0);
        unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->s.player = i;
        unit->health.value = unit->health.max_value = 5000;
        unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
        unit->unitinfo.MoveSpeed = 270.0f; unit->unitinfo.TurnSpeed = 1.0f;
        unit->collision = 16.0f;
        unit->runtime.acquisition_range = 600.0f;
        unit->data.UnitWeapons = &sfa_weapons;
        unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .backswingPoint = 0.5f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
        gi.LinkEntity(unit);
        unit->stand(unit);
        *(i ? &w.foe : &w.hero) = unit;
    }
    if (ranged) {
        unitAttack_t *atk = &w.hero->unit_state->attack1;
        atk->weapon = WPN_MISSILE, atk->range = 500.0f, atk->projectile.speed = 900.0f;
        w.foe->unit_state->attack1.range = 600.0f;
    }
    w.hero->mana.value = w.hero->mana.max_value = 1000;
    w.hero->unit_state->ranks[0] = MAKE(heroability_t, .code = SFA_LAVA, .level = 1);
    w.player = &g_edicts[0];
    w.player->inuse = true, w.player->client = game.clients;
    w.player->client->connected = true, w.player->client->ps.number = 0;
    G_SelectEntity(w.player->client, w.hero);
    if (ordered) T_ASSERT(G_IssueUnitTargetOrder(w.hero, "attack", w.foe, false, 0));
    return w;
}

static void sfa_end(sfaWorld_t *w) {
    reset_entities();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

static void sfa_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

/* The live units the hero summoned. */
static uint32_t sfa_summons(edict_t const *hero) {
    uint32_t count = 0;
    FILTER_EDICTS(unit, unit->inuse && unit->owner == hero && unit->summon_ability == SFA_LAVA && !M_IsDead(unit))
        count++;
    return count;
}

static void sfa_click(sfaWorld_t *w) {
    G_ClientCommand(w->player, 2, (cstring_t[]){ "button", "ANlm" });
}

/* One click `frames` into the attack summons within the cast's time and starts the cooldown; a second click at once
 * summons nothing more. */
static void sfa_case(uint32_t frames, bool ordered, bool ranged) {
    sfaWorld_t w = sfa_begin(ordered, ranged);
    sfa_run(frames);
    T_EQ(sfa_summons(w.hero), 0);
    sfa_click(&w);
    sfa_run(SFA_WAIT);
    T_EQ(sfa_summons(w.hero), 1);
    T_ASSERT(!S_SpellCooldownReady(w.hero, SFA_LAVA));
    sfa_click(&w);
    sfa_run(SFA_WAIT);
    T_EQ(sfa_summons(w.hero), 1);
    sfa_end(&w);
}

TEST(wc3_summon_from_attack, clicked_as_the_attack_begins) { sfa_case(1, true, false); }
TEST(wc3_summon_from_attack, clicked_mid_swing) { sfa_case(3, true, false); }
TEST(wc3_summon_from_attack, clicked_mid_backswing) { sfa_case(5, true, false); }
TEST(wc3_summon_from_attack, clicked_between_swings) { sfa_case(10, true, false); }
TEST(wc3_summon_from_attack, acquired_attack) {
    FOR_LOOP(i, 16) sfa_case(20 + i, false, false);
}
TEST(wc3_summon_from_attack, ranged_attack) {
    FOR_LOOP(i, 16) sfa_case(1 + i, true, true);
}
/* An attack-move toward the enemy, the Footman Frenzy player's usual order. */
TEST(wc3_summon_from_attack, attack_move) {
    FOR_LOOP(i, 16) {
        sfaWorld_t w = sfa_begin(false, i & 1);
        vec2_t const spot = { 400, 0 };
        T_ASSERT(unit_issueorder(w.hero, "attack", &spot));
        sfa_run(5 + i);
        sfa_click(&w);
        sfa_run(SFA_WAIT);
        T_EQ(sfa_summons(w.hero), 1);
        T_ASSERT(!S_SpellCooldownReady(w.hero, SFA_LAVA));
        sfa_click(&w);
        sfa_run(SFA_WAIT);
        T_EQ(sfa_summons(w.hero), 1);
        sfa_end(&w);
    }
}
TEST(wc3_summon_from_attack, ranged_acquired_attack) {
    FOR_LOOP(i, 16) sfa_case(20 + i, false, true);
}
/* #1301, #1460: the levels the map adds without values of their own take the row's fourth column, the fourth level
 * its own and the fifth and sixth repeating it: the cast summons and starts the 35 s cooldown (32 s at levels 1 to
 * 3), as 1.29.2's Footman Frenzy Firelords did (ffl.j). Each level is cast out of an attack. */
TEST(wc3_summon_from_attack, a_maps_added_levels_keep_the_cooldown) {
    mapInfo_t info = { .num_originalAbilities = 1, .originalAbilities = &sfa_lava };
    FOR_LOOP(level, 6) {
        sfaWorld_t w = sfa_begin(true, false);
        G_SetMapAbilityOverrides(&info);
        w.hero->unit_state->ranks[0].level = level + 1;
        sfa_run(3);
        sfa_click(&w);
        sfa_run(SFA_WAIT);
        T_EQ(sfa_summons(w.hero), 1);
        T_FEQ(S_SpellCooldownRemaining(w.hero, SFA_LAVA), (level < 3 ? 32.0f : 35.0f) - SFA_WAIT * FRAMETIME / 1000.0f, 0.2f);
        sfa_click(&w);
        sfa_run(SFA_WAIT);
        T_EQ(sfa_summons(w.hero), 1);
        G_SetMapAbilityOverrides(NULL);
        sfa_end(&w);
    }
}
TEST(wc3_summon_from_attack, clicked_with_nothing_to_attack) {
    sfaWorld_t w = sfa_begin(true, false);
    G_FreeEdict(w.foe);
    sfa_run(20);
    sfa_click(&w);
    sfa_run(SFA_WAIT);
    T_EQ(sfa_summons(w.hero), 1);
    T_ASSERT(!S_SpellCooldownReady(w.hero, SFA_LAVA));
    sfa_end(&w);
}
#endif
