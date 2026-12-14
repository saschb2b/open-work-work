#ifdef BZ_TESTS
/*
 * t_spell_refusal_resistant.c - the refusal lines of a hero-only spell on a non-Hero and of a nonhero spell on a
 * creep with Resistant Skin (#1259). Measured in 1.29.2 by clicking each target with the spell's hotkey armed
 * (refuse5, docs/games/warcraft-3/spell-target-refusals.md): a custom Storm Bolt whose targs are
 * `air,ground,enemy,hero,organic` said "Must target a Hero." on a Footman and cast on a Paladin; Charm (`nonhero`)
 * said "This unit has Resistant Skin." on a level-4 creep with Resistant Skin (Misha, under Charm's level 5) and
 * cast on a Gnoll. The engine refused both in silence.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

#define SRR(a, b, c, d) MAKEFOURCC(a, b, c, d)

/* The map's hero-only Storm Bolt (refuse5's A000), Charm as stock, and the creep's Resistant Skin. */
static char const srr_abilities[] =
    "ID;PWXL;N;E\nB;X5;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\n"
    "C;X1;Y2;K\"A000\"\nC;X2;K\"AHtb\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,hero,organic\"\nC;X5;K600\n"
    "C;X1;Y3;K\"A1CH\"\nC;X2;K\"ANch\"\nC;X3;K1\nC;X4;K\"air,ground,nonhero,enemy,neutral,organic\"\nC;X5;K700\n"
    "C;X1;Y4;K\"ACrk\"\nC;X2;K\"ACrk\"\nC;X3;K1\nC;X4;K\"_\"\nE\n";

static char srr_text[256]; /* the last command error line written to the player */
static bool srr_armed;     /* the layer byte of the command error was the last header byte */

static void srr_write(pfWriteType_t type, void const *data) {
    if (type == PF_BYTE && data) srr_armed = *(int32_t const *)data == WC3_LAYER_COMMAND_ERROR;
    if (type != PF_UIFRAME || !data || !srr_armed) return;
    uiFrame_t const *frame = data;
    if (frame->text && frame->text[0]) snprintf(srr_text, sizeof(srr_text), "%s", frame->text), srr_armed = false;
}

typedef struct { slkTestData_t *rows, *old; void (*write)(pfWriteType_t, void const *); edict_t *player, *hero; } srrWorld_t;

static UnitBalance_t const srr_hero_balance = { .strength = 18 }; /* a Hero's attributes make G_UnitIsHero true */
static UnitAbilities_t const srr_skin = { .abilList = "ACrk" };

/* A connected player 0 at war with player 1, and a player-0 hero knowing `code`. */
static srrWorld_t srr_begin(uint32_t code) {
    srrWorld_t w = { parse_slk_string(srr_abilities), NULL, gi.Write, &g_edicts[0], NULL };
    reset_entities(); setup_test_world(); level.time = 1000;
    w.old = G_SetSLKRows("AbilityData", w.rows);
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    w.player->client->ps.number = 0;
    G_SetClientConnected(w.player, true);
    w.hero = alloc_test_unit(SRR('H','p','a','l'), 0, 0);
    w.hero->svflags |= SVF_MONSTER, w.hero->targtype = TARG_GROUND;
    w.hero->health.value = w.hero->health.max_value = 500;
    w.hero->mana.value = w.hero->mana.max_value = 500;
    w.hero->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    gi.Write = srr_write;
    return w;
}

static void srr_end(srrWorld_t *w) {
    gi.Write = w->write;
    G_SetClientConnected(w->player, false);
    G_CommandErrorReset();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

#define SRR_NEAR 300.0f // world units; hero to a refused target, inside both spells' ranges
#define SRR_FAR 1500.0f // world units; hero to a taken target, past both ranges: the click is taken, the hero walks

/* A living ground unit of player 1, `x` east of the hero. */
static edict_t *srr_unit(float x) {
    edict_t *unit = alloc_test_unit(SRR('h','f','o','o'), x, 0);
    unit->s.player = 1, unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = 400;
    return unit;
}

/* Arms `button` and clicks `target`; the error line, "" for none. */
static cstring_t srr_click(srrWorld_t *w, cstring_t button, edict_t *target) {
    char number[16];
    srr_text[0] = 0, srr_armed = false;
    G_SelectEntity(w->player->client, w->hero);
    G_ClientCommand(w->player, 2, (cstring_t[]){ "button", button });
    T_ASSERT(w->player->client->menu.on_entity_selected != NULL);
    snprintf(number, sizeof(number), "%d", (int)(target - g_edicts));
    G_ClientCommand(w->player, 2, (cstring_t[]){ "select", number });
    return srr_text;
}

/* A hero-only spell on a non-Hero says "Must target a Hero."; on a Hero it takes the click in silence. */
TEST(wc3_spell_refusal_resistant, a_hero_only_spell_on_a_non_hero) {
    srrWorld_t w = srr_begin(SRR('A','0','0','0'));
    edict_t *hero = srr_unit(SRR_FAR);
    T_STREQ(srr_click(&w, "A000", srr_unit(SRR_NEAR)), "Must target a Hero.");
    hero->data.UnitBalance = &srr_hero_balance;
    T_STREQ(srr_click(&w, "A000", hero), "");
    srr_end(&w);
}

/* A nonhero spell on a creep with Resistant Skin says "This unit has Resistant Skin."; on a creep without it, none. */
TEST(wc3_spell_refusal_resistant, a_nonhero_spell_on_a_resistant_creep) {
    srrWorld_t w = srr_begin(SRR('A','1','C','H'));
    edict_t *creep = srr_unit(SRR_NEAR);
    creep->data.UnitAbilities = &srr_skin;
    T_ASSERT(S_UnitIsResistant(creep));
    T_STREQ(srr_click(&w, "A1CH", creep), "This unit has Resistant Skin.");
    T_STREQ(srr_click(&w, "A1CH", srr_unit(SRR_FAR)), "");
    srr_end(&w);
}
#endif
