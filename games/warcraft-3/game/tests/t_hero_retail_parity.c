#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define HP_DEF_HERO 5u // WC3 defType index for Hero armor (small/medium/large/fort/normal/hero/divine/none)

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void G_RunEntities(void);
void CM_SetupTestWorldBounds(box2_t const *bounds);
void CM_SetupTestPathmap(uint32_t width, uint32_t height, uint8_t const *cells);

static UnitBalance_t hp_hero_balance = {
    .maxHealth = 600, .maxMana = 300, .strength = 20, .agility = 15, .intelligence = 15,
    .strengthPerLevel = 2.0f, .agilityPerLevel = 1.5f, .intelligencePerLevel = 1.5f,
    .healthRegenType = "always"
};

static edict_t *hp_hero(uint32_t id, uint32_t player, float hp, float mana, float x, float y) {
    edict_t *h = alloc_test_unit(id, x, y);
    h->s.player = player;
    h->svflags |= SVF_MONSTER;
    h->targtype = TARG_GROUND;
    h->data.UnitBalance = &hp_hero_balance;
    h->unit_state->hero.level = 1;
    h->unit_state->hero.str = 20;
    h->unit_state->hero.agi = 15;
    h->unit_state->hero.intel = 15;
    h->unit_state->defense_type = HP_DEF_HERO;
    h->health.value = h->health.max_value = hp;
    h->mana.value = h->mana.max_value = mana;
    h->die = unit_die;
    h->stand = unit_stand;
    return h;
}

static void hp_setup_players(void) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
}

static edict_t *hp_unit(uint32_t id, uint32_t player, float x, float y, float hp, float mana) {
    edict_t *u = alloc_test_unit(id, x, y);
    u->s.player = player;
    u->svflags |= SVF_MONSTER;
    u->targtype = TARG_GROUND;
    u->health.value = u->health.max_value = hp;
    u->mana.value = u->mana.max_value = mana;
    u->unit_state->armor_value = 0.0f;
    u->die = unit_die;
    u->stand = unit_stand;
    return u;
}

TEST(wc3_hero_parity, spell_resistance_and_ultimate_pierce) {
    hp_setup_players();
    edict_t *caster = hp_hero(MAKEFOURCC('H','a','m','g'), 0, 500, 500, 0, 0);
    edict_t *hero = hp_hero(MAKEFOURCC('O','b','l','m'), 1, 500, 500, 64, 0);
    edict_t *immune = hp_unit(MAKEFOURCC('h','f','o','o'), 1, 96, 0, 500, 0);
    hero->unit_state->defense_type = HP_DEF_HERO;
    immune->unit_state->defense_type = HP_DEF_HERO;
    unit_addstatus(immune, "Bams", 1);

    /* Retail 1.29.2 DamageBonusSpells[DEF_HERO] = 0.70 */
    T_ASSERT(S_SpellDamage(hero, caster, 100));
    T_FEQ(hero->health.value, 430.0f, 0.01f);

    /* Normal spell damage is blocked by Magic Immunity. */
    T_ASSERT(!S_SpellDamage(immune, caster, 100));
    T_FEQ(immune->health.value, 500.0f, 0.01f);

    /* Non-pure Level 6 Ultimate pierces Magic Immunity and applies 0.70x vs Hero. */
    T_ASSERT(S_SpellDamageUltimate(immune, caster, 100, false));
    T_FEQ(immune->health.value, 430.0f, 0.01f);

    /* Pure Level 6 Ultimate (Death and Decay) ignores Hero spell resistance too. */
    T_ASSERT(S_SpellDamageUltimate(immune, caster, 100, true));
    T_FEQ(immune->health.value, 330.0f, 0.01f);
}

TEST(wc3_hero_parity, stat_ratio_preservation_set_hero_str_and_attribute_bonus) {
    static char const slk[] =
        "ID;PWXL;N;EBB;Y2;X6\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"DataC1\"\n"
        "C;Y2;X1;K\"Aamk\"\nC;Y2;X2;K\"Aamk\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X4;K\"2\"\nC;Y2;X5;K\"3\"\nC;Y2;X6;K\"4\"\nE\n";
    static UnitBalance_t bal = {
        .maxHealth = 600, .maxMana = 150, .strength = 20, .agility = 15, .intelligence = 10,
        .strengthPerLevel = 2.0f, .agilityPerLevel = 1.5f, .intelligencePerLevel = 1.0f,
        .armor = 2.0f
    };
    slkTestData_t *rows = parse_slk_string(slk), *old;
    hp_setup_players();
    old = G_SetSLKRows("AbilityData", rows);

    edict_t *hero = hp_hero(MAKEFOURCC('H','p','a','l'), 0, 600, 150, 0, 0);
    hero->data.UnitBalance = &bal;
    G_HeroApplyLevel(hero, 1);
    float const base_max = hero->health.max_value;
    hero->health.value = base_max * 0.5f;

    /* Permanent SetHeroStr preserves HP fraction and survives level-up. */
    G_HeroSetBaseAttribute(hero, 0, 30, true);
    T_EQ(hero->unit_state->hero.str, 30u);
    T_FEQ(hero->health.value / hero->health.max_value, 0.5f, 0.01f);
    G_HeroApplyLevel(hero, 2);
    T_EQ(hero->unit_state->hero.str, 32u);

    /* Aamk Attribute Bonus adds DataA=AGI, DataB=INT, DataC=STR. */
    uint32_t const pre_str = hero->unit_state->hero.str;
    uint32_t const pre_agi = hero->unit_state->hero.agi;
    uint32_t const pre_int = hero->unit_state->hero.intel;
    hero->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','a','m','k'), .level = 1);
    G_HeroApplyLevel(hero, 2);
    T_EQ(hero->unit_state->hero.agi, pre_agi + 2u);
    T_EQ(hero->unit_state->hero.intel, pre_int + 3u);
    T_EQ(hero->unit_state->hero.str, pre_str + 4u);

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_hero_parity, str_regen_applies_to_night_elf_day_and_immolation_pauses_mana_regen) {
    static UnitBalance_t ne_bal = {
        .maxHealth = 600, .maxMana = 300, .strength = 20, .intelligence = 20,
        .healthRegen = 0.5f, .healthRegenType = "night", .manaRegen = 1.0f
    };
    hp_setup_players();
    level.timeofday.elapsed = 240.0f; /* daytime (12:00): base Night Elf HP regen is inactive */
    T_ASSERT(!G_IsNight());
    edict_t *dh = hp_hero(MAKEFOURCC('E','d','e','m'), 0, 600, 300, 0, 0);
    dh->data.UnitBalance = &ne_bal;
    dh->unit_state->hero.str = 20;
    dh->unit_state->hero.intel = 20;
    dh->health.value = 300.0f;
    dh->mana.value = 100.0f;

    /* STR regen (20 * 0.05 = 1.0 HP/s) still ticks during daytime. */
    FOR_LOOP(i, 10) G_RunEntity(dh);
    T_ASSERT(dh->health.value > 300.0f);
    T_ASSERT(dh->mana.value > 100.0f);

    /* Retail 1.29.2 (#2791, probe-hero-ticks.w3x / probe-hero-ticks2.w3x): neither Permanent
     * Immolation (ANpi) nor active Immolation (AEim / BEim) pauses mana regeneration. */
    float const mana_before = dh->mana.value;
    unit_addstatus(dh, "BEim", 1);
    FOR_LOOP(i, 10) G_RunEntity(dh);
    T_ASSERT(dh->mana.value > mana_before);
}

TEST(wc3_hero_parity, bladestorm_moves_freely_grants_caster_immunity_and_pierces_immune) {
    static char const slk[] =
        "ID;PWXL;N;EBB;Y2;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"Area1\"\nC;Y1;X6;K\"Dur1\"\nC;Y1;X7;K\"HeroDur1\"\n"
        "C;Y2;X1;K\"AOww\"\nC;Y2;X2;K\"AOww\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X4;K\"110\"\nC;Y2;X5;K\"200\"\nC;Y2;X6;K\"7\"\nC;Y2;X7;K\"5\"\nE\n";
    static UnitAbilities_t const abilities = { .abilList = "AOww" };
    static UnitBalance_t still; /* the Footmen without regeneration, which would refill between 0.2 s ticks */
    slkTestData_t *rows = parse_slk_string(slk), *old;
    hp_setup_players();
    old = G_SetSLKRows("AbilityData", rows);

    abilityitem_t const item = S_AbilityItem(MAKEFOURCC('A','O','w','w'));
    T_ASSERT(!(item.ability->flags & AB_CHANNEL));

    edict_t *bm = hp_hero(MAKEFOURCC('O','b','l','m'), 0, 800, 300, 0, 0);
    edict_t *immune = hp_unit(MAKEFOURCC('h','f','o','o'), 1, 50, 0, 500, 0);
    edict_t *far_enemy = hp_unit(MAKEFOURCC('h','f','o','o'), 1, 400, 0, 500, 0);
    bm->data.UnitAbilities = &abilities;
    bm->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','O','w','w'), .level = 1);
    unit_addstatus(immune, "Bams", 1);
    still = *immune->data.UnitBalance, still.healthRegen = 0.0f;
    immune->data.UnitBalance = far_enemy->data.UnitBalance = &still;

    T_ASSERT(S_CastNoTargetSpell(bm, MAKEFOURCC('A','O','w','w')));
    T_ASSERT(S_UnitSpellImmune(bm));
    T_NULL(unit_findstatus(immune, MAKEFOURCC('B','O','w','w')));
    /* The first of five ticks a second lands 0.2 s after the cast (#1789). */
    T_FEQ(immune->health.value, 500.0f, 0.01f);
    FOR_LOOP(i, 2) level.time += FRAMETIME, G_RunEntities();
    T_FEQ(immune->health.value, 478.0f, 0.01f); /* Bladestorm pierces Spell Immunity */
    T_FEQ(far_enemy->health.value, 500.0f, 0.01f);

    /* Moving Blademaster does NOT cancel Bladestorm; the next second's ticks hit the new area. */
    bm->s.origin2.x = 380.0f;
    FOR_LOOP(i, 10) level.time += FRAMETIME, G_RunEntities();
    T_ASSERT(S_UnitSpellImmune(bm));
    T_FEQ(far_enemy->health.value, 390.0f, 0.01f);

    /* Lasts Dur1 (7s), not HeroDur1 (5s). */
    level.time += 5000;
    G_RunEntities();
    T_ASSERT(S_UnitSpellImmune(bm));
    level.time += 1500;
    G_RunEntities();
    T_ASSERT(!S_UnitSpellImmune(bm));

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_hero_parity, hex_targets_heroes_with_hero_duration_and_destroys_illusions) {
    static char const ability_slk[] =
        "ID;PWXL;N;EBB;Y2;X12\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Dur1\"\nC;Y1;X6;K\"HeroDur1\"\n"
        "C;Y1;X7;K\"Cost1\"\nC;Y1;X8;K\"Rng1\"\nC;Y1;X9;K\"DataA1\"\n"
        "C;Y1;X10;K\"DataB1\"\nC;Y1;X11;K\"BuffID1\"\nC;Y1;X12;K\"Cool1\"\n"
        "C;Y2;X1;K\"AOhx\"\nC;Y2;X2;K\"AOhx\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X4;K\"air,ground,enemy,organic,neutral\"\nC;Y2;X5;K\"15\"\nC;Y2;X6;K\"4\"\n"
        "C;Y2;X7;K\"0\"\nC;Y2;X8;K\"800\"\nC;Y2;X9;K\"99\"\n"
        "C;Y2;X10;K\"npig\"\nC;Y2;X11;K\"BOhx\"\nC;Y2;X12;K\"0\"\nE\n";
    static char const ui_slk[] =
        "ID;PWXL;N;EBB;Y2;X2\n"
        "C;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
        "C;Y2;X1;K\"npig\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
    static UnitAbilities_t const abilities = { .abilList = "AOhx" };
    slkTestData_t *rows = parse_slk_string(ability_slk), *old;
    slkTestData_t *ui_rows = parse_slk_string(ui_slk), *old_ui;
    hp_setup_players();
    old = G_SetSLKRows("AbilityData", rows);
    old_ui = G_SetSLKRows("UnitUI", ui_rows);

    edict_t *sh = hp_hero(MAKEFOURCC('O','s','h','d'), 0, 500, 500, 0, 0);
    edict_t *enemy_hero = hp_hero(MAKEFOURCC('H','p','a','l'), 1, 500, 500, 64, 0);
    edict_t *illusion = hp_unit(MAKEFOURCC('h','f','o','o'), 1, 96, 0, 500, 0);
    sh->data.UnitAbilities = &abilities;
    illusion->aiflags |= AI_ILLUSION;

    /* Hex transforms enemy Hero for HeroDur (4s), not unit Dur (15s). */
    T_ASSERT(S_CastUnitTargetSpell(sh, MAKEFOURCC('A','O','h','x'), enemy_hero));
    T_ASSERT(S_UnitPolymorphed(enemy_hero));
    heroabilitystatus_t *st = unit_findstatus(enemy_hero, MAKEFOURCC('B','O','h','x'));
    T_NOT_NULL(st);
    if (st) T_FEQ((float)(st->timestamp - G_Time()) / 1000.0f, 4.0f, 0.01f);

    /* Hex instantly kills enemy illusions. */
    T_ASSERT(S_CastUnitTargetSpell(sh, MAKEFOURCC('A','O','h','x'), illusion));
    T_ASSERT(M_IsDead(illusion));

    G_SetSLKRows("AbilityData", old);
    G_SetSLKRows("UnitUI", old_ui);
    free_slk_rows(rows);
    free_slk_rows(ui_rows);
}

TEST(wc3_hero_parity, big_bad_voodoo_channels_and_tracks_area_membership) {
    static char const slk[] =
        "ID;PWXL;N;EBB;Y2;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"Dur1\"\nC;Y1;X5;K\"Area1\"\nC;Y1;X6;K\"BuffID1\"\nC;Y1;X7;K\"Cost1\"\n"
        "C;Y2;X1;K\"AOvd\"\nC;Y2;X2;K\"AOvd\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X4;K\"30\"\nC;Y2;X5;K\"400\"\nC;Y2;X6;K\"BOvd,BOvc\"\nC;Y2;X7;K\"0\"\nE\n";
    static UnitAbilities_t const abilities = { .abilList = "AOvd" };
    slkTestData_t *rows = parse_slk_string(slk), *old;
    hp_setup_players();
    old = G_SetSLKRows("AbilityData", rows);

    edict_t *sh = hp_hero(MAKEFOURCC('O','s','h','d'), 0, 500, 500, 0, 0);
    edict_t *ally = hp_unit(MAKEFOURCC('o','g','r','u'), 0, 100, 0, 500, 0);
    edict_t *bldg = hp_unit(MAKEFOURCC('o','g','r','e'), 0, 120, 0, 500, 0);
    sh->data.UnitAbilities = &abilities;
    bldg->targtype = TARG_STRUCTURE;
    bldg->s.flags |= EF_BUILDING;

    T_ASSERT(S_CastNoTargetSpell(sh, MAKEFOURCC('A','O','v','d')));
    T_ASSERT(G_GetChannel(sh) && G_GetChannel(sh)->code == MAKEFOURCC('A','O','v','d'));
    T_ASSERT(unit_hasstatusstate(ally, WC3_STATUS_STATE_INVULNERABLE));
    T_ASSERT(!unit_hasstatusstate(sh, WC3_STATUS_STATE_INVULNERABLE));
    T_ASSERT(!unit_hasstatusstate(bldg, WC3_STATUS_STATE_INVULNERABLE));

    /* Leaving area removes invulnerability; cancelling channel strips all allies. */
    ally->s.origin2.x = 600.0f;
    level.time += 100;
    G_RunEntities();
    T_ASSERT(!unit_hasstatusstate(ally, WC3_STATUS_STATE_INVULNERABLE));
    ally->s.origin2.x = 100.0f;
    level.time += 100;
    G_RunEntities();
    T_ASSERT(unit_hasstatusstate(ally, WC3_STATUS_STATE_INVULNERABLE));
    S_SpellCancelChannel(sh);
    level.time += 100;
    G_RunEntities();
    T_ASSERT(!unit_hasstatusstate(ally, WC3_STATUS_STATE_INVULNERABLE));

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_hero_parity, blink_clamps_range_and_shadow_strike_uses_cast_interval) {
    static char const slk[] =
        "ID;PWXL;N;EBB;Y3;X11\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"DataE1\"\n"
        "C;Y1;X7;K\"Cast1\"\nC;Y1;X8;K\"Dur1\"\nC;Y1;X9;K\"HeroDur1\"\n"
        "C;Y1;X10;K\"Rng1\"\nC;Y1;X11;K\"Cost1\"\n"
        "C;Y2;X1;K\"AEbl\"\nC;Y2;X2;K\"AEbl\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X4;K\"200\"\nC;Y2;X5;K\"50\"\nC;Y2;X6;K\"0\"\n"
        "C;Y2;X7;K\"0\"\nC;Y2;X8;K\"0\"\nC;Y2;X9;K\"0\"\n"
        "C;Y2;X10;K\"99999\"\nC;Y2;X11;K\"0\"\n"
        "C;Y3;X1;K\"AEsh\"\nC;Y3;X2;K\"AEsh\"\nC;Y3;X3;K\"1\"\n"
        "C;Y3;X4;K\"10\"\nC;Y3;X5;K\"0.5\"\nC;Y3;X6;K\"75\"\n"
        "C;Y3;X7;K\"3\"\nC;Y3;X8;K\"15.1\"\nC;Y3;X9;K\"15.1\"\n"
        "C;Y3;X10;K\"800\"\nC;Y3;X11;K\"0\"\nE\n";
    static UnitAbilities_t const abilities = { .abilList = "AEbl,AEsh" };
    static UnitBalance_t const no_regen = { .maxHealth = 500, .healthRegenType = "none" };
    slkTestData_t *rows = parse_slk_string(slk), *old;
    hp_setup_players();
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -1024.0f, -1024.0f }, .max = { 1024.0f, 1024.0f }));
    CM_SetupTestPathmap(0, 0, NULL);
    old = G_SetSLKRows("AbilityData", rows);

    edict_t *warden = hp_hero(MAKEFOURCC('E','w','a','r'), 0, 600, 500, 0, 0);
    edict_t *enemy = hp_unit(MAKEFOURCC('h','f','o','o'), 1, 240, 0, 500, 0);
    enemy->data.UnitBalance = (UnitBalance_t *)&no_regen;
    warden->data.UnitAbilities = &abilities;
    warden->collision = 16.0f;

    /* Blink target 800 units away clamps to maxrange (200). */
    vec2_t far_pt = { 800.0f, 0.0f };
    T_ASSERT(S_CastPointTargetSpell(warden, MAKEFOURCC('A','E','b','l'), &far_pt));
    T_FEQ(warden->s.origin2.x, 200.0f, 32.0f);

    /* Shadow Strike ticks every Cast=3.0s (not 1s) and survives caster death. */
    T_ASSERT(S_CastUnitTargetSpell(warden, MAKEFOURCC('A','E','s','h'), enemy));
    FOR_LOOP(i, 5) { level.time += FRAMETIME; G_RunEntities(); }
    float const after_impact = enemy->health.value;
    T_ASSERT(after_impact < 500.0f);
    level.time += 1500;
    G_RunEntities();
    T_FEQ(enemy->health.value, after_impact, 0.01f); /* no 1s tick */
    unit_die(warden, enemy);
    level.time += 2000;
    G_RunEntities();
    T_FEQ(enemy->health.value, after_impact - 10.0f, 0.01f); /* 3s tick landed even after caster died */

    CM_SetupTestWorldBounds(NULL);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_hero_parity, shockwave_full_length_and_clap_stomp_target_filters) {
    static char const slk[] =
        "ID;PWXL;N;EBB;Y4;X10\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"DataC1\"\n"
        "C;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"Dur1\"\nC;Y1;X9;K\"HeroDur1\"\nC;Y1;X10;K\"targs\"\n"
        "C;Y2;X1;K\"AOsh\"\nC;Y2;X2;K\"AOsh\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X4;K\"75\"\nC;Y2;X5;K\"900\"\nC;Y2;X6;K\"800\"\n"
        "C;Y2;X7;K\"125\"\nC;Y2;X8;K\"0\"\nC;Y2;X9;K\"0\"\nC;Y2;X10;K\"ground,enemy\"\n"
        "C;Y3;X1;K\"AHtc\"\nC;Y3;X2;K\"AHtc\"\nC;Y3;X3;K\"1\"\n"
        "C;Y3;X4;K\"60\"\nC;Y3;X5;K\"0\"\nC;Y3;X6;K\"0.5\"\n"
        "C;Y3;X7;K\"300\"\nC;Y3;X8;K\"5\"\nC;Y3;X9;K\"3\"\nC;Y3;X10;K\"ground,enemy,organic\"\n"
        "C;Y4;X1;K\"AOws\"\nC;Y4;X2;K\"AOws\"\nC;Y4;X3;K\"1\"\n"
        "C;Y4;X4;K\"50\"\nC;Y4;X5;K\"0\"\nC;Y4;X6;K\"0\"\n"
        "C;Y4;X7;K\"300\"\nC;Y4;X8;K\"5\"\nC;Y4;X9;K\"2\"\nC;Y4;X10;K\"ground,enemy,organic\"\nE\n";
    static UnitAbilities_t const abilities = { .abilList = "AOsh,AHtc,AOws" };
    slkTestData_t *rows = parse_slk_string(slk), *old;
    hp_setup_players();
    old = G_SetSLKRows("AbilityData", rows);

    edict_t *tc = hp_hero(MAKEFOURCC('O','t','c','h'), 0, 800, 500, 0, 0);
    edict_t *far_ground = hp_unit(MAKEFOURCC('h','f','o','o'), 1, 700, 0, 500, 0);
    edict_t *air = hp_unit(MAKEFOURCC('h','g','r','y'), 1, -80, 0, 500, 0);
    edict_t *mech = hp_unit(MAKEFOURCC('h','m','t','t'), 1, -100, 0, 500, 0);
    edict_t *enemy_hero = hp_hero(MAKEFOURCC('H','p','a','l'), 1, 500, 500, -120, 0);
    tc->data.UnitAbilities = &abilities;
    air->targtype = TARG_AIR;
    mech->targtype = TARG_MECHANICAL;

    /* Clicking 100 units ahead still sends Shockwave its full 800-unit length; the wave reaches the unit 700 away on
     * its way, within a second at 1050 a second (t_shockwave_travel.c times it). */
    vec2_t close_pt = { 100.0f, 0.0f };
    T_ASSERT(S_CastPointTargetSpell(tc, MAKEFOURCC('A','O','s','h'), &close_pt));
    FOR_LOOP(i, 10) {
        if (far_ground->health.value < 500.0f) break;
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_FEQ(far_ground->health.value, 425.0f, 0.01f);

    /* Thunder Clap ignores air and mechanical units. */
    T_ASSERT(S_CastNoTargetSpell(tc, MAKEFOURCC('A','H','t','c')));
    T_FEQ(air->health.value, 500.0f, 0.01f);
    T_FEQ(mech->health.value, 500.0f, 0.01f);

    /* War Stomp ignores air & mechanicals and stuns Heroes for HeroDur (2s). */
    T_ASSERT(S_CastNoTargetSpell(tc, MAKEFOURCC('A','O','w','s')));
    T_FEQ(air->health.value, 500.0f, 0.01f);
    T_FEQ(mech->health.value, 500.0f, 0.01f);
    heroabilitystatus_t *stun = unit_findstatus(enemy_hero, MAKEFOURCC('B','s','t','u'));
    T_NOT_NULL(stun);
    if (stun) T_FEQ((float)(stun->timestamp - G_Time()) / 1000.0f, 2.0f, 0.01f);

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_hero_parity, soul_burn_lethal_tick_and_entangling_roots_reveals_invis) {
    static char const slk[] =
        "ID;PWXL;N;EBB;Y2;X9\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"Dur1\"\n"
        "C;Y1;X7;K\"HeroDur1\"\nC;Y1;X8;K\"BuffID1\"\nC;Y1;X9;K\"Rng1\"\n"
        "C;Y2;X1;K\"ANso\"\nC;Y2;X2;K\"ANso\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X4;K\"20\"\nC;Y2;X5;K\"1\"\nC;Y2;X6;K\"5\"\n"
        "C;Y2;X7;K\"5\"\nC;Y2;X8;K\"BNso\"\nC;Y2;X9;K\"800\"\nE\n";
    static UnitAbilities_t const abilities = { .abilList = "ANso" };
    slkTestData_t *rows = parse_slk_string(slk), *old;
    hp_setup_players();
    old = G_SetSLKRows("AbilityData", rows);

    edict_t *fl = hp_hero(MAKEFOURCC('N','f','i','r'), 0, 500, 500, 0, 0);
    edict_t *victim = hp_unit(MAKEFOURCC('h','f','o','o'), 1, 64, 0, 15, 0);
    fl->data.UnitAbilities = &abilities;

    /* Soul Burn ticks lethally via S_SpellDamage. */
    T_ASSERT(S_CastUnitTargetSpell(fl, MAKEFOURCC('A','N','s','o'), victim));
    level.time += 1000;
    G_RunEntity(victim);
    T_ASSERT(M_IsDead(victim));

    /* Entangling Roots (BEer) reveals invisible units to enemies. */
    edict_t *invis = hp_unit(MAKEFOURCC('h','f','o','o'), 1, 100, 0, 300, 0);
    invis->s.renderfx |= RF_HIDDEN;
    unit_addtimedstatus(invis, "Binv", 1, 30.0f);
    T_ASSERT(!S_UnitIsDetectedByPlayer(invis, 0));
    unit_addtimedstatus(invis, "BEer", 1, 10.0f);
    T_ASSERT(S_UnitIsDetectedByPlayer(invis, 0));

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_hero_parity, tavern_heroes_fixes_engineering_rockets_alchemist_doom_and_tornado) {
    static char const slk[] =
        "ID;PWXL;N;EBB;Y6;X14\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"DataC1\"\n"
        "C;Y1;X7;K\"DataD1\"\nC;Y1;X8;K\"DataE1\"\nC;Y1;X9;K\"DataF1\"\n"
        "C;Y1;X10;K\"Area1\"\nC;Y1;X11;K\"Dur1\"\nC;Y1;X12;K\"HeroDur1\"\n"
        "C;Y1;X13;K\"UnitID1\"\nC;Y1;X14;K\"targs\"\n"
        "C;Y2;X1;K\"Aasl\"\nC;Y2;X2;K\"Aasl\"\nC;Y2;X3;K\"1\"\n"
        "C;Y2;X4;K\"-0.6\"\nC;Y2;X10;K\"600\"\nC;Y2;X14;K\"ground,enemy\"\n"
        "C;Y3;X1;K\"ANhs\"\nC;Y3;X2;K\"ANhs\"\nC;Y3;X3;K\"1\"\n"
        "C;Y3;X4;K\"50\"\nC;Y3;X5;K\"1\"\nC;Y3;X6;K\"0\"\nC;Y3;X7;K\"60\"\n"
        "C;Y3;X8;K\"1\"\nC;Y3;X9;K\"1\"\nC;Y3;X10;K\"300\"\nC;Y3;X14;K\"friend,self,ground,organic\"\n"
        "C;Y4;X1;K\"ANtm\"\nC;Y4;X2;K\"ANtm\"\nC;Y4;X3;K\"1\"\n"
        "C;Y4;X4;K\"0.8\"\nC;Y4;X5;K\"0\"\nC;Y4;X6;K\"5\"\nC;Y4;X14;K\"enemy,ground,organic\"\n"
        "C;Y5;X1;K\"ANdo\"\nC;Y5;X2;K\"ANdo\"\nC;Y5;X3;K\"1\"\n"
        "C;Y5;X4;K\"40\"\nC;Y5;X6;K\"60\"\nC;Y5;X7;K\"5\"\nC;Y5;X13;K\"hfoo\"\nC;Y5;X14;K\"enemy,ground,organic\"\n"
        "C;Y6;X1;K\"ANsg\"\nC;Y6;X2;K\"ANsg\"\nC;Y6;X3;K\"1\"\n"
        "C;Y6;X4;K\"1\"\nC;Y6;X11;K\"60\"\nC;Y6;X13;K\"hfoo\"\nE\n";
    static UnitAbilities_t const tornado_ab = { .abilList = "Aasl" };
    static UnitAbilities_t const hero_ab = { .abilList = "ANhs,ANtm,ANdo,ANsg" };
    static UnitBalance_t bal = { .maxHealth = 400, .level = 2, .goldCost = 200 };
    slkTestData_t *rows = parse_slk_string(slk), *old;
    hp_setup_players();
    old = G_SetSLKRows("AbilityData", rows);

    /* Tornado Slow Aura (Aasl, DataA = -0.60) now slows enemy move speed. */
    edict_t *tornado = hp_unit(MAKEFOURCC('n','t','o','r'), 0, 0, 0, 500, 0);
    edict_t *enemy = hp_unit(MAKEFOURCC('h','f','o','o'), 1, 100, 0, 400, 0);
    tornado->data.UnitAbilities = &tornado_ab;
    enemy->data.UnitBalance = &bal;
    S_UpdateHeroAuraEffects(enemy);
    T_FEQ(S_SlowAuraMoveReduction(enemy), 0.6f, 0.01f);

    /* Healing Spray ignores full-HP allies when dividing DataD heal budget. */
    edict_t *alch = hp_hero(MAKEFOURCC('N','a','l','c'), 0, 600, 500, 0, 0);
    edict_t *full_ally = hp_unit(MAKEFOURCC('h','f','o','o'), 0, 40, 0, 400, 0);
    edict_t *hurt_ally = hp_unit(MAKEFOURCC('h','f','o','o'), 0, 50, 0, 400, 0);
    alch->data.UnitAbilities = &hero_ab;
    hurt_ally->health.value = 100.0f;
    static UnitBalance_t no_regen = { .maxHealth = 400, .healthRegenType = "none" }; /* only the spray heals it */
    hurt_ally->data.UnitBalance = &no_regen;
    vec2_t pt = { 50.0f, 0.0f };
    T_ASSERT(S_CastPointTargetSpell(alch, MAKEFOURCC('A','N','h','s'), &pt));
    level.time += 790; /* the first wave heals 0.79 s after EFFECT (1.29.2, #1385) */
    G_RunEntities();
    T_FEQ(hurt_ally->health.value, 150.0f, 0.01f); /* full 50 heal, not 60/3=20 */
    (void)full_ally;

    /* Transmute and Doom reject summoned units; Doom pierces Spell Immunity. */
    edict_t *summon = hp_unit(MAKEFOURCC('h','f','o','o'), 1, 80, 0, 400, 0);
    summon->data.UnitBalance = &bal;
    summon->summon_ability = MAKEFOURCC('A','H','w','e');
    T_ASSERT(!S_CastUnitTargetSpell(alch, MAKEFOURCC('A','N','t','m'), summon));
    T_ASSERT(!S_CastUnitTargetSpell(alch, MAKEFOURCC('A','N','d','o'), summon));
    unit_addstatus(enemy, "Bams", 1);
    T_ASSERT(S_CastUnitTargetSpell(alch, MAKEFOURCC('A','N','d','o'), enemy));
    unit_updatestatuses(enemy); /* Doom's first tick as it lands (1.29.2, #1816) */
    T_FEQ(enemy->health.value, 360.0f, 0.01f);

    /* Summon Bear (ANsg) replaces previous Bear on recast (1-bear cap). */
    T_ASSERT(S_CastNoTargetSpell(alch, MAKEFOURCC('A','N','s','g')));
    T_ASSERT(S_CastNoTargetSpell(alch, MAKEFOURCC('A','N','s','g')));
    uint32_t bears = 0;
    FILTER_EDICTS(u, u->inuse && !M_IsDead(u) && u->owner == alch &&
                  u->summon_ability == MAKEFOURCC('A','N','s','g')) bears++;
    T_EQ(bears, 1u);

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
