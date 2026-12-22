#ifdef BZ_TESTS
/* #3315: 1.29.2 refuses Wind Walk, Divine Shield, Avatar and Chemical Rage while the cast before still runs, and darkens
 * the button for as long. Ours left all four buttons bright, took a second Divine Shield, and took Chemical Rage while
 * the Alchemist turned back. Garithos's Avatar did nothing at all. Measured with
 * tools/parity/probes/input-own-buff.j and own-buff-recast.j; see "A spell that is still on" in
 * docs/games/warcraft-3/command-card-layout.md. */
#include "t_utils.h"

#define SPO_START 1000u // milliseconds; level.time when every test gives its first order
#define SPO_SOON 5u // frames; 0.5 s, past Chemical Rage's 0.35 s morph and inside every buff
#define SPO_LIFE 700.0f // life of the caster; Avatar's 500 come on top
#define SPO_HIT 100.0f // damage dealt to a shielded unit
#define SPO_TABLES 3 // the SLK tables a Hero morph reads
#define SPO_ID(a, b, c, d) MAKEFOURCC(a, b, c, d)

/* The rows of 1.29.2 as far as these casts read them, with a Dur of 2 s where the stock one is 10 to 60 s. */
static char const spo_abilities[] =
    "ID;PWXL;N;E\nB;X13;Y9;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"UnitID1\"\nC;X12;K\"BuffID1\"\n"
    "C;X13;K\"targs1\"\n"
    "C;X1;Y2;K\"AOwk\"\nC;X2;K\"AOwk\"\nC;X3;K1\nC;X4;K10\nC;X5;K5\nC;X6;K2\nC;X7;K2\nC;X8;K0.6\nC;X9;K0.1\nC;X10;K40\n"
    "C;X12;K\"BOwk\"\n"
    "C;X1;Y3;K\"ANwk\"\nC;X2;K\"AOwk\"\nC;X3;K1\nC;X4;K10\nC;X5;K5\nC;X6;K2\nC;X7;K2\nC;X8;K0.6\nC;X9;K0.1\nC;X10;K40\n"
    "C;X12;K\"BOwk\"\n"
    "C;X1;Y4;K\"AHds\"\nC;X2;K\"AHds\"\nC;X3;K1\nC;X4;K10\nC;X5;K5\nC;X6;K2\nC;X7;K2\nC;X12;K\"BHds\"\n"
    "C;X1;Y5;K\"ACds\"\nC;X2;K\"AHds\"\nC;X3;K1\nC;X4;K10\nC;X5;K5\nC;X6;K4\nC;X7;K4\nC;X12;K\"BHds\"\n"
    "C;X1;Y6;K\"AHav\"\nC;X2;K\"AHav\"\nC;X3;K1\nC;X4;K10\nC;X5;K5\nC;X6;K2\nC;X7;K2\nC;X8;K5\nC;X9;K500\nC;X10;K20\n"
    "C;X12;K\"BHav\"\n"
    "C;X1;Y7;K\"ANav\"\nC;X2;K\"AHav\"\nC;X3;K1\nC;X4;K10\nC;X5;K5\nC;X6;K2\nC;X7;K2\nC;X8;K5\nC;X9;K500\nC;X10;K20\n"
    "C;X12;K\"BHav\"\n"
    "C;X1;Y8;K\"ANcr\"\nC;X2;K\"ANcr\"\nC;X3;K1\nC;X4;K10\nC;X5;K5\nC;X6;K0.35\nC;X7;K2\nC;X8;K\"Nalc\"\n"
    "C;X11;K\"Nalm\"\nC;X12;K\"BNcr\"\n"
    "C;X1;Y9;K\"Absk\"\nC;X2;K\"Absk\"\nC;X3;K1\nC;X4;K0\nC;X5;K5\nC;X6;K2\nC;X7;K2\nC;X12;K\"Bbsk\"\nE\n";
static char const spo_unit_ui[] =
    "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"Nalc\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"Nalm\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
static char const spo_unit_balance[] =
    "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\n"
    "C;Y2;X1;K\"Nalc\"\nC;Y2;X2;K700\nC;Y3;X1;K\"Nalm\"\nC;Y3;X2;K700\nE\n";
static char const spo_profile[] =
    "[AOwk]\nArt=BTNWindWalkOn.blp\nOrder=windwalk\n[ANwk]\nArt=BTNWindWalkOn.blp\nOrder=windwalk\n"
    "[AHds]\nArt=BTNDivineIntervention.blp\nOrder=divineshield\n"
    "[ACds]\nArt=BTNDivineIntervention.blp\nOrder=divineshield\n"
    "[AHav]\nArt=BTNAvatar.blp\nOrder=avatar\n[ANav]\nArt=BTNAvatar.blp\nOrder=avatar\n"
    "[ANcr]\nArt=BTNChemicalRage.blp\nOrder=chemicalrage\n[Absk]\nArt=BTNBerserkForTrolls.blp\nOrder=berserk\n";
static char const *const spo_tables[SPO_TABLES] = { "AbilityData", "UnitUI", "UnitBalance" };

typedef struct {
    slkTestData_t *rows[SPO_TABLES], *old[SPO_TABLES];
    gameClient_t *client;
    edict_t *unit;
} spoFix_t;

/* A selected Hero of the first player that has learned `first` and, unless 0, `second`. */
static void spo_begin(spoFix_t *fix, uint32_t class_id, uint32_t first, uint32_t second) {
    char const *const texts[SPO_TABLES] = { spo_abilities, spo_unit_ui, spo_unit_balance };
    reset_entities(); setup_test_world(); level.time = SPO_START;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, SPO_TABLES) fix->rows[i] = parse_slk_string(texts[i]), fix->old[i] = G_SetSLKRows(spo_tables[i], fix->rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(spo_profile));
    fix->client = game.clients;
    g_edicts[0].inuse = true;
    g_edicts[0].client = fix->client;
    fix->client->connected = true;
    fix->client->ps.number = 0;
    fix->unit = alloc_test_unit(class_id, 0, 0);
    fix->unit->spawn_time = G_Time(); fix->unit->svflags |= SVF_MONSTER; fix->unit->s.player = 0;
    fix->unit->targtype = TARG_GROUND; fix->unit->stand = unit_stand; fix->unit->die = unit_die;
    unit_stand(fix->unit);
    fix->unit->health.value = fix->unit->health.max_value = SPO_LIFE;
    fix->unit->mana.value = fix->unit->mana.max_value = 500;
    fix->unit->unit_state->ranks[0] = MAKE(heroability_t, .code = first, .level = 1);
    if (second) fix->unit->unit_state->ranks[1] = MAKE(heroability_t, .code = second, .level = 1);
    G_SelectEntity(fix->client, fix->unit);
}

static void spo_end(spoFix_t *fix) {
    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, SPO_TABLES) G_SetSLKRows(spo_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

static void spo_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

/* Is the button of `code` on the unit's card, and dark? */
static bool spo_dark(spoFix_t const *fix, uint32_t code) {
    gameCommandButton_t buttons[12];
    FOR_LOOP(i, G_GetCommandButtons(fix->unit, buttons, 12))
        if (FS_SLKKey(buttons[i].command) == code) return buttons[i].disabled;
    T_ASSERT(!"the ability has a button");
    return false;
}

/* The cooldown is reset, so nothing but the running cast can refuse the next one. */
static bool spo_cast(spoFix_t const *fix, uint32_t code) {
    S_SpellResetCooldowns(fix->unit);
    return S_CastNoTargetSpell(fix->unit, code);
}

static void spo_remove(spoFix_t const *fix, uint32_t buff) {
    heroabilitystatus_t *status = unit_findstatus(fix->unit, buff);
    T_NOT_NULL(status);
    if (status) unit_removestatus(fix->unit, status, STATUS_REMOVE_SCRIPT);
}

/* Cast, refused and dark; then the buff goes and with it both, and the card is drawn again. */
static void spo_held(uint32_t class_id, uint32_t code, uint32_t buff) {
    spoFix_t fix;
    spo_begin(&fix, class_id, code, 0);
    T_ASSERT(!spo_dark(&fix, code));
    T_ASSERT(spo_cast(&fix, code));
    spo_run(SPO_SOON);
    T_NOT_NULL(unit_findstatus(fix.unit, buff));
    T_ASSERT(spo_dark(&fix, code));
    float const mana = fix.unit->mana.value;
    T_ASSERT(!spo_cast(&fix, code));
    T_FEQ(fix.unit->mana.value, mana, 0.01f);
    fix.client->commands_dirty = false;
    spo_remove(&fix, buff);
    spo_run(1);
    T_ASSERT(fix.client->commands_dirty);
    T_ASSERT(!spo_dark(&fix, code));
    T_ASSERT(spo_cast(&fix, code));
    spo_end(&fix);
}

TEST(wc3_spell_running, wind_walk_is_dark_and_refused_until_it_breaks) {
    spo_held(SPO_ID('O','b','l','a'), SPO_ID('A','O','w','k'), SPO_ID('B','O','w','k'));
}

TEST(wc3_spell_running, a_divine_shield_is_dark_and_refused_while_it_is_on) {
    spo_held(SPO_ID('H','p','a','l'), SPO_ID('A','H','d','s'), SPO_ID('B','H','d','s'));
    spo_held(SPO_ID('h','s','o','r'), SPO_ID('A','C','d','s'), SPO_ID('B','H','d','s'));
}

TEST(wc3_spell_running, an_avatar_is_dark_and_refused_while_it_is_on) {
    spo_held(SPO_ID('H','m','k','g'), SPO_ID('A','H','a','v'), SPO_ID('B','H','a','v'));
    spo_held(SPO_ID('H','l','g','r'), SPO_ID('A','N','a','v'), SPO_ID('B','H','a','v'));
}

/* Garithos's Avatar is made from the Mountain King's. It ran a class of its own that gave him nothing. */
TEST(wc3_spell_running, garithos_gets_the_life_of_his_avatar) {
    spoFix_t fix;
    spo_begin(&fix, SPO_ID('H','l','g','r'), SPO_ID('A','N','a','v'), 0);
    T_ASSERT(spo_cast(&fix, SPO_ID('A','N','a','v')));
    spo_run(1);
    T_FEQ(fix.unit->health.max_value, SPO_LIFE + 500.0f, 0.01f);
    spo_end(&fix);
}

/* Chemical Rage is refused past its buff's end, till the Alchemist has his own form again. */
TEST(wc3_spell_running, chemical_rage_is_dark_until_he_has_turned_back) {
    uint32_t const code = SPO_ID('A','N','c','r'), buff = SPO_ID('B','N','c','r');
    uint32_t frames = 0;
    spoFix_t fix;
    spo_begin(&fix, SPO_ID('N','a','l','c'), code, 0);
    T_ASSERT(spo_cast(&fix, code));
    spo_run(SPO_SOON);
    T_NOT_NULL(unit_findstatus(fix.unit, buff));
    T_ASSERT(spo_dark(&fix, code));
    T_ASSERT(!spo_cast(&fix, code));
    while (unit_findstatus(fix.unit, buff) && frames++ < 60) spo_run(1);
    T_EQ(fix.unit->class_id, SPO_ID('N','a','l','m'));
    T_ASSERT(spo_dark(&fix, code));
    T_ASSERT(!spo_cast(&fix, code));
    fix.client->commands_dirty = false;
    spo_run(SPO_SOON);
    T_EQ(fix.unit->class_id, SPO_ID('N','a','l','c'));
    T_ASSERT(fix.client->commands_dirty);
    T_ASSERT(!spo_dark(&fix, code));
    fix.unit->mana.value = fix.unit->mana.max_value = 500; /* the test's UnitBalance rows have none */
    T_ASSERT(spo_cast(&fix, code));
    spo_end(&fix);
}

/* A Berserker may go berserk again at once: a buff of its own does not hold every spell. */
TEST(wc3_spell_running, berserk_stays_bright_and_can_be_cast_again) {
    uint32_t const code = SPO_ID('A','b','s','k');
    spoFix_t fix;
    spo_begin(&fix, SPO_ID('o','t','b','k'), code, 0);
    T_ASSERT(spo_cast(&fix, code));
    spo_run(SPO_SOON);
    T_ASSERT(!spo_dark(&fix, code));
    T_ASSERT(spo_cast(&fix, code));
    spo_end(&fix);
}

/* The hold is the ability's: a second Wind Walk takes the first one's place and frees it. */
TEST(wc3_spell_running, a_second_wind_walk_frees_the_first) {
    uint32_t const own = SPO_ID('A','O','w','k'), other = SPO_ID('A','N','w','k');
    spoFix_t fix;
    spo_begin(&fix, SPO_ID('O','b','l','a'), own, other);
    T_ASSERT(spo_cast(&fix, own));
    spo_run(SPO_SOON * 2);
    T_ASSERT(spo_dark(&fix, own) && !spo_dark(&fix, other));
    T_ASSERT(spo_cast(&fix, other));
    T_ASSERT(!spo_dark(&fix, own) && spo_dark(&fix, other));
    T_ASSERT(!spo_cast(&fix, other));
    T_ASSERT(spo_cast(&fix, own));
    spo_end(&fix);
}

/* A shield from elsewhere (a potion, another ability) leaves the own one ready; cast besides, both are held for as long
 * as the shield, which the second renewed, is on. Then the unit can be hurt again. */
TEST(wc3_spell_running, two_divine_shields_are_held_until_the_shield_is_gone) {
    uint32_t const own = SPO_ID('A','H','d','s'), other = SPO_ID('A','C','d','s');
    spoFix_t fix;
    spo_begin(&fix, SPO_ID('H','p','a','l'), own, other);
    T_ASSERT(spo_cast(&fix, own));
    spo_run(SPO_SOON);
    T_ASSERT(spo_dark(&fix, own) && !spo_dark(&fix, other));
    T_ASSERT(spo_cast(&fix, other));
    spo_run(20); /* 2 s, the own one's length; the other one's is 4 s */
    T_ASSERT(S_UnitInvulnerable(fix.unit));
    T_ASSERT(spo_dark(&fix, own) && spo_dark(&fix, other));
    T_ASSERT(!spo_cast(&fix, own) && !spo_cast(&fix, other));
    spo_run(25);
    T_ASSERT(!S_UnitInvulnerable(fix.unit));
    T_ASSERT(!spo_dark(&fix, own) && !spo_dark(&fix, other));
    spo_end(&fix);
}

/* A script that takes the buff ends the shield: ours left the Paladin invulnerable for the rest of its time. */
TEST(wc3_spell_running, a_shield_without_its_buff_protects_nobody) {
    spoFix_t fix;
    spo_begin(&fix, SPO_ID('H','p','a','l'), SPO_ID('A','H','d','s'), 0);
    T_ASSERT(spo_cast(&fix, SPO_ID('A','H','d','s')));
    spo_run(SPO_SOON);
    T_ASSERT(S_UnitInvulnerable(fix.unit));
    spo_remove(&fix, SPO_ID('B','H','d','s'));
    spo_run(1);
    T_ASSERT(!S_UnitInvulnerable(fix.unit));
    T_Damage(fix.unit, fix.unit, (int)SPO_HIT);
    T_FEQ(fix.unit->health.value, SPO_LIFE - SPO_HIT, 1.0f);
    spo_end(&fix);
}

/* The hold comes back with a saved game. */
TEST(wc3_spell_running, a_save_keeps_a_divine_shield_held) {
    cstring_t const path = Test_TempPath("spell-running.bin");
    uint32_t const code = SPO_ID('A','H','d','s');
    spoFix_t fix;
    spo_begin(&fix, SPO_ID('H','p','a','l'), code, 0);
    T_ASSERT(spo_cast(&fix, code));
    spo_run(SPO_SOON);
    T_ASSERT(WriteGame(path));
    spo_run(25);
    T_ASSERT(!spo_dark(&fix, code));
    T_ASSERT(ReadGame(path));
    remove(path);
    T_ASSERT(spo_dark(&fix, code));
    T_ASSERT(!spo_cast(&fix, code));
    spo_run(25);
    T_ASSERT(!S_UnitInvulnerable(fix.unit) && spo_cast(&fix, code));
    spo_end(&fix);
}

#endif
