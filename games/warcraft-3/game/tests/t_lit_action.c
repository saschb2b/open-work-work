#ifdef BZ_TESTS
/* #3310: 1.29.2 frames the button of what a unit does now in green, and no other. Ours framed whatever was switched on
 * and lit Move or Stop for a unit that walked up to its spell or channelled it. Measured in 1.29.2 with
 * tools/parity/probes/input-lit-buttons.j; see "The lit button" in docs/games/warcraft-3/command-card-layout.md. */
#include "t_utils.h"

#define LIT_START 1000u // milliseconds; level.time when every test gives its first order
#define LIT_NEAR 300.0f // world units; inside Blizzard's range of 800
#define LIT_FAR 2000.0f // world units; outside it, so the caster walks first
#define LIT_CHANNEL 30u // frames; 3 s, inside Blizzard's six waves 1 s apart
#define LIT_AFTER 50u // frames; 5 s more, past the sixth wave

/* Blizzard, Mana Flare, Spell Immunity and Bladestorm as 1.29.2's rows have them, as far as their buttons need it. */
static char const lit_rows[] =
    "ID;PWXL;N;E\nB;X16;Y5;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cast1\"\nC;X5;K\"Dur1\"\nC;X6;K\"HeroDur1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"DataD1\"\nC;X12;K\"DataE1\"\n"
    "C;X13;K\"DataF1\"\nC;X14;K\"EfctID1\"\nC;X15;K\"BuffID1\"\nC;X16;K\"Rng1\"\n"
    "C;X1;Y2;K\"AHbz\"\nC;X2;K\"AHbz\"\nC;X3;K\"_\"\nC;X4;K1\nC;X5;K0\nC;X6;K0\n"
    "C;X7;K200\nC;X8;K6\nC;X9;K30\nC;X10;K6\nC;X11;K0.5\nC;X12;K0\nC;X13;K150\n"
    "C;X14;K\"XHbz\"\nC;X15;K\"BHbd,BHbz\"\nC;X16;K800\n"
    "C;X1;Y3;K\"Amfl\"\nC;X2;K\"Amfl\"\nC;X3;K\"air,ground,enemy\"\nC;X4;K0\nC;X5;K30\nC;X6;K30\n"
    "C;X7;K750\nC;X15;K\"Bmfl,Bmfa\"\n"
    "C;X1;Y4;K\"Amim\"\nC;X2;K\"Amim\"\n"
    "C;X1;Y5;K\"AOww\"\nC;X2;K\"AOww\"\nC;X3;K\"ground,structure,debris,enemy,neutral\"\nC;X4;K0\nC;X5;K7\nC;X6;K7\n"
    "C;X7;K200\nC;X8;K110\nC;X15;K\"BOww\"\nE\n";
static char const lit_profile[] =
    "[AHbz]\nArt=BTNBlizzard.blp\nOrder=blizzard\n[AOww]\nArt=BTNWhirlwind.blp\nOrder=whirlwind\n"
    "[Amfl]\nArt=BTNManaFlare.blp\nOrder=manaflareon\nUnorder=manaflareoff\n[Amim]\nArt=PASBTNMagicImmunity.blp\n";

typedef struct {
    slkTestData_t *rows, *old;
    gameClient_t *client;
    edict_t *unit;
} litFix_t;

/* A selected unit of the first player that has `abilities` and stands. */
static void lit_begin(litFix_t *fix, UnitAbilities_t const *abilities) {
    static UnitBalance_t const walks = { .speed = 270 };
    reset_entities();
    setup_test_world();
    level.time = LIT_START;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(lit_rows);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(lit_profile));
    fix->client = game.clients;
    g_edicts[0].inuse = true;
    g_edicts[0].client = fix->client;
    fix->client->connected = true;
    fix->client->ps.number = 0;
    fix->unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    fix->unit->spawn_time = G_Time();
    fix->unit->svflags |= SVF_MONSTER;
    fix->unit->s.player = 0;
    fix->unit->health.value = fix->unit->health.max_value = 500;
    fix->unit->mana.value = fix->unit->mana.max_value = 500;
    fix->unit->data.UnitAbilities = abilities;
    fix->unit->data.UnitBalance = &walks;
    fix->unit->stand = unit_stand;
    unit_stand(fix->unit);
    G_SelectEntity(fix->client, fix->unit);
}

static void lit_end(litFix_t *fix) {
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
}

static void lit_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

static gameCommandButton_t lit_button(edict_t *unit, cstring_t code) {
    gameCommandButton_t button = { 0 };
    T_ASSERT(G_BuildCommandButton(unit, code, false, 0, &button));
    return button;
}

/* The client also lights the button whose ability runs the unit's move, by gameCommandButton_t.active. */
static bool lit_walks_plain(edict_t *unit) { return lit_button(unit, STR_CmdMove).active == UINT8_MAX; }

TEST(wc3_lit_action, a_spell_is_lit_while_its_caster_walks_up_to_it) {
    static UnitAbilities_t const spells = { .abilList = "AHbz" };
    vec2_t const place = { LIT_FAR, 0 }, target = { LIT_FAR, LIT_NEAR };
    litFix_t fix;
    lit_begin(&fix, &spells);
    fix.unit->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','H','b','z'), .level = 1);
    T_ASSERT(unit_issueorder(fix.unit, "move", &place));
    T_ASSERT(!lit_button(fix.unit, "AHbz").engaged);
    T_ASSERT(!lit_walks_plain(fix.unit));
    /* It walks before and after the spell's order, so no change of its move redraws the card. */
    fix.client->commands_dirty = false;
    T_ASSERT(unit_issueorder(fix.unit, "blizzard", &target));
    T_ASSERT(fix.client->commands_dirty);
    T_ASSERT(lit_button(fix.unit, "AHbz").engaged);
    T_ASSERT(!lit_button(fix.unit, STR_CmdStop).engaged);
    T_ASSERT(lit_walks_plain(fix.unit));
    lit_end(&fix);
}

TEST(wc3_lit_action, a_channelled_spell_is_lit_to_its_end) {
    static UnitAbilities_t const spells = { .abilList = "AHbz" };
    vec2_t const target = { LIT_NEAR, 0 };
    litFix_t fix;
    lit_begin(&fix, &spells);
    fix.unit->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','H','b','z'), .level = 1);
    T_ASSERT(lit_button(fix.unit, STR_CmdStop).engaged);
    T_ASSERT(unit_issueorder(fix.unit, "blizzard", &target));
    lit_run(LIT_CHANNEL);
    T_ASSERT(S_SpellIsChanneling(fix.unit));
    T_ASSERT(lit_button(fix.unit, "AHbz").engaged);
    T_ASSERT(!lit_button(fix.unit, STR_CmdStop).engaged);
    lit_run(LIT_AFTER);
    T_ASSERT(!S_SpellIsChanneling(fix.unit));
    T_ASSERT(!lit_button(fix.unit, "AHbz").engaged);
    T_ASSERT(lit_button(fix.unit, STR_CmdStop).engaged);
    lit_end(&fix);
}

/* Whether the unit's card has a button for `code`. */
static bool lit_on_card(edict_t *unit, cstring_t code) {
    gameCommandButton_t buttons[12];
    FOR_LOOP(i, G_GetCommandButtons(unit, buttons, 12)) if (!strcmp(buttons[i].command, code)) return true;
    return false;
}

/* #3343, tools/parity/probes/input-own-buff.j, stage 11. Ours kept the button and left Stop plain. */
TEST(wc3_lit_action, a_bladestorm_takes_its_button_away_and_lights_stop) {
    static UnitAbilities_t const spells = { .abilList = "" };
    litFix_t fix;
    lit_begin(&fix, &spells);
    fix.unit->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','O','w','w'), .level = 1);
    fix.unit->think = monster_think;
    T_ASSERT(lit_on_card(fix.unit, "AOww"));
    fix.client->commands_dirty = false;
    T_ASSERT(unit_issueimmediateorder(fix.unit, "whirlwind"));
    lit_run(LIT_CHANNEL);
    T_ASSERT(S_UnitWhirls(fix.unit));
    T_ASSERT(fix.client->commands_dirty);
    T_ASSERT(!lit_on_card(fix.unit, "AOww"));
    T_ASSERT(lit_on_card(fix.unit, STR_CmdStop) && lit_button(fix.unit, STR_CmdStop).engaged);
    fix.client->commands_dirty = false;
    lit_run(LIT_AFTER);
    T_ASSERT(!S_UnitWhirls(fix.unit));
    T_ASSERT(fix.client->commands_dirty);
    T_ASSERT(lit_on_card(fix.unit, "AOww"));
    T_ASSERT(lit_button(fix.unit, STR_CmdStop).engaged);
    lit_end(&fix);
}

/* A stop ends the flare's order and leaves the flare: Stop is lit then, dark as it is, and Mana Flare on but plain.
 * The whole card but Mana Flare is dark for as long, Spell Immunity's picture too, which ours left bright. */
TEST(wc3_lit_action, a_mana_flare_is_lit_while_it_is_the_order) {
    static UnitAbilities_t const spells = { .abilList = "Amim,Amfl" };
    gameCommandButton_t buttons[12];
    bool immune = false;
    litFix_t fix;
    lit_begin(&fix, &spells);
    T_ASSERT(unit_issueimmediateorder(fix.unit, "manaflareon"));
    lit_run(LIT_CHANNEL);
    T_ASSERT(S_ManaFlareActive(fix.unit));
    T_ASSERT(lit_button(fix.unit, "Amfl").engaged && lit_button(fix.unit, "Amfl").toggled);
    T_ASSERT(!lit_button(fix.unit, STR_CmdStop).engaged);
    FOR_LOOP(i, G_GetCommandButtons(fix.unit, buttons, 12)) {
        if (strcmp(buttons[i].command, "Amim")) continue;
        immune = true;
        T_ASSERT(buttons[i].indicator && buttons[i].indicator_dimmed);
    }
    T_ASSERT(immune);
    T_ASSERT(unit_issueimmediateorder(fix.unit, "stop"));
    lit_run(2);
    T_ASSERT(S_ManaFlareActive(fix.unit));
    T_ASSERT(!lit_button(fix.unit, "Amfl").engaged && lit_button(fix.unit, "Amfl").toggled);
    T_ASSERT(lit_button(fix.unit, STR_CmdStop).engaged);
    lit_end(&fix);
}
#endif
