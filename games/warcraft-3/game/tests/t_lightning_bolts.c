#ifdef BZ_TESTS
/*
 * t_lightning_bolts.c - the lives, fades and ends of lightning bolts (#3165, docs/games/warcraft-3/lightning.md),
 * measured on 1.29.2 with tools/parity/probes/input-lightning-spells.j and input-lightning-ground.j.
 */
#include "t_utils.h"
#include "games/warcraft-3/common/weather.h"

bool G_TestPushAbilityConfig(cstring_t text);
void G_TestPopAbilityConfig(void);

#define LBOLT_LAUNCH_X 10.0f   // world units to the caster's right
#define LBOLT_LAUNCH_Y 100.0f  // world units ahead of the caster
#define LBOLT_LAUNCH_Z 120.0f  // world units above the caster's feet
#define LBOLT_IMPACT_Z 55.0f   // world units above the target's feet

/* Values no stock row has, so a constant in the code cannot pass for one read from the table. */
static char const lbolt_abilities[] =
    "ID;PWXL;N;EBB;Y8;X12\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"DataC1\"\nC;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"Rng1\"\nC;Y1;X9;K\"Dur1\"\nC;Y1;X10;K\"HeroDur1\"\n"
    "C;Y1;X11;K\"BuffID1\"\nC;Y1;X12;K\"Cost1\"\n"
    "C;Y2;X1;K\"AOcl\"\nC;Y2;X2;K\"AOcl\"\nC;Y2;X3;K\"ground,enemy\"\nC;Y2;X4;K10\nC;Y2;X5;K2\nC;Y2;X7;K500\nC;Y2;X8;K900\n"
    "C;Y3;X1;K\"ANfd\"\nC;Y3;X2;K\"ANfd\"\nC;Y3;X3;K\"ground,enemy\"\nC;Y3;X4;K0.25\nC;Y3;X5;K0.8\nC;Y3;X6;K130\nC;Y3;X8;K900\n"
    "C;Y4;X1;K\"AEmb\"\nC;Y4;X2;K\"AEmb\"\nC;Y4;X3;K\"ground,enemy\"\nC;Y4;X4;K20\nC;Y4;X5;K0.25\nC;Y4;X6;K0.6\nC;Y4;X8;K900\n"
    "C;Y5;X1;K\"AHdr\"\nC;Y5;X2;K\"AHdr\"\nC;Y5;X3;K\"ground,enemy\"\nC;Y5;X5;K10\nC;Y5;X8;K900\nC;Y5;X9;K5\nC;Y5;X10;K5\n"
    "C;Y6;X1;K\"Alit\"\nC;Y6;X2;K\"Alit\"\nC;Y6;X4;K0.35\nC;Y6;X5;K0.3\n"
    "C;Y7;X1;K\"Amfl\"\nC;Y7;X2;K\"Amfl\"\nC;Y7;X3;K\"ground,enemy\"\nC;Y7;X4;K7\nC;Y7;X5;K2\nC;Y7;X6;K70\n"
    "C;Y7;X7;K750\nC;Y7;X9;K30\nC;Y7;X10;K30\nC;Y7;X11;K\"Bmfl\"\n"
    "C;Y8;X1;K\"ANfl\"\nC;Y8;X2;K\"ANfl\"\nC;Y8;X3;K\"ground,enemy\"\nC;Y8;X4;K10\nC;Y8;X5;K1\nC;Y8;X7;K125\nC;Y8;X8;K900\n"
    "C;Y8;X9;K0.5\nC;Y8;X12;K25\nE\n";
static char const lbolt_config[] =
    "[AOcl]\nLightningEffect=CLPB,CLSB\n[ANfd]\nLightningEffect=AFOD\n[AEmb]\nLightningEffect=MBUR\n"
    "[AHdr]\nLightningEffect=DRAB,DRAL,DRAM\n[Alit]\nLightningEffect=CHIM\n[Bmfl]\nLightningEffect=MFPB\n"
    "[ANfl]\nLightningEffect=FORK\n";
static char const lbolt_weapons[] =
    "ID;PWXL;N;EBB;Y3;X16\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
    "C;Y1;X10;K\"dmgpt1\"\nC;Y1;X11;K\"backSw1\"\nC;Y1;X12;K\"launchX\"\nC;Y1;X13;K\"launchY\"\nC;Y1;X14;K\"launchZ\"\n"
    "C;Y1;X15;K\"impactZ\"\nC;Y1;X16;K\"dice1\"\n"
    "C;Y2;X1;K\"hgry\"\nC;Y2;X2;K1\nC;Y2;X3;K\"ground,structure,debris,item,ward\"\nC;Y2;X4;K\"normal\"\n"
    "C;Y2;X5;K\"missile\"\nC;Y2;X6;K1\nC;Y2;X7;K600\nC;Y2;X8;K5.0\nC;Y2;X9;K600\nC;Y2;X10;K0.5\nC;Y2;X11;K0.5\n"
    "C;Y2;X12;K10\nC;Y2;X13;K100\nC;Y2;X14;K120\nC;Y2;X15;K55\nC;Y2;X16;K1\n"
    "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K0\nC;Y3;X3;K\"_\"\nC;Y3;X4;K\"normal\"\nC;Y3;X5;K\"_\"\nC;Y3;X15;K55\nE\n";

typedef struct {
    slkTestData_t *rows, *old, *weapons, *old_weapons;
    edict_t *caster, *target, *next;
} lboltFix_t;

/* A caster of player 0 at the origin and two units of player 1 at 300 and 400, all at height 30. */
static void lbolt_begin(lboltFix_t *fix) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.lightning_effects, 0, sizeof(level.lightning_effects));
    memset(level.weather_effects, 0, sizeof(level.weather_effects));
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(lbolt_abilities), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    fix->weapons = parse_slk_string(lbolt_weapons), fix->old_weapons = G_SetSLKRows("UnitWeapons", fix->weapons);
    T_ASSERT(G_TestPushAbilityConfig(lbolt_config));
    fix->caster = alloc_test_unit(MAKEFOURCC('h','g','r','y'), 0, 0);
    fix->target = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 300, 0);
    fix->next = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 400, 0);
    edict_t *const all[] = { fix->caster, fix->target, fix->next };
    FOR_LOOP(i, 3) {
        all[i]->s.player = i > 0, all[i]->svflags |= SVF_MONSTER, all[i]->targtype = TARG_GROUND;
        all[i]->s.origin.z = 30, all[i]->s.radius = 40;
        all[i]->health.value = all[i]->health.max_value = 500;
        all[i]->mana.value = all[i]->mana.max_value = 200;
        all[i]->stand = unit_stand;
    }
}

static void lbolt_end(lboltFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("UnitWeapons", fix->old_weapons), G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->weapons), free_slk_rows(fix->rows);
    memset(level.lightning_effects, 0, sizeof(level.lightning_effects));
    reset_entities(); setup_test_world();
}

static bool lbolt_cast(lboltFix_t *fix, cstring_t code) {
    fix->caster->unit_state->ranks[0] = MAKE(heroability_t, .code = FS_SLKKey(code), .level = 1);
    return S_CastUnitTargetSpell(fix->caster, FS_SLKKey(code), fix->target);
}

/* The bolt of one LightningData row as a recorder's client is sent it at `time`, or a zero one when it is sent none. */
static lightningEffect_t lbolt_sent(uint32_t time, cstring_t row) {
    static uint8_t data[MAX_GAME_DATAGRAM_SIZE];
    uint16_t header, count;
    uint8_t const *at = data + sizeof(header);
    lightningEffect_t bolt;
    level.time = time;
    T_ASSERT(G_WriteClientDatagram(NULL, data, sizeof(data)) >= sizeof(header));
    memcpy(&header, data, sizeof(header));
    if (!(header & BZ_GAME_DATAGRAM_LIGHTNING)) return (lightningEffect_t){ 0 };
    memcpy(&count, at, sizeof(count)), at += sizeof(count);
    for (; count; count--, at += sizeof(bolt)) {
        memcpy(&bolt, at, sizeof(bolt));
        if (bolt.effect_id == FS_SLKKey(row)) return bolt;
    }
    return (lightningEffect_t){ 0 };
}

static void lbolt_at(vec3_t got, float x, float y, float z) {
    T_FEQ(got.x, x, 0.01f); T_FEQ(got.y, y, 0.01f); T_FEQ(got.z, z, 0.01f);
}

/* The bolt stood at full brightness for 1.44 s and faded on the client until 2 s; 1.29.2's is half as bright after half
 * a second and gone after one. */
TEST(wc3_lightning_bolts, chain_lightning_fades_from_its_first_tick_and_lasts_a_second) {
    lboltFix_t fix;
    lbolt_begin(&fix);
    T_ASSERT(lbolt_cast(&fix, "AOcl"));
    T_EQ(lbolt_sent(1000, "CLPB").color.a, 255);
    T_EQ(lbolt_sent(1100, "CLPB").color.a, 229);
    T_EQ(lbolt_sent(1500, "CLPB").color.a, 127);
    T_EQ(lbolt_sent(1900, "CLPB").color.a, 25);
    T_EQ(lbolt_sent(2000, "CLPB").handle, 0u);
    lbolt_end(&fix);
}

/* Both ends lay half a selection radius above the units' feet. */
TEST(wc3_lightning_bolts, a_spell_bolt_runs_from_the_launch_point_to_the_impact_point_and_follows_them) {
    lboltFix_t fix;
    lbolt_begin(&fix);
    T_ASSERT(lbolt_cast(&fix, "AOcl"));
    fix.caster->s.angle = (float)M_PI / 2; /* north: 100 ahead is +y, 10 to the right is +x */
    lightningEffect_t bolt = lbolt_sent(1000, "CLPB");
    lbolt_at(bolt.source, LBOLT_LAUNCH_X, LBOLT_LAUNCH_Y, 30 + LBOLT_LAUNCH_Z);
    lbolt_at(bolt.target, 300, 0, 30 + LBOLT_IMPACT_Z);
    fix.caster->s.angle = 0, fix.caster->s.origin.x = 50, fix.target->s.origin.y = 70;
    bolt = lbolt_sent(1100, "CLPB");
    lbolt_at(bolt.source, 50 + LBOLT_LAUNCH_Y, -LBOLT_LAUNCH_X, 30 + LBOLT_LAUNCH_Z);
    lbolt_at(bolt.target, 300, 70, 30 + LBOLT_IMPACT_Z);
    lbolt_end(&fix);
}

/* A jump leaves the unit that was struck where it was struck, not where that unit would shoot from. */
TEST(wc3_lightning_bolts, a_chain_jump_runs_between_the_impact_points) {
    lboltFix_t fix;
    lbolt_begin(&fix);
    T_ASSERT(lbolt_cast(&fix, "AOcl"));
    level.time = 1300; G_RunEntities();
    level.time = 1600; G_RunEntities();
    fix.target->s.origin.z = fix.next->s.origin.z = 30; /* the harness puts walkers on its flat ground */
    lightningEffect_t const bolt = lbolt_sent(1600, "CLSB");
    T_ASSERT(bolt.handle != 0);
    lbolt_at(bolt.source, 300, 0, 30 + LBOLT_IMPACT_Z);
    lbolt_at(bolt.target, 400, 0, 30 + LBOLT_IMPACT_Z);
    lbolt_end(&fix);
}

/* It drew no bolt, and dealt DataA (0.25, the graphic's delay) as its damage: none. */
TEST(wc3_lightning_bolts, finger_of_death_deals_data_c_under_a_bolt_that_keeps_its_brightness) {
    lboltFix_t fix;
    lbolt_begin(&fix);
    T_ASSERT(lbolt_cast(&fix, "ANfd"));
    T_FEQ(fix.target->health.value, 500 - 130, 0.001f);
    T_EQ(lbolt_sent(1000, "AFOD").color.a, 255);
    T_EQ(lbolt_sent(1700, "AFOD").color.a, 255);
    T_EQ(lbolt_sent(1800, "AFOD").handle, 0u);
    lbolt_end(&fix);
}

TEST(wc3_lightning_bolts, mana_burn_fades_over_data_c) {
    lboltFix_t fix;
    lbolt_begin(&fix);
    T_ASSERT(lbolt_cast(&fix, "AEmb"));
    T_EQ(lbolt_sent(1300, "MBUR").color.a, 127);
    T_EQ(lbolt_sent(1600, "MBUR").handle, 0u);
    lbolt_end(&fix);
}

/* It fades at a Chain Lightning's rate, and Dur cuts it off before it is dark. */
TEST(wc3_lightning_bolts, forked_lightning_ends_with_its_duration) {
    lboltFix_t fix;
    lbolt_begin(&fix);
    T_ASSERT(lbolt_cast(&fix, "ANfl"));
    T_EQ(lbolt_sent(1400, "FORK").color.a, 153);
    T_EQ(lbolt_sent(1500, "FORK").handle, 0u);
    lbolt_end(&fix);
}

/* Only Life Drain drew its bolt. */
TEST(wc3_lightning_bolts, siphon_mana_holds_the_mana_bolt_while_it_channels) {
    lboltFix_t fix;
    lbolt_begin(&fix);
    T_ASSERT(lbolt_cast(&fix, "AHdr"));
    T_EQ(lbolt_sent(1000, "DRAM").color.a, 255);
    T_EQ(lbolt_sent(4000, "DRAM").color.a, 255);
    level.time = 1100;
    order_stop(fix.caster);
    G_RunEntities();
    T_EQ(lbolt_sent(1100, "DRAM").handle, 0u);
    lbolt_end(&fix);
}

/* The flare struck its victim unseen. */
TEST(wc3_lightning_bolts, mana_flare_strikes_the_caster_with_the_bolt_of_its_buff) {
    lboltFix_t fix;
    lbolt_begin(&fix);
    fix.caster->unit_state->ranks[0] = MAKE(heroability_t, .code = FS_SLKKey("Amfl"), .level = 1);
    T_ASSERT(S_SpellApplyTimedStatusFromAbility(fix.caster, FS_SLKKey("Amfl"), 1, "Bmfl", 30) != NULL);
    S_ManaFlareOnCast(fix.target, FS_SLKKey("ANfl"), 1);
    T_ASSERT(fix.target->health.value < 500);
    lightningEffect_t const bolt = lbolt_sent(1100, "MFPB");
    T_EQ(bolt.color.a, 229);
    lbolt_at(bolt.source, LBOLT_LAUNCH_Y, -LBOLT_LAUNCH_X, 30 + LBOLT_LAUNCH_Z);
    lbolt_at(bolt.target, 300, 0, 30 + LBOLT_IMPACT_Z);
    lbolt_end(&fix);
}

/* 1.29.2's Archer, Thunder Lizard and Chimaera with Lightning Attack shoot no missile: the bolt appears at the damage
 * point and the hit lands DataA after it. Ours flew the missile (this one 5 s) and drew the bolt at the hit. */
TEST(wc3_lightning_bolts, lightning_attack_draws_its_bolt_for_the_missile) {
    static char const profile[] =
        "ID;PWXL;N;EBB;Y2;X2\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"Missilespeed\"\nC;Y2;X1;K\"hgry\"\nC;Y2;X2;K70\nE\n";
    static char const units[] =
        "ID;PWXL;N;EBB;Y3;X3\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
        "C;Y2;X1;K\"hgry\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\n"
        "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\nE\n";
    slkTestData_t *speed = parse_slk_string(profile), *data = parse_slk_string(units);
    lboltFix_t fix;
    uint32_t bolt = 0, hit = 0;
    edict_t *foe = NULL;
    lbolt_begin(&fix);
    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *old_speed = G_SetProfileRows(speed), *old_data = G_SetSLKRows("UnitData", data);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local unit u = CreateUnit(Player(0), 'hgry', 0.0, 0.0, 0.0)\n"
        "    local unit t = CreateUnit(Player(1), 'hfoo', 450.0, 0.0, 180.0)\n"
        "    call UnitAddAbility(u, 'Alit')\n"
        "    call PauseUnit(t, true)\n"
        "    call IssueTargetOrder(u, \"attack\", t)\n"
        "endfunction\n"));
    FILTER_EDICTS(ent, ent->class_id == MAKEFOURCC('h','f','o','o')) foe = ent;
    T_NOT_NULL(foe);
    level.started = level.scriptsStarted = true;
    for (uint32_t i = 0; foe && !hit && i < 20; i++) {
        level.time += FRAMETIME;
        globals.RunFrame();
        if (!bolt && level.lightning_effects[0].inuse) {
            bolt = level.time;
            T_EQ(level.lightning_effects[0].state.effect_id, FS_SLKKey("CHIM"));
            T_EQ(level.lightning_effects[0].state.end_time - level.time, 300u);
            FILTER_EDICTS(ent, ent->movetype == MOVETYPE_FLYMISSILE) T_EQ(ent->s.model, 0u);
        }
        if (foe->health.value < foe->health.max_value) hit = level.time;
    }
    T_EQ(bolt, 1500u); /* the damage point */
    T_EQ(hit, 1800u);  /* 0.35 s of flight, whose first tenth is the launch frame's (t_missile_launch_point.c) */
    G_SetSLKRows("UnitData", old_data), G_SetProfileRows(old_speed);
    free_slk_rows(data), free_slk_rows(speed);
    lbolt_end(&fix);
}

/* Height 0 put a script's bolt under the hills and over the valleys, and a moved one kept its height. */
TEST(wc3_lightning_bolts, a_script_bolt_without_a_height_lies_on_the_ground) {
    setup_test_world();
    memset(level.lightning_effects, 0, sizeof(level.lightning_effects));
    war3mapVertex_t *v = world.map->vertices;
    v[0] = (war3mapVertex_t){ .level = 2, .accurate_height = 8192 - 192 * 4 };
    v[1] = v[0], v[2] = v[0];
    v[2].accurate_height = 8192 + 128 * 4;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local lightning l = AddLightning(\"CLPB\", false, 0.0, 0.0, 192.0, 0.0)\n"
        "    set l = AddLightningEx(\"CLSB\", false, 0.0, 0.0, 5.0, 64.0, 0.0, 6.0)\n"
        "    call MoveLightning(l, false, 192.0, 0.0, 32.0, 0.0)\n"
        "endfunction\n"));
    lbolt_at(level.lightning_effects[0].state.source, 0, 0, -192);
    lbolt_at(level.lightning_effects[0].state.target, 192, 0, -32);
    lbolt_at(level.lightning_effects[1].state.source, 192, 0, -32);
    lbolt_at(level.lightning_effects[1].state.target, 32, 0, -192);
    memset(level.lightning_effects, 0, sizeof(level.lightning_effects));
    setup_test_world();
}
#endif
