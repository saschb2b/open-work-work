#ifdef BZ_TESTS

/* Hex and Polymorph take effect at the order (issue #1377). Retail 1.29.2 (build/retail/hexpoly.j): a Shadow Hunter's
 * Hex and a Sorceress's Polymorph fired CHANNEL, CAST and EFFECT at the order, the casters' castpt (0.3 s, 0.45 s)
 * skipped, then held their whole castbsw (1.07 s, 1.08 s) to FINISH and ENDCAST. The engine waited the castpt first. */

#include "test.h"
#include "../skills/s_skills.h"

#define HCP_START 1000u // milliseconds; level.time when every test orders
#define HCP_POINT 0.3f // seconds; the caster's castpt, the Shadow Hunter's, which retail skipped
#define HCP_SWING 1.07f // seconds; the caster's castbsw, the Shadow Hunter's, which retail held
#define HCP_MANA 500.0f // mana; the caster's, above either spell's cost
#define HCP_HELD 10u // frames; 1.0 s, inside the backswing
#define HCP_DONE 13u // frames; 1.3 s, past the backswing

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Hex (AOhx) and Polymorph (Aply) rank 1 as 1.29.2 has them, with the cost, range and critter they need. */
static char const hcp_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Dur1\"\nC;X5;K\"HeroDur1\"\nC;X6;K\"Cost1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"levels\"\n"
    "C;X1;Y2;K\"AOhx\"\nC;X2;K\"AOhx\"\nC;X3;K\"air,ground,enemy,organic,neutral\"\nC;X4;K15\nC;X5;K4\nC;X6;K70\n"
    "C;X7;K800\nC;X8;K99\nC;X9;K\"npig\"\nC;X10;K\"BOhx\"\nC;X11;K1\n"
    "C;X1;Y3;K\"Aply\"\nC;X2;K\"Aply\"\nC;X3;K\"air,ground,enemy,organic,neutral\"\nC;X4;K20\nC;X5;K0\nC;X6;K200\n"
    "C;X7;K500\nC;X8;K0\nC;X9;K\"nshe\"\nC;X10;K\"Bply\"\nC;X11;K1\n"
    "E\n";
/* The two critter forms, each with a model the fixture MPQ carries. */
static char const hcp_unit_ui[] =
    "ID;PWXL;N;EBB;Y3;X2\n"
    "C;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"npig\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"nshe\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
static char const hcp_profile[] = "[AOhx]\nOrder=hex\n[Aply]\nOrder=polymorph\n";
static UnitAbilities_t const hcp_spells = { .abilList = "AOhx,Aply" };

static edict_t *hcp_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ent->spawn_time = G_Time(); ent->svflags |= SVF_MONSTER; ent->s.player = player; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; unit_stand(ent);
    return ent;
}

static void hcp_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

/* Ordered at an enemy in front of it, the caster spends the mana on the order's first frame, then stands in its
 * backswing for the whole castbsw. */
static void hcp_cast(cstring_t order) {
    slkTestData_t *rows = parse_slk_string(hcp_abilities), *old, *ui = parse_slk_string(hcp_unit_ui), *old_ui;
    edict_t *caster, *enemy;
    UnitData_t data;

    reset_entities(); setup_test_world(); level.time = HCP_START;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", rows), old_ui = G_SetSLKRows("UnitUI", ui);
    T_ASSERT(G_TestPushAbilityConfig(hcp_profile));
    caster = hcp_unit(0, 0), enemy = hcp_unit(1, 250);
    caster->data.UnitAbilities = &hcp_spells;
    caster->mana.value = caster->mana.max_value = HCP_MANA;
    caster->s.angle = 0.0f;
    data = *caster->data.UnitData, data.castPoint = HCP_POINT, data.castBackSwing = HCP_SWING;
    caster->data.UnitData = &data;
    unit_learnability(caster, MAKEFOURCC('A','O','h','x'));
    T_ASSERT(unit_issuetargetorder(caster, order, enemy));
    hcp_run(1);
    T_ASSERT(caster->mana.value < HCP_MANA); /* the effect, no castpt waited */
    hcp_run(HCP_HELD - 1);
    T_ASSERT(S_SpellIsCasting(caster)); /* the backswing is kept */
    hcp_run(HCP_DONE - HCP_HELD);
    T_ASSERT(!S_SpellIsCasting(caster));
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old), G_SetSLKRows("UnitUI", old_ui);
    free_slk_rows(rows), free_slk_rows(ui);
}

TEST(wc3_hex_cast_point, hex_takes_effect_at_the_order) { hcp_cast("hex"); }
TEST(wc3_hex_cast_point, polymorph_takes_effect_at_the_order) { hcp_cast("polymorph"); }

#endif
