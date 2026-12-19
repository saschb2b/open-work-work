#ifdef BZ_TESTS
#include "t_utils.h"

void attack_ranged(edict_t *self);
void attack_melee(edict_t *self);
cstring_t Test_TempPath(cstring_t name);

/* #2265, fixed weapon roll 41. The two positive terms together round to 18, separately to 11 + 7. */
static char const ap_rows[] =
    "ID;PWXL;N;EBB;Y9;X8\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Area1\"\n"
    "C;Y1;X5;K\"DataA1\"\nC;Y1;X6;K\"DataC1\"\nC;Y1;X7;K\"levels\"\nC;Y1;X8;K\"DataB1\"\n"
    "C;Y2;X1;K\"AEar\"\nC;Y2;X2;K\"AEar\"\nC;Y2;X3;K\"ground,self,friend,vuln,invu\"\n"
    "C;Y2;X4;K900\nC;Y2;X5;K0.26\nC;Y2;X6;K1\nC;Y2;X7;K1\n"
    "C;Y3;X1;K\"ACac\"\nC;Y3;X2;K\"ACac\"\nC;Y3;X3;K\"ground,self,friend,vuln,invu\"\n"
    "C;Y3;X4;K900\nC;Y3;X5;K0.10\nC;Y3;X6;K1\nC;Y3;X7;K1\nC;Y3;X8;K1\n"
    "C;Y4;X1;K\"Aakb\"\nC;Y4;X2;K\"Aakb\"\nC;Y4;X3;K\"ground,self,friend,vuln,invu\"\n"
    "C;Y4;X4;K900\nC;Y4;X5;K0.10\nC;Y4;X6;K1\nC;Y4;X7;K1\nC;Y4;X8;K1\n"
    "C;Y5;X1;K\"Aroa\"\nC;Y5;X2;K\"Aroa\"\nC;Y5;X5;K0.25\nC;Y5;X7;K1\n"
    "C;Y6;X1;K\"Ar16\"\nC;Y6;X2;K\"Aroa\"\nC;Y6;X5;K0.16\nC;Y6;X7;K1\n"
    "C;Y7;X1;K\"ANso\"\nC;Y7;X2;K\"ANso\"\nC;Y7;X6;K0.50\nC;Y7;X7;K1\n"
    "C;Y8;X1;K\"AUts\"\nC;Y8;X2;K\"AUts\"\nC;Y8;X5;K0.15\nC;Y8;X7;K1\n"
    "C;Y9;X1;K\"ANca\"\nC;Y9;X2;K\"ANca\"\nC;Y9;X4;K200\nC;Y9;X5;K0.30\nC;Y9;X7;K1\nE\n";

static void ap_change(edict_t *unit, cstring_t source, bool add) {
    bool const roar = !strcmp(source, "Broa") || !strcmp(source, "both");
    if (roar || !strcmp(source, "BNso")) {
        cstring_t buff = roar ? "Broa" : "BNso";
        if (add) {
            T_NOT_NULL(unit_applystatus(unit, &MAKE(status_application_t, .buff = buff, .level = 1,
                .source_ability = FS_SLKKey(roar ? "Ar16" : "ANso"), .duration = 30)));
        } else {
            unit_removestatus(unit, unit_findstatus(unit, FS_SLKKey(buff)), STATUS_REMOVE_SCRIPT);
        }
    }
    if (source[0] == 'A' || !strcmp(source, "both")) {
        uint32_t const code = FS_SLKKey(source[0] == 'A' ? source : "AEar");
        unit->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = add ? 1 : 0);
        S_AuraProviderOwnershipChanged(unit);
        /* Let the two recipient checks retire a lingering friendly aura before forcing impact. */
        if (!add) {
            FOR_LOOP(i, 2) {
                level.time += AURA_UPDATE_MS;
                level.framenum++;
                S_UpdateHeroAuraEffects(unit);
            }
        }
    }
    level.framenum++;
    level.time += FRAMETIME;
    if (roar) T_FEQ(S_RoarDamageBonus(unit), add ? 0.16f : 0, 0.001f);
    if (!strcmp(source, "BNso")) T_FEQ(S_SoulBurnDamageReduction(unit), add ? 0.50f : 0, 0.001f);
    if (!strcmp(source, "AEar") || !strcmp(source, "both"))
        T_FEQ(S_TrueshotAttackBonus(unit), add ? 0.26f : 0, 0.001f);
    if (!strcmp(source, "ACac")) T_FEQ(S_CommandAuraAttackBonus(unit), add ? 0.10f : 0, 0.001f);
    if (!strcmp(source, "Aakb")) T_FEQ(S_WarDrumsAttackBonus(unit), add ? 0.10f : 0, 0.001f);
}

static void ap_shot(cstring_t source, bool held, int expected) {
    setup_test_world();
    reset_entities();
    edict_t *unit = make_combat_unit(FS_SLKKey("hrif"), 500, 0, 0);
    edict_t *target = make_combat_unit(FS_SLKKey("hfoo"), 500, 200, 0);
    edict_t *shot = NULL;
    unit->die = target->die = NULL; /* make_combat_unit installs a test-only callback outside the save roster. */
    unit->s.player = 0;
    target->s.player = 1;
    unit->targtype = target->targtype = TARG_GROUND;
    target->unit_state->defense_type = 0; /* Pierce against Small would double the hit. */
    target->unit_state->armor_value = 0;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_PIERCE, .weapon = WPN_MISSILE,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND, .range = 500, .damageBase = 40, .numberOfDice = 1,
        .sidesPerDie = 1, .damagePoint = 0.1f, .cooldown = 1, .projectile.speed = 500);
    if (held) ap_change(unit, source, true);
    if (held || !strcmp(source, "gear")) G_ApplyTemporaryAttackDamageBonus(unit, 12);
    T_ASSERT(S_OrderAttack(unit, target));
    attack_ranged(unit);
    unit->wait = 0.01f;
    unit->currentmove->think(unit);
    FILTER_EDICTS(ent, ent->owner == unit && ent->movetype == MOVETYPE_FLYMISSILE) shot = ent;
    T_NOT_NULL(shot);
    if (!shot) return;
    T_EQ(shot->damage, expected);
    ap_change(unit, source, !held);
    if (!strcmp(source, "gear")) G_ApplyTemporaryAttackDamageBonus(unit, -12);
    if (!strcmp(source, "pickup")) G_ApplyTemporaryAttackDamageBonus(unit, 12);
    if (held && !strcmp(source, "both")) {
        cstring_t path = Test_TempPath("attack-percent.sav");
        uint32_t const missile = shot->s.number, victim = target->s.number;
        T_ASSERT(WriteGame(path));
        shot->damage = 1;
        T_ASSERT(ReadGame(path));
        remove(path);
        shot = &globals.edicts[missile];
        target = &globals.edicts[victim];
        T_EQ(shot->damage, expected);
    }
    target->unit_state->armor_value = 10;
    target->unit_state->defense_type = 2; /* Pierce against Large */
    shot->s.origin = target->s.origin;
    shot->s.origin.x -= 1;
    shot->velocity = 1;
    SV_Physics_Toss(shot);
    T_FEQ(500 - target->health.value, expected * 0.625f, 0.001f);
}

TEST(wc3_attack_percent, launch_before_equipment_and_impact_defenses) {
    slkTestData_t *rows = parse_slk_string(ap_rows);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    ap_shot("AEar", true, 64);
    ap_shot("ACac", true, 57);
    ap_shot("Aakb", true, 57);
    ap_shot("Broa", true, 60);
    ap_shot("BNso", true, 32);
    ap_shot("both", true, 71);
    ap_shot("both", false, 41);
    ap_shot("Broa", false, 41);
    ap_shot("AEar", false, 41);
    ap_shot("ACac", false, 41);
    ap_shot("Aakb", false, 41);
    ap_shot("BNso", false, 41);
    ap_shot("gear", false, 53);
    ap_shot("pickup", false, 41);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_attack_percent, melee_returns_and_cleave_use_the_adjusted_roll_once) {
    slkTestData_t *rows = parse_slk_string(ap_rows);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    setup_test_world();
    reset_entities();
    edict_t *unit = make_combat_unit(FS_SLKKey("Nplh"), 500, 0, 0);
    edict_t *target = make_combat_unit(FS_SLKKey("Ucrl"), 500, 70, 0);
    edict_t *other = make_combat_unit(FS_SLKKey("hfoo"), 500, 100, 0);
    unit->s.player = 0;
    target->s.player = other->s.player = 1;
    unit->targtype = target->targtype = other->targtype = TARG_GROUND;
    unit->unit_state->defense_type = target->unit_state->defense_type = other->unit_state->defense_type = 2;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND, .range = 90, .damageBase = 41, .cooldown = 1);
    unit->unit_state->ranks[0] = MAKE(heroability_t, .code = FS_SLKKey("ANca"), .level = 1);
    target->unit_state->ranks[0] = MAKE(heroability_t, .code = FS_SLKKey("AUts"), .level = 1);
    ap_change(unit, "Broa", true);
    G_ApplyTemporaryAttackDamageBonus(unit, 12);
    T_ASSERT(S_OrderAttack(unit, target));
    attack_melee(unit);
    unit->wait = 0.01f;
    unit->currentmove->think(unit);
    T_FEQ(500 - target->health.value, 60, 0.001f);
    T_FEQ(500 - other->health.value, 18, 0.001f);
    T_FEQ(500 - unit->health.value, 9, 0.001f);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
