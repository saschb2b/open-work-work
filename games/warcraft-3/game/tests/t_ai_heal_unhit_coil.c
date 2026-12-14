#ifdef BZ_TESTS

/* A computer player's Death Knight leaves a wounded friend nobody hit, even at full mana (#1548). 1.29.2 on Plunder
 * Isle (tools/parity/probes/ai-hero-restoration.j, #1548 run 3): a Human computer's Death Knight with Death Coil, hit
 * by a Footman beside its Ghoul held at 700 of 1000 that nobody hit, coiled nobody in 45 s at 155 of 155, 140 or 100
 * mana, while its Paladin beside a Knight lit it every cooldown at 155 and never at 140. The engine coiled the Ghoul
 * at full mana, the Paladin's rule (#1587). The tests run the computer's AI script and the ordinary thinkers. */

#include "t_utils.h"

#define HDC(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define HDC_COIL HDC('A', 'U', 'd', 'c')
#define HDC_BOT 2 // player slot; the computer player whose AI script runs
#define HDC_FOE 1 // player slot; the human enemy
#define HDC_LIFE 1000.0f // hit points; the Death Knight's and the Ghoul's maximum
#define HDC_HURT 700.0f // hit points; the probe's Ghoul
#define HDC_POOL 155.0f // mana; the probe's Death Knight
#define HDC_WAIT 40 // frames; 4 s, the probe's Paladin lit its Knight 3.6 s into the scene

void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);

/* Death Coil as 1.29.2's AbilityData.slk has it, except the cost (77, not the stock 75). */
static char const hdc_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"levels\"\n"
    "C;X1;Y2;K\"AUdc\"\nC;X2;K\"AUdc\"\nC;X3;K\"air,ground,friend,enemy,vuln,invu,notself\"\n"
    "C;X4;K77\nC;X5;K6\nC;X6;K800\nC;X7;K0\nC;X8;K100\nC;X9;K0\nC;X10;K3\n"
    "E\n";

static UnitWeapons_t const hdc_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const hdc_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; } hdcWorld_t;

/* Player HDC_BOT is a computer whose AI script runs, HDC_FOE a human enemy. */
static hdcWorld_t hdc_begin(void) {
    hdcWorld_t w = { parse_slk_string(hdc_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[HDC_BOT].playerType = kPlayerTypeComputer;
    ((mapInfo_t *)level.mapinfo)->players[HDC_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    game.clients[HDC_BOT].ps.number = HDC_BOT;
    T_ASSERT(G_BotStart(&game.clients[HDC_BOT].ps, "test_idle.ai", BOT_MELEE));
    return w;
}

static void hdc_end(hdcWorld_t w) {
    G_BotStop(HDC_BOT);
    reset_entities();
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit of `player` on the ordinary thinker, with a melee attack when `armed`. */
static edict_t *hdc_unit(uint32_t class_id, float x, float y, uint32_t player, bool armed) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = player == HDC_FOE ? 20000.0f : HDC_LIFE;
    unit->runtime.acquisition_range = 600.0f;
    if (armed) unit->data.UnitWeapons = &hdc_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE, .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* The probe's scene for `owner`'s Death Knight at the origin with Death Coil and `mana` of `pool`, its Ghoul 150 south
 * at HDC_HURT; an enemy Footman attacks the Death Knight. Whether it cast Death Coil within HDC_WAIT frames. */
static bool hdc_coiled(uint32_t owner, float mana, float pool) {
    edict_t *ghoul, *foe, *dk = hdc_unit(HDC('U', 'd', 'e', 'a'), 0, 0, owner, true);
    ghoul = hdc_unit(HDC('u', 'g', 'h', 'o'), 0, -150, owner, false);
    foe = hdc_unit(HDC('h', 'f', 'o', 'o'), 0, 100, HDC_FOE, true);
    dk->data.UnitBalance = &hdc_stats;
    unit_learnability(dk, HDC_COIL);
    dk->mana.max_value = pool;
    dk->mana.value = mana;
    ghoul->health.value = HDC_HURT;
    ghoul->script_unit_types |= 1u << 14; /* undead, as the Ghoul's UnitData race says */
    T_ASSERT(unit_issuetargetorder(foe, "attack", dk));
    FOR_LOOP(i, HDC_WAIT) {
        if (!S_SpellCooldownReady(dk, HDC_COIL)) break;
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        G_BotRunFrame();
        CM_ProcessPathJobs(65536);
    }
    return !S_SpellCooldownReady(dk, HDC_COIL);
}

TEST(wc3_ai_heal_unhit_coil, computer_death_ghoul_at_full_mana_leaves_the_unhit_ghoul) {
    float const mana[] = { HDC_POOL, 140.0f };
    FOR_LOOP(i, sizeof(mana) / sizeof(*mana)) {
        hdcWorld_t w = hdc_begin();
        T_ASSERT(!hdc_coiled(HDC_BOT, mana[i], HDC_POOL));
        hdc_end(w);
    }
}

#endif
