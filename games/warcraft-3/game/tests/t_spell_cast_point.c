#ifdef BZ_TESTS

/* Retail 1.29.2 casts a spell in phases (docs/games/warcraft-3/spell-cast-phases.md): a caster facing away first
 * turns at its turnRate until it faces its target within 11.7 degrees, then waits out its cast point (castpt), then
 * the spell takes effect and its mana is spent, then the caster holds its backswing (castbsw) and stands. A stop
 * before the effect cancels the cast with nothing spent; an order during the backswing cuts it. Item uses and the
 * instant self-buffs (Divine Shield and its kind) take effect inside the order. Every spell used to take effect at
 * the order, with no turn, cast point or backswing (issue #587). Each test casts through the shared cast entry and
 * runs whole simulation frames through G_RunEntities. */

#include "test.h"
#include "../skills/s_skills.h"

#define SCP(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define SCP_NOVA SCP('A', 'U', 'f', 'n')
#define SCP_SHIELD SCP('A', 'H', 'd', 's')
#define SCP_HEAL SCP('A', 'h', 'e', 'a')
#define SCP_X 512.0f // world x; the caster's place, well inside the test world
#define SCP_Y 512.0f // world y; every unit's row
#define SCP_NEAR 300.0f // world units; caster to enemy, inside Frost Nova's 800 range
#define SCP_LIFE 1000.0f // hit points; every unit's
#define SCP_MANA 100.0f // mana; the caster's, above Frost Nova's cost
#define SCP_COST 75.0f // mana; the fixture's Frost Nova cost, not retail's 125, so no constant can pass for it
#define SCP_HIT 150.0f // hit points; Frost Nova's 50 area damage and its 100 more to the target, from the fixture
#define SCP_POINT 0.4f // seconds; the caster's castpt, the Mountain King's in UnitWeapons
#define SCP_SWING 0.5f // seconds; the caster's castbsw, the Mountain King's
#define SCP_RATE 0.5f // turnRate; radians per retail 0.03 s update, the Archmage's and the Lich's
#define SCP_STEP 30.0f // ms; retail's movement update, in which a unit turns its turnRate (t_turn_rate.c)
#define SCP_LIMIT 40 // frames; the bound of every wait loop, above the 11 the slowest test needs
#define SCP_HURT 980.0f // hit points; the autocast test's wounded ally, 20 short: one Heal fills it, so no next
                        // autocast follows the hold at once (heal-repeat.j: 20 ms later in 1.29.2)
#define SCP_HEALED 15.0f // hit points; below the 20 Heal can give and above what the ally regenerates meanwhile
#define SCP_HEAL_COOL 1.0f // seconds; Heal's Cool1, to whose end its backswing holds (heal-repeat.j, #1247)

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void order_stop(edict_t *ent);
void monster_think(edict_t *self);

/* Frost Nova as 1.29.2's AbilityData has its targets, range, area and damage, with a cost of the fixture's own;
 * Divine Shield, an instant self-buff, with its retail cost; Heal with its retail targets, range and cost. Frost
 * Nova's 8 s cooldown is retail's. */
static char const scp_abilities[] =
    "ID;PWXL;N;E\nB;X12;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"Dur1\"\nC;X10;K\"HeroDur1\"\nC;X11;K\"BuffID1\"\nC;X12;K\"Cool1\"\n"
    "C;X1;Y2;K\"AUfn\"\nC;X2;K\"AUfn\"\nC;X3;K\"air,ground,enemy\"\nC;X4;K75\nC;X5;K800\nC;X6;K200\n"
    "C;X7;K50\nC;X8;K100\nC;X9;K4\nC;X10;K2\nC;X11;K\"Bfro\"\nC;X12;K8\n"
    "C;X1;Y3;K\"AHds\"\nC;X2;K\"AHds\"\nC;X3;K\"\"\nC;X4;K25\nC;X9;K15\nC;X10;K15\nC;X11;K\"BHds\"\n"
    "C;X1;Y4;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K\"air,ground,friend,vuln,invu,self,organic,nonancient,neutral\"\n"
    "C;X4;K5\nC;X5;K250\nC;X7;K37\nC;X9;K0\nC;X10;K0\nC;X11;K\"Bhea\"\nC;X12;K1\n"
    "E\n";

static UnitAbilities_t const scp_spells = { .abilList = "AUfn,AHds" }, scp_priest = { .abilList = "Ahea" };
static UnitWeapons_t const scp_weapons = { .attacksEnabled = 1 }; /* Attack 1 only, with no cast timings */

/* The swapped-in AbilityData and the caster's own UnitData row, which carries its turn rate and cast timings. */
typedef struct { slkTestData_t *rows, *old; UnitData_t data; } scpFix_t;

static edict_t *scp_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(SCP('h', 'f', 'o', 'o'), x, SCP_Y);
    ent->spawn_time = G_Time(); ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; ent->collision = 16.0f;
    ent->health.value = ent->health.max_value = SCP_LIFE;
    unit_stand(ent);
    return ent;
}

/* A caster at SCP_X looking along `angle`, at war with player 1, with Frost Nova and Divine Shield. */
static edict_t *scp_begin(scpFix_t *fix, float angle) {
    edict_t *caster;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(scp_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    caster = scp_unit(0, SCP_X);
    fix->data = *caster->data.UnitData;
    fix->data.turnRate = SCP_RATE, fix->data.castPoint = SCP_POINT, fix->data.castBackSwing = SCP_SWING;
    caster->data.UnitData = &fix->data;
    caster->unitinfo.TurnSpeed = SCP_RATE; /* what spawn takes from the row */
    caster->data.UnitAbilities = &scp_spells;
    caster->mana.value = SCP_MANA; caster->mana.max_value = 1000;
    caster->s.angle = angle;
    return caster;
}

static void scp_end(scpFix_t *fix) {
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void scp_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

static bool scp_standing(edict_t const *ent) { return ent->currentmove && ent->currentmove->think == ai_stand; }

/* Frames until `target` is hurt, or SCP_LIMIT + 1 when it never is. */
static uint32_t scp_hit_frame(edict_t const *target) {
    FOR_LOOP(i, SCP_LIMIT) {
        scp_run(1);
        if (target->health.value < SCP_LIFE) return i + 1;
    }
    return SCP_LIMIT + 1;
}

/* Frames a unit of turnRate `rate` needs from facing straight away until it faces within the cast tolerance: it
 * turns `rate` in each 30 ms update, so rate * 100 / 30 radians a frame. */
static uint32_t scp_turn_frames(float rate) {
    return (uint32_t)ceilf(((float)M_PI - 0.2042f) / (rate * FRAMETIME / SCP_STEP));
}

static uint32_t scp_frames(float seconds) { return (uint32_t)ceilf(seconds * 1000.0f / FRAMETIME - 0.001f); }

/* The whole cast of a caster facing away: no damage and no mana spent while it turns and waits out its cast point,
 * then both at the cast point; the caster holds its backswing and stands when it ends. */
TEST(wc3_spell_cast_point, a_caster_turns_waits_its_cast_point_then_holds_its_backswing) {
    scpFix_t fix;
    edict_t *caster = scp_begin(&fix, (float)M_PI), *enemy = scp_unit(1, SCP_X + SCP_NEAR);
    uint32_t const effect = scp_turn_frames(SCP_RATE) + scp_frames(SCP_POINT);
    uint32_t hit, held = 0;

    T_ASSERT(S_CastUnitTargetSpell(caster, SCP_NOVA, enemy));
    T_FEQ(enemy->health.value, SCP_LIFE, 0.001f);
    T_FEQ(caster->mana.value, SCP_MANA, 0.001f);
    T_ASSERT(!scp_standing(caster));
    scp_run(effect - 1);
    T_FEQ(enemy->health.value, SCP_LIFE, 0.001f);
    T_FEQ(caster->mana.value, SCP_MANA, 0.001f);
    hit = scp_hit_frame(enemy);
    T_EQ(hit, 1u);
    T_STREQ(caster->animation_request, "spell");
    T_FEQ(enemy->health.value, SCP_LIFE - SCP_HIT, 0.001f);
    T_FEQ(caster->mana.value, SCP_MANA - SCP_COST, 0.001f);
    while (!scp_standing(caster) && held < SCP_LIMIT) scp_run(1), held++;
    T_EQ(held, scp_frames(SCP_SWING));
    scp_end(&fix);
}

/* The cast waits for the facing to come within 11.7 degrees, not the attack's half angle: 11.5 degrees off casts at
 * once, 11.9 degrees off turns first. */
TEST(wc3_spell_cast_point, the_cast_starts_within_eleven_point_seven_degrees) {
    float const offs[] = { 11.5f, 11.9f };
    uint32_t const frames[] = { scp_frames(SCP_POINT), 1 + scp_frames(SCP_POINT) };
    FOR_LOOP(i, 2) {
        scpFix_t fix;
        edict_t *caster = scp_begin(&fix, offs[i] * (float)M_PI / 180.0f), *enemy = scp_unit(1, SCP_X + SCP_NEAR);
        T_ASSERT(S_CastUnitTargetSpell(caster, SCP_NOVA, enemy));
        T_EQ(scp_hit_frame(enemy), frames[i]);
        scp_end(&fix);
    }
}

/* A stop during the cast point cancels the cast: no effect, no mana, no cooldown; the caster stands at once. */
TEST(wc3_spell_cast_point, a_stop_during_the_cast_point_spends_nothing) {
    scpFix_t fix;
    edict_t *caster = scp_begin(&fix, 0.0f), *enemy = scp_unit(1, SCP_X + SCP_NEAR);

    T_ASSERT(S_CastUnitTargetSpell(caster, SCP_NOVA, enemy));
    scp_run(scp_frames(SCP_POINT) / 2);
    order_stop(caster);
    T_ASSERT(scp_standing(caster));
    T_EQ(scp_hit_frame(enemy), SCP_LIMIT + 1u);
    T_FEQ(caster->mana.value, SCP_MANA, 0.001f);
    T_ASSERT(S_SpellCooldownReady(caster, SCP_NOVA));
    scp_end(&fix);
}

/* An order during the backswing cuts it: the caster stands at once, and the spell has taken effect. */
TEST(wc3_spell_cast_point, a_stop_during_the_backswing_cuts_it) {
    scpFix_t fix;
    edict_t *caster = scp_begin(&fix, 0.0f), *enemy = scp_unit(1, SCP_X + SCP_NEAR);

    T_ASSERT(S_CastUnitTargetSpell(caster, SCP_NOVA, enemy));
    T_EQ(scp_hit_frame(enemy), scp_frames(SCP_POINT));
    scp_run(1);
    T_ASSERT(!scp_standing(caster));
    order_stop(caster);
    T_ASSERT(scp_standing(caster));
    scp_run(scp_frames(SCP_SWING));
    T_ASSERT(scp_standing(caster));
    T_ASSERT(enemy->health.value < SCP_LIFE - SCP_HIT + 1.0f); /* hit once; it regenerates a little since */
    scp_end(&fix);
}

/* Divine Shield is instant in retail: it takes effect and spends its mana inside the order, with no turn, cast point
 * or backswing, however long the caster's own cast point is. */
TEST(wc3_spell_cast_point, an_instant_self_buff_takes_effect_inside_the_order) {
    scpFix_t fix;
    edict_t *caster = scp_begin(&fix, (float)M_PI);

    T_ASSERT(S_CastNoTargetSpell(caster, SCP_SHIELD));
    T_FEQ(caster->mana.value, SCP_MANA - 25.0f, 0.001f);
    T_ASSERT(scp_standing(caster));
    scp_end(&fix);
}

/* A cast saved during its cast point resumes there: the thinker, its phase and the time the phase ends, and the
 * caster's cast pose come back, and the effect lands when it would have. */
TEST(wc3_spell_cast_point, a_save_during_the_cast_point_resumes_it) {
    cstring_t path = Test_TempPath("spell-cast-point-save.bin");
    scpFix_t fix;
    edict_t *caster = scp_begin(&fix, 0.0f), *enemy = scp_unit(1, SCP_X + SCP_NEAR), *thinker = NULL;
    umove_t *move;
    uint32_t phase, end;

    T_ASSERT(S_CastUnitTargetSpell(caster, SCP_NOVA, enemy));
    FILTER_EDICTS(ent, ent->owner == caster && ent->think == S_SpellTargetApproachThink) thinker = ent;
    T_NOT_NULL(thinker);
    scp_run(1);
    move = caster->currentmove, phase = G_GetChannel(thinker)->phase, end = G_GetChannel(thinker)->phase_end;
    T_ASSERT(WriteGame(path));
    thinker->think = NULL; G_GetChannel(thinker)->phase = 0; G_GetChannel(thinker)->phase_end = 0;
    caster->currentmove = NULL;
    T_ASSERT(ReadGame(path));
    T_ASSERT(thinker->think == S_SpellTargetApproachThink);
    T_ASSERT(caster->currentmove == move);
    T_EQ(G_GetChannel(thinker)->phase, phase);
    T_EQ(G_GetChannel(thinker)->phase_end, end);
    T_EQ(scp_hit_frame(enemy), scp_frames(SCP_POINT) - 1);
    remove(path);
    scp_end(&fix);
}

/* A Priest attacking an enemy autocasts Heal on an ally behind it: the cast interrupts the attack, the Priest turns,
 * waits out its cast point and holds its backswing to Heal's cooldown, as 1.29.2's Priest held its order 1.01 s past
 * the effect, then attacks its target again, acquired afresh at the hold's end (t_post_cast_acquire.c, #1247). The attack used to be put back by
 * hand over the cast, which had no phases (S_TryUnitAICast's HACK, issue #587). */
TEST(wc3_spell_cast_point, an_autocast_during_an_attack_resumes_it_after_the_backswing) {
    scpFix_t fix;
    edict_t *priest = scp_begin(&fix, 0.0f), *enemy = scp_unit(1, SCP_X + 90.0f), *ally = scp_unit(0, SCP_X - 80.0f);
    uint32_t held = 0;

    priest->data.UnitAbilities = &scp_priest;
    priest->data.UnitWeapons = &scp_weapons;
    priest->die = unit_die; priest->think = monster_think; priest->movetype = MOVETYPE_STEP;
    priest->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_MAGIC, .weapon = WPN_NORMAL, .damageBase = 10,
                                       .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f,
                                       .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(priest); gi.LinkEntity(enemy); gi.LinkEntity(ally);
    ally->health.value = SCP_HURT;
    T_ASSERT(G_SetUnitAutocast(priest, SCP_HEAL, true));
    priest->runtime.acquisition_range = 600.0f; /* the Priest's */
    T_ASSERT(S_OrderAttack(priest, enemy)); /* no issued order: an attack the Priest took up itself */
    FOR_LOOP(i, SCP_LIMIT) {
        if (ally->health.value > SCP_HURT + SCP_HEALED) break;
        scp_run(1);
    }
    T_ASSERT(ally->health.value > SCP_HURT + SCP_HEALED);
    while (priest->currentmove && priest->currentmove->proc != CAbilityAttack && held < SCP_LIMIT) scp_run(1), held++;
    T_EQ(held, scp_frames(SCP_HEAL_COOL));
    T_ASSERT(priest->goalentity == enemy);
    scp_end(&fix);
}

#endif
