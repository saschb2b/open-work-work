#ifdef BZ_TESTS
/*
 * t_attack_bonus.c -- the green or red number beside a unit's damage, and hits that are the white roll plus that number
 * (#3125, #3124): the 23 stages of tools/parity/probes/input-damage-bonus.j with what 1.29.2 showed.
 */
#include "t_utils.h"
#include "../skills/s_attack_bonus.h"

void attack_ranged(edict_t *self);
void attack_melee(edict_t *self);
void UI_TestFormatAttackDamage(char *buffer, size_t buffer_size, edict_t *ent, unitAttack_t const *atk);

#define ATB_SWINGS 200 // hits of one stage: every roll of the dice below comes up

/* A000 is the creeps' Command Aura with 20 as a flat bonus (DataD), A001 War Drums with 10, A002 War Drums with 30%.
 * The columns of the auras: DataA, Melee, Ranged and Flat Bonus. */
static char const atb_slk[] =
    "ID;PWXL;N;EBB;Y11;X12\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Area1\"\nC;X5;K\"targs1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataB1\"\nC;X8;K\"DataC1\"\nC;X9;K\"DataD1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"DataA2\"\nC;X12;K\"DataA3\"\n"
    "C;Y2;X1;K\"ACac\"\nC;X2;K\"AOac\"\nC;X3;K1\nC;X4;K900\nC;X5;K\"ground,friend,self\"\nC;X6;K0.1\nC;X7;K1\nC;X8;K1\nC;X10;K\"BOac\"\n"
    "C;Y3;X1;K\"A000\"\nC;X2;K\"AOac\"\nC;X3;K1\nC;X4;K900\nC;X5;K\"ground,friend,self\"\nC;X6;K20\nC;X7;K1\nC;X8;K1\nC;X9;K1\nC;X10;K\"BOac\"\n"
    "C;Y4;X1;K\"Aakb\"\nC;X2;K\"Aakb\"\nC;X3;K1\nC;X4;K900\nC;X5;K\"ground,friend,self\"\nC;X6;K0.1\nC;X7;K1\nC;X8;K1\nC;X10;K\"Bakb\"\n"
    "C;Y5;X1;K\"A001\"\nC;X2;K\"Aakb\"\nC;X3;K1\nC;X4;K900\nC;X5;K\"ground,friend,self\"\nC;X6;K10\nC;X7;K1\nC;X8;K1\nC;X9;K1\nC;X10;K\"Bakb\"\n"
    "C;Y6;X1;K\"A002\"\nC;X2;K\"Aakb\"\nC;X3;K1\nC;X4;K900\nC;X5;K\"ground,friend,self\"\nC;X6;K0.3\nC;X7;K1\nC;X8;K1\nC;X10;K\"Bakb\"\n"
    "C;Y7;X1;K\"Aroa\"\nC;X2;K\"Aroa\"\nC;X3;K1\nC;X6;K0.25\nC;X10;K\"Broa\"\n"
    "C;Y8;X1;K\"ANso\"\nC;X2;K\"ANso\"\nC;X3;K1\nC;X8;K0.5\nC;X10;K\"BNso\"\n"
    "C;Y9;X1;K\"Ainf\"\nC;X2;K\"Ainf\"\nC;X3;K1\nC;X6;K0.1\nC;X10;K\"Binf\"\n"
    "C;Y10;X1;K\"Acri\"\nC;X2;K\"Acri\"\nC;X3;K1\nC;X8;K0.5\nC;X10;K\"Bcri\"\n"
    "C;Y11;X1;K\"ANht\"\nC;X2;K\"ANht\"\nC;X3;K3\nC;X6;K0.3\nC;X10;K\"BNht\"\nC;X11;K0.4\nC;X12;K0.5\nE\n";

/* Base damage, dice and sides of the unit; what its items give; the auras beside it; one spell on it and its rank. */
typedef struct {
    int32_t base, dice, sides, gear;
    cstring_t aura[2], spell, buff;
    uint32_t rank;
    int32_t shown;
} atbStage_t;

#define ATB_FOOTMAN 11, 1, 2
#define ATB_KNIGHT 28, 2, 5
#define ATB_MORTAR 51, 1, 13
#define ATB_CATAPULT 71, 1, 18
#define ATB_PALADIN 22, 2, 6

static atbStage_t const atb_stages[] = {
    { ATB_FOOTMAN, 0, { "ACac" }, .shown = 1 },
    { ATB_KNIGHT, 0, { "A002" }, .shown = 10 },
    { ATB_MORTAR, 0, { "A002" }, .shown = 17 },
    { ATB_CATAPULT, 0, { "ACac" }, .shown = 8 },
    { 16, 2, 4, 0, { "ACac", "Aakb" }, .shown = 4 }, /* a Rifleman */
    { ATB_KNIGHT, 0, { NULL }, "Aroa", "Broa", 1, 9 },
    { ATB_KNIGHT, 0, { NULL }, "ANso", "BNso", 1, -17 },
    { ATB_KNIGHT, 0, { NULL }, "Ainf", "Binf", 1, 3 },
    { ATB_PALADIN, 12, { "A002" }, .shown = 21 }, /* with Claws of Attack +12 */
    { ATB_FOOTMAN, 0, { "A000" }, .shown = 20 },
    { ATB_FOOTMAN, 0, { "A000", "Aakb" }, .shown = 21 },
    { ATB_FOOTMAN, 0, { "A000", "A001" }, .shown = 30 },
    { ATB_FOOTMAN, 0, { "A001", "Aakb" }, .shown = 10 }, /* one buff: the higher DataA wins */
    { ATB_KNIGHT, 0, { NULL }, "Acri", "Bcri", 1, -17 },
    { ATB_KNIGHT, 0, { NULL }, "ANht", "BNht", 1, -9 },
    { ATB_KNIGHT, 0, { "A002" }, "Aroa", "Broa", 1, 19 },
    { ATB_MORTAR, 0, { NULL }, "ANht", "BNht", 1, -16 },
    { ATB_CATAPULT, 0, { NULL }, "ANht", "BNht", 1, -23 },
    { ATB_PALADIN, 12, { NULL }, "ANht", "BNht", 1, 4 },
    { ATB_PALADIN, 12, { NULL }, "Ainf", "Binf", 1, 15 },
    { ATB_FOOTMAN, 0, { NULL }, "ANht", "BNht", 1, -3 },
    { ATB_FOOTMAN, 0, { NULL }, "ANht", "BNht", 2, -4 },
    { ATB_FOOTMAN, 0, { NULL }, "ANht", "BNht", 3, -5 },
};

static slkTestData_t *atb_rows, *atb_old;

static void atb_begin(void) {
    atb_rows = parse_slk_string(atb_slk);
    atb_old = G_SetSLKRows("AbilityData", atb_rows);
}

static void atb_done(void) {
    G_SetSLKRows("AbilityData", atb_old);
    free_slk_rows(atb_rows);
}

static edict_t *atb_unit(uint32_t player, float x, atbStage_t const *stage, weaponType_t weapon) {
    edict_t *unit = make_combat_unit(FS_SLKKey("hfoo"), 5000, x, 0);
    unit->s.player = player;
    unit->targtype = TARG_GROUND;
    unit->unit_state->armor_value = 0;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = weapon,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND, .range = weapon == WPN_MISSILE ? 500.0f : 90.0f,
        .damagePoint = 0.1f, .cooldown = 1.0f, .projectile.speed = 500.0f,
        .damageBase = (float)stage->base, .numberOfDice = stage->dice, .sidesPerDie = stage->sides);
    G_ApplyTemporaryAttackDamageBonus(unit, stage->gear);
    return unit;
}

static void atb_put(edict_t *unit, atbStage_t const *stage) {
    if (stage->spell) T_NOT_NULL(S_SpellApplyTimedTargetStatus(unit, FS_SLKKey(stage->spell), stage->rank, stage->buff, 60.0f));
}

/* The stage's unit in the middle of its carriers, once their first checks are over. */
static edict_t *atb_stage(atbStage_t const *stage, weaponType_t weapon) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    level.framenum++;
    edict_t *unit = atb_unit(0, 0, stage, weapon);
    FOR_LOOP(i, 2) {
        if (!stage->aura[i]) continue;
        edict_t *carrier = make_combat_unit(FS_SLKKey("hpea"), 220, i ? -300 : 300, 300);
        carrier->s.player = 0;
        T_ASSERT(G_ActorAddSkill(carrier, FS_SLKKey(stage->aura[i])));
    }
    level.time = 1600;
    level.framenum++;
    atb_put(unit, stage);
    return unit;
}

TEST(wc3_attack_bonus, the_panel_shows_one_number_for_every_aura_and_spell) {
    atb_begin();
    FOR_LOOP(i, sizeof(atb_stages) / sizeof(*atb_stages)) {
        atbStage_t const *stage = atb_stages + i;
        edict_t *unit = atb_stage(stage, WPN_NORMAL);
        char text[128], want[128];
        UI_TestFormatAttackDamage(text, sizeof(text), unit, &unit->unit_state->attack1);
        snprintf(want, sizeof(want), "%d - %d |cff%s%+d|r", stage->base + stage->dice,
                 stage->base + stage->dice * stage->sides, stage->shown > 0 ? "00ff00" : "ff0000", stage->shown);
        if (strcmp(text, want)) printf("  stage %u\n", (unsigned)i + 1);
        T_STREQ(text, want);
    }
    atb_done();
}

/* 1.29.2's Knight under Soul Burn hit for 14 and 20: a roll of 31 and of 37 less 17, where half of each is 16 and 19. */
TEST(wc3_attack_bonus, every_hit_is_the_white_roll_plus_the_number) {
    atb_begin();
    FOR_LOOP(i, sizeof(atb_stages) / sizeof(*atb_stages)) {
        atbStage_t const *stage = atb_stages + i;
        edict_t *unit = atb_stage(stage, WPN_NORMAL);
        edict_t *target = make_combat_unit(FS_SLKKey("hpea"), 5000, 70, 0);
        float least = 5000.0f, most = 0.0f;
        target->s.player = 1;
        target->targtype = TARG_GROUND;
        target->unit_state->armor_value = 0;
        target->unit_state->defense_type = 2; /* Normal against Large deals the whole hit */
        T_ASSERT(S_OrderAttack(unit, target));
        FOR_LOOP(swing, ATB_SWINGS) {
            target->health.value = 5000.0f;
            attack_melee(unit);
            unit->wait = 0.01f;
            unit->currentmove->think(unit);
            float const hit = 5000.0f - target->health.value;
            least = MIN(least, hit), most = MAX(most, hit);
        }
        if (least != stage->base + stage->dice + stage->shown) printf("  stage %u\n", (unsigned)i + 1);
        T_FEQ(least, (float)(stage->base + stage->dice + stage->shown), 0.001f);
        T_FEQ(most, (float)(stage->base + stage->dice * stage->sides + stage->shown), 0.001f);
    }
    atb_done();
}

/* The number belongs to the launch, a status's like an aura's: what comes or goes in flight changes the next shot. */
TEST(wc3_attack_bonus, a_status_that_comes_or_goes_in_flight_leaves_the_shot_alone) {
    static cstring_t const spells[][2] = { { "Ainf", "Binf" }, { "Acri", "Bcri" }, { "ANht", "BNht" } };
    static int32_t const number[] = { 4, -21, -11 }; /* 10%, 50% and 30% of 41, Howl of Terror's one less */
    atb_begin();
    FOR_LOOP(i, sizeof(spells) / sizeof(*spells)) FOR_LOOP(held, 2) {
        atbStage_t const stage = { 40, 1, 1, 0, { NULL }, spells[i][0], spells[i][1], 1 };
        edict_t *unit = atb_stage(&MAKE(atbStage_t, .base = 40, .dice = 1, .sides = 1), WPN_MISSILE), *shot = NULL;
        edict_t *target = make_combat_unit(FS_SLKKey("hpea"), 5000, 300, 0);
        target->s.player = 1;
        target->targtype = TARG_GROUND;
        target->unit_state->armor_value = 0;
        target->unit_state->defense_type = 2;
        if (held) atb_put(unit, &stage);
        T_ASSERT(S_OrderAttack(unit, target));
        attack_ranged(unit);
        unit->wait = 0.01f;
        unit->currentmove->think(unit);
        FILTER_EDICTS(ent, ent->owner == unit && ent->movetype == MOVETYPE_FLYMISSILE) shot = ent;
        T_NOT_NULL(shot);
        if (!shot) continue;
        T_EQ(shot->damage, 41 + (held ? number[i] : 0));
        if (held) unit_removestatus(unit, unit_findstatus(unit, FS_SLKKey(spells[i][1])), STATUS_REMOVE_SCRIPT);
        else atb_put(unit, &stage);
        shot->s.origin = target->s.origin;
        shot->s.origin.x -= 1;
        shot->velocity = 1;
        SV_Physics_Toss(shot);
        T_FEQ(5000.0f - target->health.value, 41.0f + (held ? number[i] : 0), 0.001f);
    }
    atb_done();
}
#endif
