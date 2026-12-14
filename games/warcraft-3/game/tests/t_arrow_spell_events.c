#ifdef BZ_TESTS
/*
 * t_arrow_spell_events.c - the spell events of an arrow ordered at a unit (#1380).
 *
 * 1.29.2 casts an arrow ordered at a unit through the attack that carries it (tools/parity/probes/arrow-spell-events.j,
 * Searing, Black, Frost and Incinerate): SPELL_CHANNEL and SPELL_CAST naming the target when that swing starts,
 * SPELL_EFFECT at its damage point, where the arrow leaves the bow, and SPELL_FINISH and SPELL_ENDCAST naming no
 * target when the swing's weapon cooldown runs out; the attack then goes on without the arrow and without events. The
 * engine fired none of them. A 0.3 s damage point and a 1.5 s cooldown here, with no attack speed bonus.
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
bool run_test_jass_reforged(cstring_t src);

#define ASE_MANA 500 // mana points; more than the arrows cost, so a shot is never refused for mana
#define ASE_FRAMES 30 // frames; 3 s, two swings of the 1.5 s cooldown

static char const ase_abilities[] =
    "ID;PWXL;N;E\nB;X6;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"DataA1\"\nC;X6;K\"targs1\"\n"
    "C;X1;Y2;K\"ANba\"\nC;X2;K\"ANba\"\nC;X3;K1\nC;X4;K13\nC;X5;K15\nC;X6;K\"enemy,ground,organic\"\n"
    "C;X1;Y3;K\"AHfa\"\nC;X2;K\"AHfa\"\nC;X3;K1\nC;X4;K7\nC;X5;K20\nC;X6;K\"enemy,ground,organic\"\n"
    "E\n";

static char const ase_profile[] =
    "[AHfa]\nOrder=flamingarrows\nUnorder=unflamingarrows\n"
    "[ANba]\nOrderon=blackarrowon\nOrderoff=blackarrowoff\nOrder=blackarrow\n";

/* The EFFECT trigger records the caster's mana; check_unspent asserts it is still the order's ASE_MANA. */
static char const ase_script[] =
    "globals\n"
    "  real mana = -1.0\n"
    "endglobals\n"
    "function onEffect takes nothing returns nothing\n"
    "  set mana = GetUnitState(GetTriggerUnit(), UNIT_STATE_MANA)\n"
    "endfunction\n"
    "function check_unspent takes nothing returns nothing\n"
    "  call BJassAssert(mana == 500.0, \"mana at EFFECT \" + R2S(mana))\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)\n"
    "  call TriggerAddAction(t, function onEffect)\n"
    "endfunction\n";

static EVENTTYPE const ase_types[] = {
    EVENT_PLAYER_UNIT_SPELL_CHANNEL,
    EVENT_PLAYER_UNIT_SPELL_CAST,
    EVENT_PLAYER_UNIT_SPELL_EFFECT,
    EVENT_PLAYER_UNIT_SPELL_FINISH,
    EVENT_PLAYER_UNIT_SPELL_ENDCAST,
};

typedef struct { slkTestData_t *rows, *old; edict_t *archer, *foe; } aseWorld_t;

/* Player 0's archer with `code` learned, idle and facing player 1's paused Footman 300 away, inside its range. */
static aseWorld_t ase_begin(uint32_t code) {
    static UnitAbilities_t none = { .abilList = "" };
    aseWorld_t w = { parse_slk_string(ase_abilities) };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(ase_profile));
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, 2) {
        edict_t *unit = alloc_test_unit(i ? MAKEFOURCC('h','f','o','o') : MAKEFOURCC('h','r','i','f'), 0, -300.0f * i);
        unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->s.player = i;
        unit->health.value = unit->health.max_value = 5000;
        unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
        unit->unitinfo.MoveSpeed = 270.0f; unit->unitinfo.TurnSpeed = 1.0f;
        unit->collision = 16.0f;
        unit->unit_state->armor_value = 0;
        unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_MISSILE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .backswingPoint = 0.5f, .range = 600.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile.speed = 1500.0f);
        gi.LinkEntity(unit);
        unit->stand(unit);
        *(i ? &w.foe : &w.archer) = unit;
    }
    w.archer->s.angle = -M_PI / 2; /* facing the Footman, so the swing starts with no turn */
    w.foe->unit_state->attack1.type = ATK_NONE;
    w.archer->data.UnitAbilities = &none;
    w.archer->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    w.archer->mana.value = w.archer->mana.max_value = ASE_MANA;
    return w;
}

static void ase_end(aseWorld_t *w) {
    reset_entities();
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* The index in ase_types of the archer's spell event `e`, -1 for any other event. */
static int ase_kind(aseWorld_t const *w, gameEvent_t const *e) {
    FOR_LOOP(k, sizeof(ase_types) / sizeof(*ase_types)) if (e->type == ase_types[k] && e->edict == w->archer) return (int)k;
    return -1;
}

/* Order the arrow, run ASE_FRAMES frames and note each of the archer's spell events: the frame it came on (0 for the
 * order itself), its target, and the frames of its first swing and of the mana drop. */
static void ase_run(aseWorld_t *w, uint32_t code, cstring_t order) {
    int frame_of[5] = { -1, -1, -1, -1, -1 }, count[5] = { 0 }, swing = -1, paid = -1;
    edict_t *target_of[5] = { NULL };
    uint32_t seen = level.events.write;
    float const mana = w->archer->mana.value;
    T_ASSERT(unit_issuetargetorder(w->archer, order, w->foe));
    FOR_LOOP(f, ASE_FRAMES + 1) {
        if (f) level.time += FRAMETIME, level.framenum++, G_RunEntities();
        for (; seen < level.events.write; seen++) {
            gameEvent_t const *e = G_QueuedEvent(seen);
            int const k = ase_kind(w, e);
            if (e->type == EVENT_PLAYER_UNIT_ATTACKED && e->source == w->archer && swing < 0) swing = (int)f;
            if (k < 0) continue;
            if (!count[k]++) frame_of[k] = (int)f, target_of[k] = e->source;
            T_EQ(e->value, (int32_t)code);
        }
        if (paid < 0 && w->archer->mana.value < mana) paid = (int)f;
    }
    FOR_LOOP(k, 5) T_EQ(count[k], 1);
    T_ASSERT(swing >= 0);
    /* CHANNEL and CAST with the swing, EFFECT at its 0.3 s damage point, FINISH and ENDCAST at its 1.5 s cooldown.
     * Retail's caster still has its mana at EFFECT and has paid by FINISH (Black Arrow pays as the arrow leaves,
     * Searing Arrows as it hits). */
    T_EQ(frame_of[0], swing);
    T_EQ(frame_of[1], swing);
    T_EQ(frame_of[2], swing + 3);
    T_ASSERT(paid >= frame_of[2] && paid < frame_of[3]);
    T_EQ(frame_of[3], swing + 15);
    T_EQ(frame_of[4], swing + 15);
    T_ASSERT(target_of[0] == w->foe && target_of[1] == w->foe && target_of[2] == w->foe);
    T_NULL(target_of[3]);
    T_NULL(target_of[4]);
    /* The attack went on: the archer still attacks the Footman. */
    T_ASSERT(w->archer->goalentity == w->foe);
}

TEST(wc3_arrow_spell_events, searing_arrows_at_a_unit_cast_through_its_attack) {
    aseWorld_t w = ase_begin(MAKEFOURCC('A','H','f','a'));
    ase_run(&w, MAKEFOURCC('A','H','f','a'), "flamingarrowstarg");
    ase_end(&w);
}

TEST(wc3_arrow_spell_events, black_arrow_at_a_unit_casts_through_its_attack) {
    aseWorld_t w = ase_begin(MAKEFOURCC('A','N','b','a'));
    ase_run(&w, MAKEFOURCC('A','N','b','a'), "blackarrow");
    ase_end(&w);
}

/* A game saved between the arrow's EFFECT and its FINISH loads with the cast still begun and its arrow gone. */
TEST(wc3_arrow_spell_events, a_saved_arrow_cast_keeps_its_phase) {
    cstring_t path = Test_TempPath("arrow-spell-events-save.bin");
    aseWorld_t w = ase_begin(MAKEFOURCC('A','N','b','a'));
    T_ASSERT(unit_issuetargetorder(w.archer, "blackarrow", w.foe));
    for (int f = 0; f < ASE_FRAMES && !w.archer->unit_state->arrow_launched; f++)
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
    T_EQ(w.archer->unit_state->arrow_cast, MAKEFOURCC('A','N','b','a'));
    T_EQ(w.archer->unit_state->arrow_launched, 1);
    T_ASSERT(WriteGame(path));
    w.archer->unit_state->arrow_cast = w.archer->unit_state->arrow_launched = 0;
    T_ASSERT(ReadGame(path));
    T_EQ(w.archer->unit_state->arrow_cast, MAKEFOURCC('A','N','b','a'));
    T_EQ(w.archer->unit_state->arrow_launched, 1);
    remove(path);
    ase_end(&w);
}

/* Black Arrow pays as its arrow leaves, in the frame of its EFFECT; the EFFECT trigger still runs first and sees the
 * mana unspent, as every spell's (#643). 1.29.2's Dark Ranger: 204 mana at EFFECT, 199 at FINISH. */
TEST(wc3_arrow_spell_events, an_arrows_effect_trigger_sees_its_mana_unspent) {
    aseWorld_t w = ase_begin(MAKEFOURCC('A','N','b','a'));
    T_ASSERT(run_test_jass_reforged(ase_script));
    T_ASSERT(unit_issuetargetorder(w.archer, "blackarrow", w.foe));
    for (int f = 0; f < ASE_FRAMES && !w.archer->unit_state->arrow_launched; f++)
        level.time += FRAMETIME, level.framenum++, G_RunEntities();
    T_ASSERT(w.archer->mana.value < ASE_MANA);
    jass_callbyname(level.vm, "check_unspent", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_arrow_spell_events: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    ase_end(&w);
}
#endif
