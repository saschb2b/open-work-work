#ifdef BZ_TESTS
/*
 * t_aura_art.c -- what every aura of AbilityData shows on its carrier and gives the units it helps (#3108), as 1.29.2
 * draws it in tools/parity/probes/input-aura-each-art.j and reads it in aura-recipient-rules.j:
 *   - the carrier wears its ability's Targetart, also of an aura from a held item;
 *   - everyone else in reach wears the buff's Targetart, the carrier not, though it has the buff;
 *   - Command Aura, War Drums and Trueshot need a weapon DataB (melee) or DataC (ranged) names;
 *   - Aura of Blight helps hurt undead off the blight.
 * The fixture profile gives XHfx the ground pattern and BHad the glow, so one alias stands in for every family.
 */
#include "t_utils.h"
#include "t_aura_clock.h"

#define AART_FIRST (AURA_CHECK_MS + FRAMETIME) // milliseconds from the ability to its first check
#define AART_GLOW MAKEFOURCC('B','H','a','d') // a buff whose fixture Targetart is the recipient glow
#define AART_RUNE MAKEFOURCC('X','H','f','x') // an alias whose fixture Targetart is the ground pattern
#define AART_AREA 900.0f // world units; Area1 of the rows below

static slkTestData_t *aart_rows, *aart_old;

/* One aura row: alias XHfx of `code`, with both attack columns set. */
static void aart_aura(cstring_t code, cstring_t targs, int32_t melee, int32_t ranged) {
    static char slk[1024];
    snprintf(slk, sizeof(slk),
        "ID;PWXL;N;EBB;Y3;X9\n"
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Area1\"\nC;X5;K\"DataA1\"\nC;X6;K\"BuffID1\"\n"
        "C;X7;K\"targs1\"\nC;X8;K\"DataB1\"\nC;X9;K\"DataC1\"\n"
        "C;Y2;X1;K\"XHfx\"\nC;X2;K\"%s\"\nC;X3;K1\nC;X4;K900\nC;X5;K0.25\nC;X6;K\"BHad\"\nC;X7;K\"%s\"\nC;X8;K%d\nC;X9;K%d\n"
        "C;Y3;X1;K\"%s\"\nC;X2;K\"%s\"\nC;X3;K1\nE\n", code, targs, melee, ranged, code, code);
    aart_rows = parse_slk_string(slk);
    aart_old = G_SetSLKRows("AbilityData", aart_rows);
    reset_entities();
    setup_test_world();
    level.time = 1000;
}

static void aart_done(void) {
    G_SetSLKRows("AbilityData", aart_old);
    free_slk_rows(aart_rows);
}

static edict_t *aart_unit(uint32_t player, float x, weaponType_t weapon) {
    edict_t *unit = alloc_test_unit(FS_SLKKey("hfoo"), x, 0);
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->s.player = player;
    unit->spawn_time = level.time;
    unit->health.value = unit->health.max_value = 500;
    unit->mana.value = unit->mana.max_value = 100;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = weapon == WPN_NONE ? ATK_NONE : ATK_NORMAL,
        .weapon = weapon, .range = weapon == WPN_MISSILE ? 400.0f : 90.0f);
    return unit;
}

static edict_t *aart_carrier(void) {
    edict_t *unit = aart_unit(0, 0, WPN_NORMAL);
    T_ASSERT(G_ActorAddSkill(unit, AART_RUNE));
    return unit;
}

/* Attached effects of `unit` with `code`'s Targetart. */
static uint32_t aart_art(edict_t const *unit, uint32_t code) {
    uint32_t const model = G_RegisterModel(G_AbilityEffectArt(code, WC3_EFFECT_TARGET, 0));
    uint32_t count = 0;
    FILTER_EDICTS(fx, fx->inuse && fx->owner == unit && fx->goalentity == unit && (uint32_t)fx->s.model == model)
        count++;
    return count;
}

/* The aura cadence of every unit, `ms` later. */
static void aart_pass(uint32_t ms) {
    level.time += ms;
    level.framenum++;
    FILTER_EDICTS(unit, unit->inuse && (unit->svflags & SVF_MONSTER)) {
        S_UpdateRegenerationAuraEffects(unit);
        S_UpdateHeroAuraEffects(unit);
    }
}

TEST(wc3_aura_art, every_aura_marks_its_carrier_and_glows_on_the_others) {
    static struct { cstring_t code; bool enemy; } const families[] = {
        { "AHab" }, { "AHad" }, { "AUau" }, { "AOae" }, { "AUav" }, { "AEah" }, { "AEar" }, { "AOac" }, { "ACac" },
        { "Aakb" }, { "Aasl", true },
    };
    T_NE(G_RegisterModel(G_AbilityEffectArt(AART_RUNE, WC3_EFFECT_TARGET, 0)),
         G_RegisterModel(G_AbilityEffectArt(AART_GLOW, WC3_EFFECT_TARGET, 0)));
    FOR_LOOP(i, sizeof(families) / sizeof(*families)) {
        aart_aura(families[i].code, families[i].enemy ? "air,ground,enemy,vuln,invu" :
                  "air,ground,friend,self,vuln,invu", 1, 1);
        edict_t *carrier = aart_carrier(), *mate = aart_unit(0, 300, WPN_NORMAL), *foe = aart_unit(1, 400, WPN_NORMAL);
        edict_t *hit = families[i].enemy ? foe : mate, *spared = families[i].enemy ? mate : foe;
        aart_pass(AART_FIRST);
        if (aart_art(carrier, AART_RUNE) != 1 || aart_art(hit, AART_GLOW) != 1)
            printf("  %s: carrier %u, recipient %u\n", families[i].code, (unsigned)aart_art(carrier, AART_RUNE),
                   (unsigned)aart_art(hit, AART_GLOW));
        T_EQ(aart_art(carrier, AART_RUNE), 1u);
        T_EQ(aart_art(hit, AART_RUNE), 0u);
        T_EQ(aart_art(hit, AART_GLOW), 1u);
        T_EQ(aart_art(spared, AART_GLOW), 0u);
        T_EQ(S_UnitHasAuraBuff(hit, AART_GLOW), true);
        T_EQ(S_UnitHasAuraBuff(spared, AART_GLOW), false);
        /* 1.29.2's carrier has the buff of its own aura and shows only its ground pattern. */
        T_EQ(aart_art(carrier, AART_GLOW), 0u);
        T_EQ(S_UnitHasAuraBuff(carrier, AART_GLOW), !families[i].enemy);

        /* A second carrier in reach changes neither. */
        T_ASSERT(G_ActorAddSkill(hit, AART_RUNE));
        aart_pass(AURA_UPDATE_MS);
        T_EQ(aart_art(hit, AART_RUNE), 1u);
        T_EQ(aart_art(hit, AART_GLOW), 0u);
        T_EQ(aart_art(carrier, AART_GLOW), 0u);

        /* The art follows the ability and the reach. */
        T_ASSERT(G_ActorRemoveSkill(carrier, AART_RUNE));
        T_ASSERT(G_ActorRemoveSkill(hit, AART_RUNE));
        FOR_LOOP(pass, 3) aart_pass(AURA_UPDATE_MS);
        T_EQ(aart_art(carrier, AART_RUNE) + aart_art(hit, AART_RUNE), 0u);
        T_EQ(aart_art(hit, AART_GLOW) + aart_art(carrier, AART_GLOW), 0u);
        aart_done();
    }
}

TEST(wc3_aura_art, a_held_item_aura_marks_the_holder) {
    static char const slk[] =
        "ID;PWXL;N;EBB;Y4;X9\n"
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Area1\"\nC;X5;K\"DataA1\"\nC;X6;K\"BuffID1\"\n"
        "C;X7;K\"targs1\"\nC;X8;K\"DataB1\"\nC;X9;K\"DataC1\"\n"
        "C;Y2;X1;K\"XHfx\"\nC;X2;K\"AOac\"\nC;X3;K1\nC;X4;K900\nC;X5;K0.25\nC;X6;K\"BHad\"\n"
        "C;X7;K\"ground,friend,self\"\nC;X8;K1\nC;X9;K1\n"
        "C;Y3;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K1\nC;X5;K6\nC;X8;K1\nC;X9;K1\n"
        "C;Y4;X1;K\"AOac\"\nC;X2;K\"AOac\"\nC;X3;K1\nE\n";
    static char const item_slk[] =
        "ID;PWXL;N;EBB;Y2;X3\nC;Y1;X1;K\"itemID\"\nC;X2;K\"abilList\"\nC;X3;K\"droppable\"\n"
        "C;Y2;X1;K\"ward\"\nC;X2;K\"XHfx\"\nC;X3;K1\nE\n";
    static UnitAbilities_t const pack = { .abilList = "AInv" };
    slkTestData_t *rows = parse_slk_string(slk), *items = parse_slk_string(item_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows), *old_items = G_SetSLKRows("ItemData", items);
    reset_entities();
    setup_test_world();
    level.time = 1000;
    edict_t *holder = aart_unit(0, 0, WPN_NORMAL), *mate = aart_unit(0, 300, WPN_NORMAL);
    edict_t *item = alloc_test_unit(FS_SLKKey("ward"), 16, 0);
    holder->class_id = FS_SLKKey("Hpal");
    holder->data.UnitAbilities = &pack;
    item->targtype = TARG_ITEM;
    G_AddItem(item);
    G_GetItem(item)->in_world = true;
    G_GetItem(item)->inventory_slot = -1;
    T_ASSERT(G_AddItemToSlot(holder, item, 0));
    aart_pass(AART_FIRST);
    T_EQ(aart_art(holder, AART_RUNE), 1u);
    T_EQ(aart_art(holder, AART_GLOW), 0u);
    T_EQ(aart_art(mate, AART_GLOW), 1u);
    T_ASSERT(G_DropItem(holder, 0));
    FOR_LOOP(pass, 3) aart_pass(AURA_UPDATE_MS);
    T_EQ(aart_art(holder, AART_RUNE), 0u);
    T_EQ(aart_art(mate, AART_GLOW), 0u);
    G_SetSLKRows("ItemData", old_items);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(items);
    free_slk_rows(rows);
}

/* A000 and A001 in the probe: Trueshot with Melee Bonus only, Command Aura with Ranged Bonus only. */
TEST(wc3_aura_art, attack_auras_help_the_weapons_their_row_names) {
    static UnitWeapons_t const second_off = { .attacksEnabled = 1 };
    static cstring_t const codes[] = { "AEar", "AOac", "Aakb" };
    FOR_LOOP(i, sizeof(codes) / sizeof(*codes)) FOR_LOOP(ranged, 2) {
        aart_aura(codes[i], "air,ground,friend,self,vuln,invu", !ranged, ranged);
        aart_carrier();
        edict_t *sword = aart_unit(0, 100, WPN_NORMAL), *gun = aart_unit(0, 200, WPN_MISSILE);
        edict_t *none = aart_unit(0, 300, WPN_NONE), *house = aart_unit(0, 400, WPN_MISSILE);
        edict_t *off = aart_unit(0, 500, WPN_NORMAL);
        edict_t *const all[] = { sword, gun, none, house, off };
        bool const want[] = { !ranged, ranged, false, false, !ranged };
        float (*const bonus)(edict_t *) = i == 0 ? S_TrueshotAttackBonus : i == 1 ? S_CommandAuraAttackBonus :
            S_WarDrumsAttackBonus;
        house->runtime.flags |= UNIT_BALANCE_BUILDING, house->s.flags |= EF_BUILDING;
        /* The Paladin's second, ranged weapon is switched off in its row: no Trueshot in 1.29.2. */
        off->unit_state->attack2 = gun->unit_state->attack1;
        off->data.UnitWeapons = &second_off;
        aart_pass(AART_FIRST);
        FOR_LOOP(u, sizeof(all) / sizeof(*all)) {
            T_EQ(S_UnitHasAuraBuff(all[u], AART_GLOW), want[u]);
            T_EQ(aart_art(all[u], AART_GLOW), want[u] ? 1u : 0u);
            T_FEQ(bonus(all[u]), want[u] ? 0.25f : 0.0f, 0.001f);
        }
        aart_done();
    }
}

TEST(wc3_aura_art, aura_of_blight_helps_hurt_undead_off_the_blight) {
    aart_aura("Aabr", "ground,air,organic,vuln,invu,friend,neutral", 1, 0);
    edict_t *carrier = aart_carrier(), *ghoul = aart_unit(0, 200, WPN_NORMAL), *whole = aart_unit(0, 250, WPN_NORMAL);
    edict_t *footman = aart_unit(0, 300, WPN_NORMAL), *on_blight = aart_unit(0, -600, WPN_NORMAL);
    carrier->script_unit_types = ghoul->script_unit_types = whole->script_unit_types =
        on_blight->script_unit_types = 1u << WC3_UNIT_TYPE_UNDEAD;
    carrier->health.value = ghoul->health.value = footman->health.value = on_blight->health.value = 100;
    G_SetBlightRadius(&on_blight->s.origin2, 256.0f, true);
    T_ASSERT(G_IsPointBlighted(&on_blight->s.origin2) && !G_IsPointBlighted(&ghoul->s.origin2));
    aart_pass(0);
    T_EQ(aart_art(carrier, AART_RUNE), 1u);
    T_FEQ(S_RegenerationHealthAura(ghoul), 0.25f * 500.0f, 0.01f);
    T_EQ(aart_art(ghoul, AART_GLOW), 1u);
    T_EQ(S_UnitHasAuraBuff(ghoul, AART_GLOW), true);
    T_EQ(S_CountAuraBuffs(ghoul, true), 1);
    edict_t *const others[] = { carrier, whole, footman, on_blight };
    FOR_LOOP(i, sizeof(others) / sizeof(*others)) {
        T_EQ(aart_art(others[i], AART_GLOW), 0u);
        T_EQ(S_UnitHasAuraBuff(others[i], AART_GLOW), false);
        if (others[i] != whole) T_FEQ(S_RegenerationHealthAura(others[i]), 0.0f, 0.001f);
    }
    /* Healed, the buff and its glow go. */
    ghoul->health.value = ghoul->health.max_value;
    aart_pass(AURA_UPDATE_MS);
    T_EQ(aart_art(ghoul, AART_GLOW), 0u);
    T_EQ(S_UnitHasAuraBuff(ghoul, AART_GLOW), false);
    aart_done();
}

/* `friend` without `self` leaves the carrier out: the probe's hurt Footman with Aoar gets no Boar and no life. */
TEST(wc3_aura_art, friend_without_self_leaves_the_carrier_out) {
    FOR_LOOP(self, 2) {
        aart_aura("Aoar", self ? "ground,organic,friend,self" : "ground,organic,friend", 1, 0);
        edict_t *carrier = aart_carrier(), *mate = aart_unit(0, 300, WPN_NORMAL);
        abilityLevel_t const *row = G_AbilityLevel(AART_RUNE, 1);
        T_EQ(S_RegenAuraReaches(carrier, carrier, row), self);
        T_EQ(S_RegenAuraReaches(carrier, mate, row), true);
        aart_done();
    }
}

/* 1.29.2 measures to the edge of the unit: 929 in and 933 out of 900 for a Footman (collision 31). */
TEST(wc3_aura_art, an_aura_reaches_the_units_edge) {
    static cstring_t const codes[] = { "AHad", "AUau", "Aasl", "Aoar" };
    FOR_LOOP(i, sizeof(codes) / sizeof(*codes)) {
        bool const enemy = i == 2;
        aart_aura(codes[i], enemy ? "ground,enemy" : "ground,friend", 0, 0);
        edict_t *carrier = aart_carrier();
        edict_t *in = aart_unit(enemy, AART_AREA + 29, WPN_NORMAL), *out = aart_unit(enemy, AART_AREA + 33, WPN_NORMAL);
        in->collision = out->collision = 31.0f;
        aart_pass(AART_FIRST);
        if (i == 3) {
            T_EQ(S_RegenAuraReaches(carrier, in, G_AbilityLevel(AART_RUNE, 1)), true);
            T_EQ(S_RegenAuraReaches(carrier, out, G_AbilityLevel(AART_RUNE, 1)), false);
        } else {
            T_EQ(S_UnitHasAuraBuff(in, AART_GLOW), true);
            T_EQ(S_UnitHasAuraBuff(out, AART_GLOW), false);
            float (*const value)(edict_t *) = i == 0 ? S_DevotionArmorBonus : S_UnholyMoveBonus;
            T_FEQ(enemy ? S_SlowAuraMoveReduction(in) : value(in), 0.25f, 0.001f);
            T_FEQ(enemy ? S_SlowAuraMoveReduction(out) : value(out), 0.0f, 0.001f);
        }
        aart_done();
    }
}

/* UnitCountBuffsEx and UnitRemoveBuffsEx with the aura option: Slow Aura's buff is negative, the others positive. */
TEST(wc3_aura_art, slow_auras_buff_counts_and_leaves_as_a_negative_one) {
    aart_aura("Aasl", "ground,enemy", 0, 0);
    aart_carrier();
    edict_t *foe = aart_unit(1, 300, WPN_NORMAL);
    aart_pass(AART_FIRST);
    T_EQ(S_CountAuraBuffs(foe, true), 0);
    T_EQ(S_CountAuraBuffs(foe, false), 1);
    S_RemoveAuraBuffs(foe, true);
    T_EQ(S_CountAuraBuffs(foe, false), 1);
    S_RemoveAuraBuffs(foe, false);
    T_EQ(S_CountAuraBuffs(foe, false), 0);
    T_FEQ(S_SlowAuraMoveReduction(foe), 0.0f, 0.001f);
    T_EQ(aart_art(foe, AART_GLOW), 0u);
    /* The source's next renewal gives it back. */
    aart_pass(AURA_UPDATE_MS);
    T_EQ(S_CountAuraBuffs(foe, false), 1);
    T_FEQ(S_SlowAuraMoveReduction(foe), 0.25f, 0.001f);
    aart_done();
}

TEST(wc3_aura_art, removing_command_aura_takes_its_bonus_until_the_next_renewal) {
    aart_aura("AOac", "ground,friend,self", 1, 1);
    aart_carrier();
    edict_t *mate = aart_unit(0, 300, WPN_NORMAL);
    aart_pass(AART_FIRST);
    T_EQ(S_CountAuraBuffs(mate, true), 1);
    T_FEQ(S_CommandAuraAttackBonus(mate), 0.25f, 0.001f);
    S_RemoveAuraBuffs(mate, true);
    T_EQ(S_CountAuraBuffs(mate, true), 0);
    T_EQ(aart_art(mate, AART_GLOW), 0u);
    T_FEQ(S_CommandAuraAttackBonus(mate), 0.0f, 0.001f);
    /* The art waits for its own 2 s, but not once a renewal gave the buff back: it is due until it has been drawn. */
    T_ASSERT(S_RegenerationAuraUpdateDue(mate));
    T_ASSERT(!S_RegenerationAuraUpdateDue(mate));
    level.time += 3 * AURA_CHECK_MS;
    T_FEQ(S_CommandAuraAttackBonus(mate), 0.25f, 0.001f);
    T_ASSERT(S_RegenerationAuraUpdateDue(mate));
    T_ASSERT(S_RegenerationAuraUpdateDue(mate));
    aart_pass(0);
    T_ASSERT(!S_RegenerationAuraUpdateDue(mate));
    T_EQ(aart_art(mate, AART_GLOW), 1u);
    T_EQ(S_CountAuraBuffs(mate, true), 1);
    T_FEQ(S_CommandAuraAttackBonus(mate), 0.25f, 0.001f);
    aart_done();
}
#endif
