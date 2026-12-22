#ifdef BZ_TESTS
/*
 * t_spell_touch.c — the hit for nothing a spell at a unit begins with (#3103, #3120).
 *
 * 1.29.2 (tools/parity/probes/buff-events.j and buff-splash.j, tabled in docs/games/warcraft-3/status-effects.md): a
 * spell aimed at a unit whose owner shares no spells with the caster's alerts the owner, raises EVENT_UNIT_DAMAGED with
 * 0 by the caster before its buff is on, and the unit and its friends go for the caster. An ally's and one's own unit
 * get none of it, a unit of a player who is only passive the event alone. Only five spells raised the event here, and no
 * buff alerted anybody or was answered.
 */
#include "t_utils.h"
#include "../skills/s_skills.h"

bool check_jass(cstring_t func);

static char const spt_rows[] =
    "ID;PWXL;N;E\nB;X12;Y24;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Dur1\"\nC;X5;K\"HeroDur1\"\nC;X6;K\"Rng1\"\nC;X7;K\"Area1\"\n"
    "C;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"levels\"\nC;X12;K\"DataC1\"\n"
#define SPT_ROW(Y, CODE, AREA, A, B, BUFF) \
    "C;Y" #Y ";X1;K\"" CODE "\"\nC;X2;K\"" CODE "\"\nC;X3;K\"ground,enemy,friend,neutral\"\nC;X4;K60\nC;X5;K60\nC;X6;K800\n" \
    "C;X7;K" #AREA "\nC;X8;K" #A "\nC;X9;K" #B "\nC;X10;K\"" BUFF "\"\nC;X11;K1\n"
    SPT_ROW(2, "Aslo", 0, 0, 0, "Bslo")
    SPT_ROW(3, "AHbn", 0, 0, 0, "BHbn")
    SPT_ROW(4, "Acri", 0, 0, 0, "Bcri")
    SPT_ROW(5, "Acrs", 0, 0, 0, "Bcrs")
    SPT_ROW(6, "Afae", 0, 4, 0, "Bfae")
    SPT_ROW(7, "ANpa", 0, 5, 0, "BNpa")
    SPT_ROW(8, "Auhf", 0, 1, 4, "BUhf")
    SPT_ROW(9, "Aprg", 0, 5, 0, "Bprg")
    SPT_ROW(10, "AEer", 0, 5, 0, "BEer")
    SPT_ROW(11, "Aens", 0, 0, 0, "Bena,Beng")
    SPT_ROW(12, "ANdh", 200, 0, 0, "BNdh")
    SPT_ROW(13, "ANfd", 0, 0, 1, "") "C;X12;K50\n" /* Finger of Death deals DataC */
    SPT_ROW(14, "AOcl", 0, 50, 1, "")
    SPT_ROW(15, "ANcl", 0, 0, 1, "")
    SPT_ROW(16, "ACfn", 200, 40, 30, "Bfro")
    SPT_ROW(17, "ACsl", 0, 0, 0, "BUsl,BUsp")
    SPT_ROW(18, "ACcy", 0, 1, 0, "Bcyc")
    SPT_ROW(19, "ACbn", 0, 0, 0, "BHbn")
    SPT_ROW(20, "ACtb", 0, 50, 0, "BPSE")
    SPT_ROW(21, "ACdc", 0, 100, 0, "")
    SPT_ROW(22, "Acht", 610, 0, 0, "BNht") /* around the caster, as far as the victim and not its friend */
    SPT_ROW(23, "AOeq", 100, 0, 0, "BOeq")
    SPT_ROW(24, "ANsi", 100, 8, 0, "BNsi") "E\n";

/* The victim's events: how many, the zeros among them, the ones with the buff on, the first one's amount. */
static char const spt_script[] =
    "globals\n unit caster\n unit victim\n unit mate\n integer hits = 0\n integer zeros = 0\n integer late = 0\n integer laid = 0\n real first = -1\n"
    " boolean valid = true\n integer deed = 0\nendglobals\n"
    "function Hit takes nothing returns nothing\n"
    " if hits == 0 then\n  set first = GetEventDamage()\n endif\n"
    " set hits = hits + 1\n"
    " if GetEventDamage() == 0.0 then\n  set zeros = zeros + 1\n  if GetUnitAbilityLevel(victim, '%s') > 0 then\n   set late = late + 1\n"
    "  endif\n endif\n"
    " set valid = valid and GetEventDamageSource() == caster and GetTriggerUnit() == victim\n"
    " if deed == 1 then\n  call RemoveUnit(victim)\n elseif deed == 2 then\n  call RemoveUnit(caster)\n endif\nendfunction\n"
    "function main takes nothing returns nothing\n local trigger t = CreateTrigger()\n"
    " set caster = CreateUnit(Player(%u), 'hfoo', 3600, 3000, 180)\n"
    " set victim = CreateUnit(Player(0), 'hfoo', 3000, 3000, 0)\n"
    " set mate = CreateUnit(Player(0), 'hfoo', 3000, 3200, 0)\n"
    " call SetUnitUserData(caster, 11)\n call SetUnitUserData(victim, 12)\n call SetUnitUserData(mate, 13)\n"
    " call TriggerRegisterUnitEvent(t, victim, EVENT_UNIT_DAMAGED)\n call TriggerAddAction(t, function Hit)\nendfunction\n"
    "function Silent takes nothing returns nothing\n call BJassAssert(hits == 0, \"no event\")\nendfunction\n"
    "function Zero takes nothing returns nothing\n"
    " call BJassAssert(valid and hits == 1 and zeros == 1 and late == 0, \"one zero before the buff\")\nendfunction\n"
    "function ZeroTwice takes nothing returns nothing\n"
    " call BJassAssert(valid and hits == 2 and zeros == 2 and late == 1, \"a zero before the buff and one with it\")\nendfunction\n"
    "function ZeroPair takes nothing returns nothing\n"
    " call BJassAssert(valid and hits == 2 and zeros == 2 and late == 0, \"two zeros before the buff\")\nendfunction\n"
    "function ZeroThrice takes nothing returns nothing\n"
    " call BJassAssert(valid and hits == 3 and zeros == 3 and late == 1, \"two zeros before the buff and one with it\")\nendfunction\n"
    "function ZeroHit takes nothing returns nothing\n"
    " call BJassAssert(valid and hits == 2 and zeros == 1 and first == 0.0, \"a zero before the damage\")\nendfunction\n"
    "function ZeroSplit takes nothing returns nothing\n"
    " call BJassAssert(valid and hits == 3 and zeros == 1 and first == 0.0, \"a zero, the ring and the aimed hit\")\nendfunction\n"
    "function Hits takes nothing returns nothing\n call BJassAssert(valid and hits == 1 and zeros == 0, \"the hit alone\")\nendfunction\n"
    "function Laid takes nothing returns nothing\n set laid = zeros\n set late = 0\nendfunction\n"
    "function Quiet takes nothing returns nothing\n call BJassAssert(valid and zeros == laid, \"silent at the end\")\nendfunction\n"
    "function Closed takes nothing returns nothing\n"
    " call BJassAssert(valid and zeros == laid + 1 and late == 0, \"a zero as the buff ends\")\nendfunction\n"
    "function ClosedTwice takes nothing returns nothing\n"
    " call BJassAssert(valid and zeros == laid + 2 and late == 0, \"two zeros as the buff ends\")\nendfunction\n"
    "function OneHit takes nothing returns nothing\n call BJassAssert(hits == 1, \"nothing after the removal\")\nendfunction\n"
    "function RemoveVictim takes nothing returns nothing\n set deed = 1\nendfunction\n"
    "function RemoveCaster takes nothing returns nothing\n set deed = 2\nendfunction\n";

static unsigned spt_pings;

static void spt_ping(edict_t *ent, vec2_t const *at, float duration, color32_t color, uint32_t flags) {
    (void)ent; (void)at; (void)duration; (void)color;
    if (flags & MINIMAP_PING_ALERT) spt_pings++;
}

enum { SPT_OWN = 0, SPT_FOE = 1, SPT_ALLY = 2, SPT_PASSIVE = 3 }; /* the caster's player; the victim is player 0's */

typedef struct {
    __typeof__(gi.MinimapPing) ping;
    slkTestData_t *rows, *old;
    edict_t *caster, *victim, *mate;
} sptFix_t;

static edict_t *spt_unit(int data) {
    static UnitAbilities_t const skills = {
        .abilList = "Aslo,AHbn,Acri,Acrs,Afae,ANpa,Auhf,Aprg,AEer,Aens,ANdh,ANfd,AOcl,ANcl,ACfn,"
                    "ACsl,ACcy,ACbn,ACtb,ACdc,Acht,AOeq,ANsi" };
    FILTER_EDICTS(ent, ent->inuse && ent->user_data == data) {
        ent->data.UnitAbilities = &skills;
        ent->mana.value = ent->mana.max_value = 1000;
        ent->health.value = ent->health.max_value = 500;
        ent->targtype = TARG_GROUND;
        ent->unit_state->defense_type = 0;
        ent->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
        ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .range = 90, .cooldown = 1, .damageBase = 10,
                                        .targetsAllowed = WC3_TARGET_FLAG_GROUND);
        ent->runtime.acquisition_range = 100.0f; /* the units stand further apart: only a hit draws one */
        return ent;
    }
    return NULL;
}

static bool spt_begin(sptFix_t *fix, uint32_t side, cstring_t buff) {
    static char script[4096];
    uint32_t const passive = 1u << ALLIANCE_PASSIVE, ally = passive | 1u << ALLIANCE_SHARED_SPELLS;
    reset_test_state(); /* a script of its own for each scene */
    setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    level.alliances[0][SPT_ALLY] = level.alliances[SPT_ALLY][0] = ally;
    level.alliances[0][SPT_PASSIVE] = level.alliances[SPT_PASSIVE][0] = passive;
    FOR_LOOP(i, 4) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    game.clients[0].ps.number = 0, game.clients[0].connected = true, g_edicts[0].client = &game.clients[0];
    game.clients[0].camera.state.position = (vec2_t){ 0.0f, 0.0f };
    game.constants.attackNotifyRange = 1250.0f, game.constants.attackNotifyDelay = 30.0f;
    G_ResetAttackAlerts();
    fix->ping = gi.MinimapPing, gi.MinimapPing = spt_ping;
    fix->rows = parse_slk_string(spt_rows), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    snprintf(script, sizeof(script), spt_script, buff && *buff ? buff : "Bzzz", (unsigned)side);
    bool const ran = run_test_jass(script);
    fix->caster = spt_unit(11), fix->victim = spt_unit(12), fix->mate = spt_unit(13);
    spt_pings = 0;
    T_ASSERT(ran && fix->caster && fix->victim && fix->mate);
    return ran && fix->caster && fix->victim && fix->mate;
}

static void spt_end(sptFix_t *fix) {
    gi.MinimapPing = fix->ping;
    game.clients[0].connected = false;
    G_ResetAttackAlerts();
    reset_entities(); setup_test_world();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
}

/* Lands every missile in the air where it is headed, and Chain Lightning's first strike. */
static void spt_cast(sptFix_t *fix, cstring_t spell) {
    T_ASSERT(S_CastUnitTargetSpell(fix->caster, FS_SLKKey(spell), fix->victim));
    FILTER_EDICTS(ent, ent->inuse && ent->owner == fix->caster && ent->movetype == MOVETYPE_FLYMISSILE)
        ent->currentmove->endfunc(ent);
    level.time += 500;
    FILTER_EDICTS(ent, ent->inuse && ent->think == chain_lightning_think) { ent->think(ent); break; }
}

static bool spt_fights(edict_t const *unit, edict_t const *foe) {
    return unit->goalentity == foe && unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}

static struct { cstring_t spell, buff, events; } const spt_spells[] = {
    { "Aslo", "Bslo", "Zero" },
    { "AHbn", "BHbn", "Zero" },
    { "Acri", "Bcri", "Zero" },
    { "Acrs", "Bcrs", "Zero" },
    { "Afae", "Bfae", "Zero" },
    { "ANpa", "BNpa", "ZeroThrice" },
    { "Auhf", "BUhf", "Zero" },
    { "Aprg", "Bprg", "ZeroPair" },
    { "AEer", "BEer", "Zero" },
    { "Aens", "Beng", "ZeroTwice" },
    { "ANdh", "BNdh", "ZeroTwice" },
    { "ANcl", "", "Zero" },
    { "ANfd", "", "ZeroHit" },
    { "ACfn", "Bfro", "ZeroSplit" },
    { "AOcl", "", "Hits" },
};

TEST(wc3_spell_touch, a_foes_spell_alerts_raises_a_zero_first_and_is_answered) {
    FOR_LOOP(i, sizeof(spt_spells) / sizeof(*spt_spells)) {
        sptFix_t fix;
        if (spt_begin(&fix, SPT_FOE, spt_spells[i].buff)) {
            spt_cast(&fix, spt_spells[i].spell);
            if (!check_jass(spt_spells[i].events)) T_STREQ(spt_spells[i].spell, spt_spells[i].events);
            if (*spt_spells[i].buff) T_ASSERT(S_UnitHasStatus(fix.victim, FS_SLKKey(spt_spells[i].buff)));
            if (spt_pings != 1 || !spt_fights(fix.mate, fix.caster)) T_STREQ(spt_spells[i].spell, "alerts and is answered");
        }
        spt_end(&fix);
    }
}

/* An area spell without damage raises no event. A unit under Howl of Terror or Earthquake goes for the caster all the
 * same, with its friend outside the area; one under Silence stands (buff-events.j, #3178). Here none of them moved. */
TEST(wc3_spell_touch, howl_and_earthquake_are_answered_without_an_event) {
    static struct { cstring_t spell, buff; bool answered; } const rows[] = {
        { "Acht", "BNht", true }, { "AOeq", "BOeq", true }, { "ANsi", "BNsi", false },
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        sptFix_t fix;
        if (spt_begin(&fix, SPT_FOE, rows[i].buff)) {
            uint32_t const code = FS_SLKKey(rows[i].spell);
            vec2_t const spot = { 0.0f, 0.0f };
            fix.victim->s.origin2 = spot; /* the test world's edge had put all three on one spot */
            fix.mate->s.origin2 = (vec2_t){ 0.0f, 200.0f };
            fix.caster->s.origin2 = (vec2_t){ 600.0f, 0.0f };
            T_ASSERT(i ? S_CastPointTargetSpell(fix.caster, code, &spot) : S_CastNoTargetSpell(fix.caster, code));
            FILTER_EDICTS(ent, ent->inuse && ent->owner == fix.caster && ent->think == earthquake_think) ent->think(ent);
            T_ASSERT(S_UnitHasStatus(fix.victim, FS_SLKKey(rows[i].buff)));
            T_ASSERT(!S_UnitHasStatus(fix.mate, FS_SLKKey(rows[i].buff)));
            T_ASSERT(check_jass("Silent"));
            if (spt_fights(fix.victim, fix.caster) != rows[i].answered || spt_fights(fix.mate, fix.caster) != rows[i].answered)
                T_STREQ(rows[i].spell, rows[i].answered ? "is answered" : "is not answered");
        }
        spt_end(&fix);
    }
}

/* Purge takes a unit of any side. */
TEST(wc3_spell_touch, only_a_player_without_shared_spells_is_touched) {
    static struct { uint32_t side; cstring_t events; unsigned pings; bool answered; } const rows[] = {
        { SPT_FOE, "ZeroPair", 1, true },
        { SPT_PASSIVE, "Zero", 0, false },
        { SPT_ALLY, "Silent", 0, false },
        { SPT_OWN, "Silent", 0, false },
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        sptFix_t fix;
        if (spt_begin(&fix, rows[i].side, "Bprg")) {
            spt_cast(&fix, "Aprg");
            T_ASSERT(check_jass(rows[i].events));
            T_EQ(S_UnitHasStatus(fix.victim, FS_SLKKey("Bprg")), rows[i].side == SPT_FOE);
            T_EQ(spt_pings, rows[i].pings);
            T_EQ(spt_fights(fix.victim, fix.caster), rows[i].answered);
            T_EQ(spt_fights(fix.mate, fix.caster), rows[i].answered);
        }
        spt_end(&fix);
    }
}

/* Death Coil heals an undead unit of a player who is only passive, after the zero; an ally's without one. */
TEST(wc3_spell_touch, a_death_coil_at_a_passive_players_undead_raises_the_zero_before_the_life) {
    FOR_LOOP(ally, 2) {
        sptFix_t fix;
        if (spt_begin(&fix, ally ? SPT_ALLY : SPT_PASSIVE, "")) {
            static UnitData_t undead;
            undead = *fix.victim->data.UnitData, undead.race = "undead";
            fix.victim->data.UnitData = &undead;
            fix.victim->health.value = 200;
            spt_cast(&fix, "ACdc");
            T_ASSERT(check_jass(ally ? "Silent" : "Zero"));
            T_FEQ(fix.victim->health.value, 300.0f, 0.01f);
        }
        spt_end(&fix);
    }
}

/* What takes the unit out of the fight closes with a zero as it runs out, the creeps' forms too (buff-expiry.j). Only
 * the stock Storm Bolt, War Stomp, Banish and Hex did. */
TEST(wc3_spell_touch, a_disable_that_runs_out_raises_a_closing_zero) {
    static struct { cstring_t spell, buff, events; } const rows[] = {
        { "ACbn", "BHbn", "Closed" },
        { "ACsl", "BUsl", "Closed" },
        { "ACtb", "BPSE", "Closed" },
        { "AEer", "BEer", "Closed" },
        { "Aprg", "Bprg", "Closed" },
        { "ACcy", "Bcyc", "ClosedTwice" },
        { "Aslo", "Bslo", "Quiet" },
        { "Acri", "Bcri", "Quiet" },
        { "ANpa", "BNpa", "Quiet" },
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        sptFix_t fix;
        if (spt_begin(&fix, SPT_FOE, rows[i].buff)) {
            spt_cast(&fix, rows[i].spell);
            T_ASSERT(check_jass("Laid"));
            level.time += 60000;
            unit_updatestatuses(fix.victim);
            if (!check_jass(rows[i].events)) T_STREQ(rows[i].spell, rows[i].events);
        }
        spt_end(&fix);
    }
}

/* A trigger on the zero takes one of the two away: the spell stops there, whichever handler it has. */
TEST(wc3_spell_touch, a_trigger_that_removes_a_unit_on_the_zero_ends_the_spell) {
    FOR_LOOP(i, sizeof(spt_spells) / sizeof(*spt_spells)) FOR_LOOP(victim, 2) {
        sptFix_t fix;
        if (spt_begin(&fix, SPT_FOE, spt_spells[i].buff)) {
            T_ASSERT(check_jass(victim ? "RemoveVictim" : "RemoveCaster"));
            spt_cast(&fix, spt_spells[i].spell);
            if (!victim && *spt_spells[i].buff) T_ASSERT(!S_UnitHasStatus(fix.victim, FS_SLKKey(spt_spells[i].buff)));
            if (!check_jass("OneHit")) T_STREQ(spt_spells[i].spell, victim ? "stops without its victim" : "stops without its caster");
        }
        spt_end(&fix);
    }
}
#endif
