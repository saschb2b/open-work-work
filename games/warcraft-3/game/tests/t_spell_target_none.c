#ifdef BZ_TESTS
/* #3282: whom the spell events of a cast without a target name, and the order they read at its end. 1.29.2, measured
 * with tools/parity/probes/spell-target-self.j: GetSpellTargetUnit is null for most of these spells and the caster for
 * some (Thunder Clap, War Stomp, Animate Dead); ours named the caster for nearly all. An instant spell's FINISH and
 * ENDCAST still read its order, inside the call that gave it; ours had stood the caster before them, so they read 0.
 * The script logs the caster's events: c CHANNEL, s CAST, e EFFECT, f FINISH, n ENDCAST, with the target and the
 * current order; then the answer of the native and the order after it.
 * See docs/games/warcraft-3/spell-cast-phases.md. */
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

#define STN_X 512.0f // world x; the caster's place, well inside the test world
#define STN_Y 512.0f // world y; the caster's place

/* The stock spells of the probe that 1.29.2 cast, by their own code. */
static struct { char const *code; bool names_caster; } const stn_spells[] = {
    { "AHtc", true }, { "AHre", true }, { "AOws", true }, { "AOvd", true }, { "AEfk", true }, { "AUan", true },
    { "AUls", true }, { "ANef", true }, { "ANms", true }, { "Amfl", true }, { "Atau", true }, { "Arpb", true },
    { "Arpl", true }, { "Arpm", true }, { "Adec", true }, { "ANbr", true }, { "ACtc", true }, { "Afzy", true },
    { "ANta", true }, { "Awrs", true }, { "AIhe", true },
    { "Amec", false }, { "AIct", false }, /* items: Mechanical Critter and Moonstone (#3291) */
    { "AHav", false }, { "AHwe", false }, { "AHds", false }, { "AHpx", false }, { "AOsf", false }, { "AOmi", false },
    { "AOwk", false }, { "AOww", false }, { "AEim", false }, { "AEme", false }, { "AEst", false }, { "AEsf", false },
    { "AEtq", false }, { "AEsv", false }, { "ANsg", false }, { "ANsq", false }, { "ANsw", false }, { "ANcr", false },
    { "ANrg", false }, { "ANlm", false }, { "ANht", false }, { "Aroa", false }, { "Abrf", false }, { "Arav", false },
    { "Absk", false }, { "Astn", false }, { "Abur", false }, { "ANav", false }, { "ACs8", false }, { "Arsq", false },
    { "Arsg", false }, { "ANwm", false }, { "ANwk", false },
};

TEST(wc3_spell_target_none, each_measured_spell_names_its_caster_or_nobody) {
    reset_entities(); setup_test_world();
    edict_t *const caster = alloc_test_unit(MAKEFOURCC('h','f','o','o'), STN_X, STN_Y);
    FOR_LOOP(i, sizeof(stn_spells) / sizeof(stn_spells[0])) {
        char const *c = stn_spells[i].code;
        uint32_t const from = level.events.write;
        S_SpellPublishEffect(caster, MAKEFOURCC(c[0], c[1], c[2], c[3]));
        T_EQ(level.events.write, from + 2); /* the player's event and the unit's */
        for (uint32_t e = from; e < level.events.write; e++) {
            edict_t const *const want = stn_spells[i].names_caster ? caster : NULL;
            if (G_QueuedEvent(e)->source != want) fprintf(stderr, "t_spell_target_none: %s\n", c);
            T_EQ(G_QueuedEvent(e)->source, want);
        }
    }
    reset_entities(); setup_test_world();
}

static char const stn_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Dur1\"\nC;X5;K\"HeroDur1\"\nC;X6;K\"BuffID1\"\n"
    "C;X1;Y2;K\"AHds\"\nC;X2;K\"AHds\"\nC;X3;K1\nC;X4;K15\nC;X5;K15\nC;X6;K\"BHds\"\n"
    "E\n";

static char const stn_script[] =
    "globals\n unit a = null\n string told = \"\"\n string mode = \"\"\nendglobals\n"
    "function current takes nothing returns string\n"
    " if GetUnitCurrentOrder(a) == 0 then\n  return \"none\"\n endif\n"
    " return OrderId2String(GetUnitCurrentOrder(a))\n"
    "endfunction\n"
    "function on_spell takes nothing returns nothing\n"
    " local string s = \" n:\"\n"
    " if GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_CHANNEL then\n  set s = \" c:\"\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_CAST then\n  set s = \" s:\"\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_EFFECT then\n  set s = \" e:\"\n"
    " elseif GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_FINISH then\n  set s = \" f:\"\n endif\n"
    " if GetSpellTargetUnit() == null then\n  set s = s + \"none:\"\n else\n  set s = s + \"self:\"\n endif\n"
    " set told = told + s + current()\n"
    " if mode == \"move\" and GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_ENDCAST then\n"
    "  call IssuePointOrder(a, \"move\", 100.0, 512.0)\n endif\n"
    " if mode == \"kill\" and GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_FINISH then\n  call KillUnit(a)\n endif\n"
    "endfunction\n"
    "function shield takes nothing returns nothing\n"
    " if IssueImmediateOrder(a, \"divineshield\") then\n  set told = told + \" true\"\n endif\n"
    " set told = told + \" then:\" + current()\n"
    "endfunction\n"
    "function walk takes nothing returns nothing\n call IssuePointOrder(a, \"move\", 900.0, 512.0)\nendfunction\n"
    "function endmove takes nothing returns nothing\n set mode = \"move\"\nendfunction\n"
    "function endkill takes nothing returns nothing\n set mode = \"kill\"\nendfunction\n"
    "function show takes nothing returns nothing\n call SetPlayerName(Player(0), told)\n set told = \"\"\nendfunction\n"
    "function on takes playerunitevent e returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)\n"
    " call TriggerAddAction(t, function on_spell)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " local group g = CreateGroup()\n"
    " call GroupEnumUnitsOfPlayer(g, Player(0), null)\n set a = FirstOfGroup(g)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_CHANNEL)\n call on(EVENT_PLAYER_UNIT_SPELL_CAST)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_EFFECT)\n call on(EVENT_PLAYER_UNIT_SPELL_FINISH)\n"
    " call on(EVENT_PLAYER_UNIT_SPELL_ENDCAST)\n"
    "endfunction\n";

typedef struct { slkTestData_t *rows, *old; edict_t *caster; } stnFix_t;

/* Player 0's Paladin with Divine Shield, and the script. */
static void stn_begin(stnFix_t *fix) {
    static UnitWeapons_t const weapons = { .castPoint = 0.4f, .castBackSwing = 0.5f };
    static UnitAbilities_t const abilities = { .abilList = "AHds" };
    edict_t *ent;
    memset(fix, 0, sizeof(*fix));
    reset_test_state(); /* a script of its own for each scene */
    reset_entities();
    setup_test_world();
    level.time = 5000;
    g_edicts[0].client = &game.clients[0], game.clients[0].ps.number = 0;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(stn_slk), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig("[AHds]\nOrder=divineshield\n"));
    fix->caster = ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), STN_X, STN_Y);
    ent->spawn_time = G_Time(), ent->s.player = 0, ent->svflags |= SVF_MONSTER, ent->targtype = TARG_GROUND;
    ent->stand = unit_stand, ent->die = unit_die, ent->think = monster_think, ent->collision = 16.0f;
    ent->movetype = MOVETYPE_STEP, ent->unitinfo.MoveSpeed = 270.0f, ent->unitinfo.TurnSpeed = 0.6f;
    ent->health.value = ent->health.max_value = 1000.0f;
    ent->mana.value = ent->mana.max_value = 1000.0f;
    ent->data.UnitWeapons = &weapons, ent->data.UnitAbilities = &abilities;
    gi.LinkEntity(ent);
    unit_stand(ent);
    level.started = level.scriptsStarted = true; /* the frames run the world and its events, so a script must be there */
    T_ASSERT(run_test_jass_reforged(stn_script));
}

static void stn_end(stnFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old), free_slk_rows(fix->rows);
    reset_entities();
}

/* Runs the script's function `name`. */
static void stn_do(cstring_t name) {
    jass_callbyname(level.vm, name, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_spell_target_none: %s: %s\n", name, jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* The log since the last look, without its leading space. */
static cstring_t stn_log(void) {
    stn_do("show");
    cstring_t const told = game.clients[0].jass.name;
    return told + (told[0] == ' ');
}

#define STN_BEGUN "c:none:divineshield s:none:divineshield e:none:divineshield f:none:divineshield"

TEST(wc3_spell_target_none, an_instant_spells_end_reads_its_order) {
    stnFix_t fix;
    stn_begin(&fix);
    stn_do("shield");
    T_STREQ(stn_log(), STN_BEGUN " n:none:divineshield true then:none");
    T_ASSERT(fix.caster->currentmove->think == ai_stand);
    stn_end(&fix);
}

/* The spell stops a walking Paladin, as before. */
TEST(wc3_spell_target_none, an_instant_spell_stops_a_walk_after_its_end) {
    stnFix_t fix;
    stn_begin(&fix);
    stn_do("walk");
    stn_do("shield");
    T_STREQ(stn_log(), STN_BEGUN " n:none:divineshield true then:none");
    T_ASSERT(fix.caster->currentmove->think == ai_stand);
    stn_end(&fix);
}

/* The order an ENDCAST trigger gives is the unit's from there: the cast that ends does not stand it. */
TEST(wc3_spell_target_none, an_order_given_at_the_end_stays) {
    FOR_LOOP(walking, 2) {
        stnFix_t fix;
        stn_begin(&fix);
        if (walking) stn_do("walk");
        stn_do("endmove");
        stn_do("shield");
        T_STREQ(stn_log(), STN_BEGUN " n:none:divineshield true then:move");
        T_ASSERT(fix.caster->currentmove->think != ai_stand);
        stn_end(&fix);
    }
}

/* A FINISH trigger that kills the caster leaves it dead. */
TEST(wc3_spell_target_none, a_caster_killed_at_the_end_stays_dead) {
    stnFix_t fix;
    stn_begin(&fix);
    stn_do("endkill");
    stn_do("shield");
    T_ASSERT(M_IsDead(fix.caster));
    T_ASSERT(fix.caster->currentmove->think != ai_stand);
    stn_end(&fix);
}

#endif
