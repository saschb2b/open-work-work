#ifdef BZ_TESTS

/* The options of Channel (ANcl), the base custom maps build their dummy and trigger spells on, as measured in 1.29.2
 * (docs/games/warcraft-3/spell-cast-phases.md#channel-options). Disable Other Abilities (DataE, 1 in the stock row,
 * so every custom Channel has it unless the map clears it) refuses every order from the cast point to the channel's
 * end: other spells, items, move, attack, a recast; a stop is accepted and changes nothing. Without it a move cuts the
 * channel. Universal Spell (DataC bit 8) targets spell-immune units; Physical Spell (bit 4) cannot target ethereal
 * ones. Every option but Visible and the follow-through was ignored before (issue #597). */

#include "test.h"
#include "../skills/s_skills.h"

#define CHO(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define CHO_LOCK CHO('A', '0', 'D', 'O') /* no target; Disable Other Abilities from the stock row */
#define CHO_FREE CHO('A', '0', 'D', 'F') /* no target; Disable Other Abilities cleared */
#define CHO_PLAIN CHO('A', '0', 'P', 'L') /* unit target; options Visible */
#define CHO_PHYS CHO('A', '0', 'P', 'H') /* unit target; Visible and Physical Spell */
#define CHO_UNIV CHO('A', '0', 'U', 'N') /* unit target; Visible and Universal Spell */
#define CHO_SHIELD CHO('A', 'H', 'd', 's')
#define CHO_X 512.0f // world x; the caster's place, well inside the test world
#define CHO_Y 512.0f // world y; every unit's row
#define CHO_NEAR 300.0f // world units; caster to foe and to the move point, inside Channel's 500 range
#define CHO_POINT 0.4f // seconds; the caster's castpt
#define CHO_FOLLOW 1.5f // seconds; the fixture row's follow-through (DataA), the stock row's is 0
#define CHO_LIMIT 40 // frames; the bound of the wait for the channel's end, above its 19

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
bool move_selectlocation(edict_t *, vec2_t const *);

/* Channel as 1.29.2's AbilityData has it (targs "_", DataB 0, DataC 1, DataD 0.98, DataE 1), with the fixture's own
 * follow-through; Divine Shield with its retail cost. */
static char const cho_abilities[] =
    "ID;PWXL;N;E\nB;X13;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataB1\"\nC;X8;K\"DataC1\"\nC;X9;K\"DataD1\"\nC;X10;K\"DataE1\"\nC;X11;K\"DataF1\"\nC;X12;K\"Cost1\"\n"
    "C;X13;K\"BuffID1\"\n"
    "C;X1;Y2;K\"ANcl\"\nC;X2;K\"ANcl\"\nC;X3;K1\nC;X4;K\"_\"\nC;X5;K500\nC;X6;K1.5\nC;X7;K0\nC;X8;K1\nC;X9;K0.98\n"
    "C;X10;K1\nC;X11;K\"channel\"\nC;X12;K0\n"
    "C;X1;Y3;K\"AHds\"\nC;X2;K\"AHds\"\nC;X3;K1\nC;X4;K\"\"\nC;X12;K25\nC;X13;K\"BHds\"\n"
    "E\n";

/* The fields World Editor writes for each: Target Type (Ncl2), Options (Ncl3), Disable Other Abilities (Ncl5), Base
 * Order ID (Ncl6). The locking one leaves Ncl5 alone, as most maps do. */
static unitModification_t cho_lock_mods[] = {
    { CHO('N','c','l','6'), mod_string, 1, 6, "berserk" },
};
static unitModification_t cho_free_mods[] = {
    { CHO('N','c','l','5'), mod_int, 1, 5, &(int32_t){ 0 } },
    { CHO('N','c','l','6'), mod_string, 1, 6, "berserk" },
};
#define CHO_TARGET_MODS(options) { \
    { CHO('N','c','l','1'), mod_unreal, 1, 1, &(float){ 0 } }, \
    { CHO('N','c','l','2'), mod_int, 1, 2, &(int32_t){ 1 } }, \
    { CHO('N','c','l','3'), mod_int, 1, 3, &(int32_t){ options } }, \
    { CHO('N','c','l','5'), mod_int, 1, 5, &(int32_t){ 0 } }, \
    { CHO('N','c','l','6'), mod_string, 1, 6, "slow" }, \
}
static unitModification_t cho_plain_mods[] = CHO_TARGET_MODS(1);
static unitModification_t cho_phys_mods[] = CHO_TARGET_MODS(5);
static unitModification_t cho_univ_mods[] = CHO_TARGET_MODS(9);
static unitData_t cho_custom[] = {
    { CHO('A','N','c','l'), CHO_LOCK, sizeof(cho_lock_mods) / sizeof(*cho_lock_mods), cho_lock_mods },
    { CHO('A','N','c','l'), CHO_FREE, sizeof(cho_free_mods) / sizeof(*cho_free_mods), cho_free_mods },
    { CHO('A','N','c','l'), CHO_PLAIN, sizeof(cho_plain_mods) / sizeof(*cho_plain_mods), cho_plain_mods },
    { CHO('A','N','c','l'), CHO_PHYS, sizeof(cho_phys_mods) / sizeof(*cho_phys_mods), cho_phys_mods },
    { CHO('A','N','c','l'), CHO_UNIV, sizeof(cho_univ_mods) / sizeof(*cho_univ_mods), cho_univ_mods },
};
static mapInfo_t const cho_map = { .num_userCreatedAbilities = sizeof(cho_custom) / sizeof(*cho_custom),
                                   .userCreatedAbilities = cho_custom };

static UnitAbilities_t const cho_lock = { .abilList = "A0DO,AHds" }, cho_free = { .abilList = "A0DF,AHds" };
static UnitAbilities_t const cho_plain = { .abilList = "A0PL" }, cho_phys = { .abilList = "A0PH" };
static UnitAbilities_t const cho_univ = { .abilList = "A0UN" };

/* The swapped-in AbilityData and the caster's own UnitData row, with its cast point. */
typedef struct { slkTestData_t *rows, *old; UnitData_t data; } choFix_t;

static edict_t *cho_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(CHO('h', 'f', 'o', 'o'), x, CHO_Y);
    ent->spawn_time = G_Time(); ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; ent->collision = 16.0f;
    ent->health.value = ent->health.max_value = 1000.0f;
    unit_stand(ent);
    return ent;
}

/* A caster at CHO_X facing east with `spells`, at war with player 1. */
static edict_t *cho_begin(choFix_t *fix, UnitAbilities_t const *spells) {
    edict_t *caster;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(cho_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    G_SetMapAbilityOverrides(&cho_map);
    caster = cho_unit(0, CHO_X);
    fix->data = *caster->data.UnitData;
    fix->data.turnRate = 0.5f, fix->data.castPoint = CHO_POINT, fix->data.castBackSwing = 0.5f;
    caster->data.UnitData = &fix->data;
    caster->data.UnitAbilities = spells;
    caster->mana.value = 100.0f; caster->mana.max_value = 1000;
    caster->s.angle = 0.0f;
    return caster;
}

static void cho_end(choFix_t *fix) {
    G_SetMapAbilityOverrides(NULL);
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void cho_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

static uint32_t cho_frames(float seconds) { return (uint32_t)ceilf(seconds * 1000.0f / FRAMETIME - 0.001f); }

/* With Disable Other Abilities the caster takes no order from its cast point to the channel's end: not another
 * spell, by order or by the command card, not a move by script or by the player, not an attack, not a recast; a stop
 * is accepted and the channel goes on. Once the channel ran out, Divine Shield casts again. */
TEST(wc3_channel_options, disable_other_abilities_refuses_every_order_until_the_channel_ends) {
    choFix_t fix;
    edict_t *caster = cho_begin(&fix, &cho_lock), *clent = &g_edicts[0];
    vec2_t const at = { CHO_X + CHO_NEAR, CHO_Y };
    uint32_t waited = 0;

    T_ASSERT(unit_issueimmediateorder(caster, "berserk"));
    T_ASSERT(!unit_issueimmediateorder(caster, "divineshield"));
    cho_run(cho_frames(CHO_POINT) + 1);
    T_ASSERT(S_SpellIsChanneling(caster));
    T_ASSERT(!unit_issueimmediateorder(caster, "divineshield"));
    T_ASSERT(!S_CastNoTargetSpell(caster, CHO_SHIELD));
    T_ASSERT(!unit_issueorder(caster, "move", &at));
    T_ASSERT(!unit_issueorder(caster, "attack", &at));
    T_ASSERT(!unit_issueimmediateorder(caster, "berserk"));
    T_ASSERT(unit_issueimmediateorder(caster, "stop"));
    T_ASSERT(S_SpellIsChanneling(caster));
    caster->selected = 1 << clent->client->ps.number;
    T_ASSERT(!move_selectlocation(clent, &at));
    T_ASSERT(S_SpellIsChanneling(caster));
    T_FEQ(caster->mana.value, 100.0f, 0.001f);
    while (S_SpellIsChanneling(caster) && waited < CHO_LIMIT) cho_run(1), waited++;
    T_ASSERT(!S_SpellIsChanneling(caster));
    T_ASSERT(unit_issueimmediateorder(caster, "divineshield"));
    T_FEQ(caster->mana.value, 75.0f, 0.001f);
    cho_end(&fix);
}

/* With Disable Other Abilities cleared, a move during the channel is taken and cuts it. */
TEST(wc3_channel_options, without_disable_other_abilities_a_move_cuts_the_channel) {
    choFix_t fix;
    edict_t *caster = cho_begin(&fix, &cho_free);
    vec2_t const at = { CHO_X + CHO_NEAR, CHO_Y };

    T_ASSERT(unit_issueimmediateorder(caster, "berserk"));
    cho_run(cho_frames(CHO_POINT) + 1);
    T_ASSERT(S_SpellIsChanneling(caster));
    T_ASSERT(unit_issueorder(caster, "move", &at));
    T_ASSERT(!S_SpellIsChanneling(caster));
    cho_end(&fix);
}

/* Which unit-target Channels take a spell-immune and an ethereal (banished) enemy: a plain one only the ethereal,
 * Physical Spell neither, Universal Spell both. */
TEST(wc3_channel_options, universal_targets_spell_immune_and_physical_skips_ethereal) {
    struct { UnitAbilities_t const *spells; uint32_t code; bool immune, ethereal; } const rows[] = {
        { &cho_plain, CHO_PLAIN, false, true },
        { &cho_phys, CHO_PHYS, false, false },
        { &cho_univ, CHO_UNIV, true, true },
    };
    FOR_LOOP(i, 3) {
        FOR_LOOP(k, 2) {
            choFix_t fix;
            edict_t *caster = cho_begin(&fix, rows[i].spells), *foe = cho_unit(1, CHO_X + CHO_NEAR);
            T_NOT_NULL(unit_applystatus(foe, &(status_application_t){ .buff = k ? "Bban" : "Bams", .level = 1,
                .duration = 10.0f, .state_mask = k ? WC3_STATUS_STATE_ETHEREAL : WC3_STATUS_STATE_MAGIC_IMMUNE,
                .buff_flags = WC3_STATUS_BUFF_MAGICAL }));
            T_EQ(S_CastUnitTargetSpell(caster, rows[i].code, foe), k ? rows[i].ethereal : rows[i].immune);
            cho_end(&fix);
        }
    }
}

#endif
