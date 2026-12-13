#ifdef BZ_TESTS

/* Who casts a no-target Channel (ANcl) from the command card with several units selected (issue #647). Measured in
 * 1.29.2 with probe maps that select units and press the button's hotkey (ForceUIKey; spell-cast-phases.md#channel-
 * options): three Footmen with a Visible Channel all cast it; with Unique Cast (DataC bit 16) one did, the first of
 * them; three Paladins, each a subgroup of its own, gave one cast. The engine cast with the main selected unit only.
 * Each test selects the three in the order they were made and presses the button through S_AbilityCommand. */

#include "test.h"
#include "../skills/s_skills.h"

#define CUC(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define CUC_GROUP CUC('A', '0', 'G', 'R') /* no target; Visible */
#define CUC_UNIQUE CUC('A', '0', 'U', 'Q') /* no target; Visible and Unique Cast */
#define CUC_X 512.0f // world x; the first unit's place, well inside the test world
#define CUC_Y 512.0f // world y; every unit's row
#define CUC_GAP 150.0f // world units; between two units of the row
#define CUC_WAIT 3 // frames; past the fixture's 0.1 s cast point, inside its 1 s follow-through

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Channel as 1.29.2's AbilityData has it (targs "_", DataB 0, DataC 0, DataD 0.98, DataE 1), with a 1 s follow-through. */
static char const cuc_abilities[] =
    "ID;PWXL;N;E\nB;X12;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"DataB1\"\nC;X8;K\"DataC1\"\nC;X9;K\"DataD1\"\nC;X10;K\"DataE1\"\nC;X11;K\"DataF1\"\nC;X12;K\"Cost1\"\n"
    "C;X1;Y2;K\"ANcl\"\nC;X2;K\"ANcl\"\nC;X3;K1\nC;X4;K\"_\"\nC;X5;K500\nC;X6;K1\nC;X7;K0\nC;X8;K0\nC;X9;K0.98\n"
    "C;X10;K1\nC;X11;K\"channel\"\nC;X12;K0\n"
    "E\n";

/* The Options (Ncl3) World Editor writes for each. */
static unitModification_t cuc_group_mods[] = { { CUC('N','c','l','3'), mod_int, 1, 3, &(int32_t){ 1 } } };
static unitModification_t cuc_unique_mods[] = { { CUC('N','c','l','3'), mod_int, 1, 3, &(int32_t){ 17 } } };
static unitData_t cuc_custom[] = {
    { CUC('A','N','c','l'), CUC_GROUP, 1, cuc_group_mods },
    { CUC('A','N','c','l'), CUC_UNIQUE, 1, cuc_unique_mods },
};
static mapInfo_t const cuc_map = { .num_userCreatedAbilities = sizeof(cuc_custom) / sizeof(*cuc_custom),
                                   .userCreatedAbilities = cuc_custom };
static UnitAbilities_t const cuc_spells = { .abilList = "A0GR,A0UQ" };

typedef struct { slkTestData_t *rows, *old; UnitData_t data; edict_t *units[3], *clent; } cucFix_t;

/* Three units of player 0 of `class_id` with both Channels, all selected by client 0. */
static void cuc_begin(cucFix_t *fix, uint32_t class_id) {
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(cuc_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    G_SetMapAbilityOverrides(&cuc_map);
    fix->clent = &g_edicts[0];
    fix->clent->client = &game.clients[0]; fix->clent->inuse = true;
    fix->clent->client->connected = true; fix->clent->client->ps.number = 0;
    FOR_LOOP(i, 3) {
        edict_t *ent = fix->units[i] = alloc_test_unit(class_id, CUC_X + CUC_GAP * i, CUC_Y);
        ent->spawn_time = G_Time(); ent->s.player = 0; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
        ent->stand = unit_stand; ent->collision = 16.0f; ent->health.value = ent->health.max_value = 1000.0f;
        if (!i) fix->data = *ent->data.UnitData, fix->data.castPoint = 0.1f, fix->data.castBackSwing = 0.1f;
        ent->data.UnitData = &fix->data; ent->data.UnitAbilities = &cuc_spells;
        unit_stand(ent);
    }
    FOR_LOOP(i, 3) G_SelectEntity(fix->clent->client, fix->units[i]);
}

static void cuc_end(cucFix_t *fix) {
    G_SetMapAbilityOverrides(NULL);
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

/* Presses the button of `code` and runs past the cast point; returns how many of the three channel. */
static uint32_t cuc_press(cucFix_t *fix, uint32_t code) {
    uint32_t channeling = 0;
    fix->clent->client->menu.ability_code = code;
    S_AbilityCommand(fix->clent, S_AbilityItem(code).ability);
    FOR_LOOP(f, CUC_WAIT) { level.time += FRAMETIME; level.framenum++; G_RunEntities(); }
    FOR_LOOP(i, 3) channeling += S_SpellIsChanneling(fix->units[i]);
    return channeling;
}

/* A Visible Channel goes to every selected Footman. */
TEST(wc3_channel_unique_cast, a_channel_is_cast_by_every_selected_unit) {
    cucFix_t fix;
    cuc_begin(&fix, CUC('h', 'f', 'o', 'o'));
    T_EQ(cuc_press(&fix, CUC_GROUP), 3);
    cuc_end(&fix);
}

/* With Unique Cast one casts: the first Footman. */
TEST(wc3_channel_unique_cast, unique_cast_goes_to_one_unit) {
    cucFix_t fix;
    cuc_begin(&fix, CUC('h', 'f', 'o', 'o'));
    T_EQ(cuc_press(&fix, CUC_UNIQUE), 1);
    T_ASSERT(S_SpellIsChanneling(fix.units[0]));
    cuc_end(&fix);
}

/* Heroes are a subgroup each: of three Paladins one casts, even without Unique Cast. */
TEST(wc3_channel_unique_cast, one_of_three_heroes_casts) {
    cucFix_t fix;
    cuc_begin(&fix, CUC('H', 'p', 'a', 'l'));
    T_EQ(cuc_press(&fix, CUC_GROUP), 1);
    cuc_end(&fix);
}

#endif
