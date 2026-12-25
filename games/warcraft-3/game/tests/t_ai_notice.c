#ifdef BZ_TESTS

#include "t_utils.h"
#include "../skills/s_ai_cast.h"
#include "../units/bare_order.h"

/* #3255, #2345, #1247, #584. What a computer's units and the creeps cast in a fight, when and at whom, by the rules of
 * 1.29.2 (docs/games/warcraft-3/ai-spell-rules.md, ai-spell-rules.j, ai-spell-crowds.j). Each scene has one caster whose
 * spell has 1.29.2's numbers and one blow of one hit point. Nobody here walks or fights by himself, so what the caster
 * does is its answer to that blow. Ours cast between two of the caster's own blows, at whomever it was fighting. */
#define NTC_BOT 2 // player slot; a computer without an AI script, which none of these spells needs
#define NTC_FOE 1 // player slot; a person, the enemy of every caster
#define NTC_CREEP PLAYER_NEUTRAL_AGGRESSIVE // player slot; the caster is a creep, or its enemy
#define NTC_LIFE 1000.0f // hit points of a healthy caster and of its friend
#define NTC_MANA 500.0f // mana of a caster, several casts of any spell here
#define NTC_COST 75.0f // mana; every spell here
#define NTC_COOL 8.0f // seconds; every spell here, so that its rest tells a cast
#define NTC_BESIDE 90.0f // world units from the caster to an enemy that stands beside it
#define NTC_BEYOND 90.0f // world units beyond the cast range from where the others strike: the caster has to walk up

void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
void order_attack(edict_t *self, edict_t *target);

/* The numbers of one spell in AbilityData, in the order of ntc_heads. */
enum { NTC_RANGE, NTC_AREA, NTC_DUR, NTC_HERO_DUR, NTC_CAST, NTC_DATA, NTC_NUMBERS = NTC_DATA + 6 };
typedef struct {
    cstring_t id, targs;
    float num[NTC_NUMBERS];
    bool summons, forms; // brings a Footman; turns its target into one, whose type stands in DataB to DataE
} ntcSpell_t;

static ntcSpell_t const ntc_spells[] = {
    { "AHtb", "air,ground,debris,enemy,neutral,organic", { 600, 0, 5, 3, 0, 100 } },
    { "ACtb", "air,ground,organic,enemy,neutral", { 800, 0, 2, 2, 0, 100 } },
    { "AOhx", "air,ground,enemy,organic,neutral", { 800, 0, 15, 4, 0, 99 }, .forms = true },
    { "AHbn", "air,ground,nonsapper,organic", { 800, 0, 12, 4 } },
    { "Aply", "air,ground,nonhero,enemy,organic,neutral", { 500, 0, 60, 60, 0, 5 }, .forms = true },
    { "Acyc", "ground,enemy,neutral,organic", { 600, 0, 20, 6 } },
    { "Acri", "air,ground,enemy,organic,neutral", { 600, 0, 60, 10, 0, 0.75f, 0.5f, 0.5f } },
    { "Aens", "ground,air,enemy,neutral", { 500, 0, 12, 3, 0, 0.6f, 200, 128 } },
    { "AEer", "ground,enemy,neutral,organic", { 800, 0, 9, 3, 0, 15 } },
    { "Aprg", "air,ground,ward,vuln,invu,tree", { 700, 0, 15, 5, 0, 5, 0, 400 } },
    { "ANsi", "air,ground,enemy,organic,neutral", { 900, 200, 16, 8, 0, 8 } },
    { "AEmb", "air,ground,enemy,neutral", { 300, 0, 0, 0, 0, 50, 0.25f, 1 } },
    { "AHdr", "air,ground,organic,notself", { 600, 800, 6, 6, 0, 0, 15, 1 } },
    { "ACdr", "air,ground,organic", { 500, 950, 8, 8, 0, 55, 0, 1 } },
    { "ANdo", "air,ground,nonhero,organic", { 650, 0, 0, 0, 0, 40, 1, 120, 5 } },
    { "ANab", "ground,enemy,neutral,organic,air", { 700, 200, 15, 15, 0, 0, 0, 3, 8, 5, 1 } },
    { "ANso", "air,ground,enemy,neutral,organic", { 700, 0, 16, 7, 0, 7.81f, 1, 0.5f } },
    { "AEsh", "ground,air,enemy,neutral,organic", { 300, 0, 15.1f, 15.1f, 3, 10, 0.5f, 0, 3, 75 } },
    { "ANch", "air,ground,nonhero,enemy,neutral,organic", { 700, 0, 0, 0, 0, 5 } },
    { "ANtm", "air,ground,enemy,neutral,nonhero", { 650, 0, 0, 0, 0, 0.8f, 0, 5, 1 } },
    { "Atau", "air,ground,enemy,vuln,invu", { 0, 450 } },
    { "Aroa", "air,ground,friend,self", { 0, 500, 45, 45, 0, 0.25f } },
    { "AOcl", "air,ground,enemy,neutral,organic", { 700, 500, 0, 0, 0, 85, 4, 0.1f } },
    { "ANfl", "air,ground,enemy,neutral,organic", { 600, 125, 0.7f, 0, 0, 85, 3, 900, 300 } },
    { "AUfn", "ground,enemy,air,neutral,organic", { 800, 200, 4, 2, 0, 50, 100 } },
    { "AOsh", "ground,structure", { 700, 125, 0, 0, 0, 75, 900, 800, 125 } },
    { "AUcs", "ground,air", { 700, 100, 0, 0, 0, 75, 400, 800, 300 } },
    { "AUim", "ground,enemy,neutral,organic", { 700, 250, 2, 1, 0, 600, 0.3f, 75, 1 } },
    { "AHfs", "ground,enemy,neutral,friend,structure,self,tree,debris", { 800, 200, 9, 2.67f, 1.33f, 15, 0.33f, 4, 1, 0.75f, 90 } },
    { "AUin", "ground,structure,debris,enemy,neutral", { 900, 250, 4, 2, 0, 50, 180, 1 }, true },
    { "ANmo", "air,ground,structure,enemy,neutral", { 500, 300, 12, 12, 0, 20, 1.5f, 0.35f } },
    { "AUdd", "air,ground,structure,ward", { 1000, 300, 35, 35, 0, 0.04f, 1 } },
    { "Aclf", "vuln,invu,structure", { 1000, 300, 30, 30, 0, 2 } },
    { "AOws", "ground,organic", { 0, 250, 3, 2, 0, 30 } },
    { "AHtc", "ground,neutral,organic", { 0, 300, 5, 3, 0, 65, 0, 0.5f, 0.5f } },
    { "ANht", "air,ground,enemy,neutral", { 0, 500, 15, 15, 0, 0.3f } },
    { "AEfk", "air,ground,enemy,organic", { 0, 400, 0, 0, 0, 75, 300, 0, 100 } },
    { "AUls", "air,ground,enemy", { 0, 800, 30, 30, 0, 20, 0.2f, 7, 0.75f, 20 }, true },
    { "AEsf", "air,ground,structure,enemy,neutral", { 0, 1000, 45, 30, 0, 50, 1.5f, 0.35f } },
    { "ANst", "ground,structure,debris,enemy,neutral", { 300, 1000, 30, 30, 0, 2, 55, 60, 275, 0.2f } },
    { "AOww", "ground,structure,debris,enemy,neutral", { 0, 200, 7, 5, 0, 110 } },
    { "AHwe", "_", { 0, 200, 60, 60, 0, 1 }, true },
    { "AOsf", "_", { 800, 200, 60, 60, 0, 0, 2 }, true },
    { "AHpx", "_", { 0, 200, 0, 0, 0, 1 }, true },
    { "AHav", "_", { 0, 0.5f, 60, 60, 0, 5, 500, 20 } },
    { "AHds", "invu,vuln", { 0, 0, 15, 15 } },
    { "AOmi", "_", { 128, 1000, 60, 60, 0, 1, 0, 2, 0.5f } },
    { "AOwk", "air,ground,enemy,neutral", { 0, 0, 20, 20, 0, 0.6f, 0.1f, 40, 1 } },
};

/* What else holds in a scene. */
enum {
    NTC_HERO = 1 << 0, // the enemy is a Hero
    NTC_FLIES = 1 << 1, // it flies
    NTC_SHOOTS = 1 << 2, // its weapon reaches 500, not 90
    NTC_SUMMON = 1 << 3, // it was summoned
    NTC_TOWER = 1 << 4, // it is a building
    NTC_WILD = 1 << 5, // it is a creep
    NTC_NEAR = 1 << 6, // it stands beside the caster, as each does for a spell without a target or with a crowd
    NTC_MATE = 1 << 7, // it strikes a friend 300 away, who calls the caster
    NTC_TIRED = 1 << 8, // 100 of the caster's mana are spent
    NTC_FIGHTS = 1 << 9, // the caster has a weapon and is at the enemy
    NTC_SEEN = 1 << 10, // everybody sees the caster, whatever hides it
};

/* One scene. What is 0 below `flags` is as usual. */
typedef struct {
    cstring_t spell;
    float life; // the enemy's
    bool casts;
    uint32_t flags, crowd; // `crowd`: enemies beside the first, all round the caster
    float own, mana, blow; // the caster's life, the enemy's mana and the base damage of its weapon
} ntcCase_t;

/* At one enemy. For itself, whether the caster is a computer's or a creep. */
static ntcCase_t const ntc_single[] = {
    { "AHtb", 149, false },
    { "AHtb", 150, true },
    { "AHtb", 250, true },
    { "AHtb", 251, false },
    { "AHtb", 900, true, NTC_HERO },
    { "AHtb", 900, false, .own = 401 },
    { "AHtb", 900, true, .own = 399 },
    { "AHtb", 61, true, .own = 399 },
    { "AHtb", 59, false, .own = 399 },
    { "AOhx", 450, false },
    { "AOhx", 451, true },
    { "AOhx", 900, false, NTC_HERO },
    { "AHbn", 450, false },
    { "AHbn", 451, true },
    { "AHbn", 900, false, NTC_HERO },
    { "Aply", 450, false },
    { "Aply", 451, true },
    { "Aply", 451, false, NTC_TIRED },
    { "Aply", 100, true, NTC_TIRED, .mana = 100 },
    { "Aply", 100, false, NTC_TIRED, .mana = 99 },
    { "Acyc", 400, false },
    { "Acyc", 401, true },
    { "Acyc", 900, false, NTC_HERO },
    { "Acri", 50, false, .blow = 20 },
    { "Acri", 51, true, .blow = 20 }, /* 21 every 1.5 seconds */
    { "Acri", 420, false, .blow = 19 },
    { "Acri", 100, true, NTC_HERO, .blow = 20 },
    { "Acri", 101, false, NTC_HERO, .blow = 20 },
    { "Aens", 200, true },
    { "Aens", 201, false },
    { "Aens", 700, false },
    { "Aens", 701, true },
    { "Aens", 701, false, NTC_SHOOTS },
    { "Aens", 299, true, NTC_HERO | NTC_FLIES },
    { "Aens", 300, false, NTC_HERO | NTC_FLIES },
    { "Aens", 420, true, NTC_FLIES },
    { "AEer", 67, false }, /* they take 135 */
    { "AEer", 68, true },
    { "AEer", 135, true },
    { "AEer", 136, false },
    { "AEer", 900, true, NTC_HERO },
    { "AEer", 900, true, .own = 333 },
    { "AEer", 900, false, .own = 335 },
    { "Aprg", 420, true },
    { "Aprg", 420, false, NTC_SHOOTS },
    { "Aprg", 239, false, NTC_SUMMON }, /* it takes 400 of a summoned unit */
    { "Aprg", 241, true, NTC_SUMMON },
    { "ANsi", 100, true, .mana = 75 },
    { "ANsi", 100, false, .mana = 74 },
    { "ANsi", 99, false, .mana = 75 },
    { "ANsi", 900, false, NTC_HERO, .mana = 75 },
    { "AEmb", 420, true, NTC_NEAR, .mana = 50 },
    { "AEmb", 420, false, NTC_NEAR, .mana = 49 },
    { "AEmb", 420, false, .mana = 50 },
    { "AHdr", 420, true, NTC_TIRED, .mana = 90 }, /* it takes 90 */
    { "AHdr", 420, false, NTC_TIRED, .mana = 89 },
    { "AHdr", 420, false, .mana = 90 },
    { "ACdr", 219, false }, /* it takes 440 */
    { "ACdr", 220, true },
    { "ACdr", 440, true },
    { "ACdr", 441, false },
    { "ACdr", 441, true, .own = 560 },
    { "ANdo", 900, false },
    { "ANdo", 900, true, .own = 399 },
    { "ANab", 119, false, NTC_HERO }, /* the acid takes 120 */
    { "ANab", 120, true, NTC_HERO },
    { "ANab", 420, false },
    { "ANso", 54, false, NTC_HERO }, /* the fire takes 54.67 of a Hero */
    { "ANso", 55, true, NTC_HERO },
    { "ANso", 420, false },
    { "AEsh", 124, false, NTC_HERO }, /* the poison takes 125 */
    { "AEsh", 125, true, NTC_HERO },
    { "AEsh", 324, false },
    { "AEsh", 325, true },
    { "AEsh", 525, true },
    { "AEsh", 526, false },
    { "ANch", 399, false },
    { "ANch", 400, true },
    { "ANch", 100, true, .own = 399 },
    { "ANtm", 599, false },
    { "ANtm", 600, true },
    { "Atau", 420, false },
};

/* The computer's caster comes to a friend's help. */
static ntcCase_t const ntc_friends[] = {
    { "AOhx", 450, false, NTC_MATE },
    { "AOhx", 451, true, NTC_MATE },
    { "AHtb", 200, false, NTC_MATE },
    { "AHtb", 900, false, NTC_MATE, .own = 100 },
    { "AHtb", 900, true, NTC_MATE | NTC_HERO },
    { "AEer", 900, false, NTC_MATE, .own = 100 },
    { "AEer", 100, true, NTC_MATE },
    { "Atau", 420, true, NTC_MATE | NTC_NEAR },
    { "Atau", 420, false, NTC_MATE | NTC_NEAR, .own = 299 },
    { "Atau", 420, false, NTC_MATE | NTC_NEAR | NTC_TOWER },
};

/* The enemy is a creep. */
static ntcCase_t const ntc_wild[] = {
    { "AHtb", 200, true, NTC_WILD },
    { "AEer", 100, true, NTC_WILD },
    { "ANch", 420, true, NTC_WILD },
    { "AOws", 420, true, NTC_WILD, 2 },
    { "AOhx", 900, false, NTC_WILD },
    { "AHbn", 900, false, NTC_WILD },
    { "Aply", 900, false, NTC_WILD },
    { "Acyc", 900, false, NTC_WILD },
    { "Acri", 420, false, NTC_WILD, .blow = 40 },
    { "Aprg", 420, false, NTC_WILD },
    { "ANsi", 420, false, NTC_WILD, .mana = 200 },
    { "AEmb", 420, false, NTC_WILD | NTC_NEAR, .mana = 200 },
    { "ANdo", 420, false, NTC_WILD, .own = 399 },
    { "AUin", 420, false, NTC_WILD, 3 },
    { "ANht", 420, false, NTC_WILD, 3 },
};

/* At a crowd. */
static ntcCase_t const ntc_crowds[] = {
    { "AOcl", 420, false, 0, 1 },
    { "AOcl", 420, true, 0, 2 },
    { "AOcl", 84, false, 0, 2 }, /* it takes 85 */
    { "AOcl", 420, true, NTC_HERO },
    { "AOcl", 420, true, .own = 399 },
    { "ANfl", 420, false, 0, 1 },
    { "ANfl", 420, true, 0, 2 },
    { "ANfl", 420, true, NTC_HERO },
    { "AUfn", 420, false, 0, 1 },
    { "AUfn", 420, true, 0, 2 },
    { "AUfn", 420, true, NTC_HERO },
    { "AOsh", 420, false, 0, 1 },
    { "AOsh", 420, true, 0, 2 },
    { "AOsh", 420, true, 0, 1, .own = 399 },
    { "AUcs", 420, false, 0, 1 },
    { "AUcs", 420, true, 0, 2 },
    { "AUcs", 420, true, 0, 1, .own = 399 },
    { "AUim", 420, false, 0, 1 },
    { "AUim", 420, true, 0, 2 },
    { "AHfs", 420, false, NTC_NEAR },
    { "AHfs", 420, true, 0, 1 },
    { "AUin", 420, false, NTC_NEAR },
    { "AUin", 420, true, 0, 1 },
    { "ANmo", 420, false, 0, 3 },
    { "ANmo", 420, true, 0, 4 },
    { "ANdo", 200, false, 0, 1 }, /* five seconds of its 40 */
    { "ANdo", 200, true, 0, 2 },
    { "ANdo", 201, false, 0, 2 },
    { "AOws", 420, false, 0, 1 },
    { "AOws", 420, true, 0, 2 },
    { "AOws", 420, false, 0, 1, .own = 300 },
    { "AHtc", 420, false, 0, 1 },
    { "AHtc", 420, true, 0, 2 },
    { "ANht", 420, false, 0, 1 },
    { "ANht", 420, true, 0, 2 },
    { "ANht", 420, true, .own = 399 },
    { "AEfk", 420, false, 0, 1 },
    { "AEfk", 420, true, 0, 2 },
    { "AEfk", 420, true, .own = 399 },
    { "AEfk", 75, true, NTC_HERO }, /* they take 75 */
    { "AEfk", 76, false, NTC_HERO },
    { "AUls", 420, false, 0, 6 },
    { "AUls", 420, true, 0, 7 },
    { "AUls", 420, true, 0, 1, .own = 400 },
    { "AEsf", 420, false, 0, 3 },
    { "AEsf", 420, true, 0, 4 },
    { "ANst", 420, false, 0, 3 },
    { "ANst", 420, true, 0, 4 },
};

/* For the caster itself. */
static ntcCase_t const ntc_selfish[] = {
    { "AOww", 420, true, NTC_FIGHTS },
    { "AOww", 420, false, NTC_FIGHTS, 2, .own = 400 },
    { "AOww", 420, true, NTC_FIGHTS, 3, .own = 400 },
    { "AHwe", 420, false, 0, 1 },
    { "AHwe", 420, true, 0, 2 },
    { "AHwe", 420, true, .own = 500 },
    { "AOsf", 420, true },
    { "AOsf", 420, false, NTC_FLIES },
    { "AHpx", 420, true },
    { "AHav", 420, false, NTC_FIGHTS, .own = 501 },
    { "AHav", 420, true, NTC_FIGHTS, .own = 500 },
    { "AHav", 420, false, .own = 500 },
    { "AOmi", 420, true },
    { "AOmi", 420, false, NTC_TIRED, 1 },
    { "AOmi", 420, true, NTC_TIRED, 2 },
    { "AOmi", 420, true, NTC_TIRED, .own = 500 },
    { "AOwk", 420, false, .own = 334 },
    { "AOwk", 420, true, .own = 333 },
    { "AOwk", 420, false, NTC_SEEN, .own = 333 },
};
#define NTC_CHECK(table, owner) ntc_check(table, sizeof(table) / sizeof(*(table)), owner)

/* AbilityData with the spells above, and what it replaced. */
typedef struct { slkTestData_t *rows, *old; float hour; } ntcWorld_t;

static cstring_t ntc_text(void) {
    static cstring_t const heads[] = { "alias", "code", "targs1", "UnitID1", "Cost1", "Cool1", "Rng1", "Area1", "Dur1",
        "HeroDur1", "Cast1", "DataA1", "DataB1", "DataC1", "DataD1", "DataE1", "DataF1", "BuffID1" };
    static char text[32768];
    size_t at = (size_t)snprintf(text, sizeof(text), "ID;PWXL;N;E\nB;X18;Y%zu;D0\n", 1 + sizeof(ntc_spells) / sizeof(*ntc_spells));
    FOR_LOOP(x, sizeof(heads) / sizeof(*heads))
        at += (size_t)snprintf(text + at, sizeof(text) - at, "C;X%u;Y1;K\"%s\"\n", x + 1, heads[x]);
    FOR_LOOP(y, sizeof(ntc_spells) / sizeof(*ntc_spells)) {
        ntcSpell_t const *spell = ntc_spells + y;
        at += (size_t)snprintf(text + at, sizeof(text) - at, "C;X1;Y%u;K\"%s\"\nC;X2;K\"%s\"\nC;X3;K\"%s\"\nC;X5;K%g\nC;X6;K%g\n",
                               y + 2, spell->id, spell->id, spell->targs, NTC_COST, NTC_COOL);
        if (spell->summons) at += (size_t)snprintf(text + at, sizeof(text) - at, "C;X4;K\"hfoo\"\n");
        if (spell->forms) at += (size_t)snprintf(text + at, sizeof(text) - at, "C;X18;K\"BOhx\"\n"); /* no buff, no other form */
        FOR_LOOP(x, NTC_NUMBERS) {
            bool const form = spell->forms && x > NTC_DATA && x < NTC_DATA + 5;
            at += (size_t)snprintf(text + at, sizeof(text) - at, form ? "C;X%u;K\"hfoo\"\n" : "C;X%u;K%g\n", x + 7, spell->num[x]);
        }
    }
    T_ASSERT(at + 2 < sizeof(text));
    snprintf(text + at, sizeof(text) - at, "E\n");
    return text;
}

static ntcWorld_t ntc_begin(void) {
    ntcWorld_t w = { .rows = parse_slk_string(ntc_text()), .hour = G_GetTimeOfDay() };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    info = (mapInfo_t *)level.mapinfo;
    info->players[NTC_FOE].playerType = kPlayerTypeHuman;
    info->players[NTC_BOT].playerType = kPlayerTypeComputer;
    info->players[NTC_CREEP].playerType = kPlayerTypeNeutral;
    memset(level.alliances, 0, sizeof(level.alliances));
    game.clients[NTC_BOT].jass.controller = 1; /* MAP_CONTROL_COMPUTER */
    level.bots[NTC_BOT].aim_next = 0;
    G_SetTimeOfDay(12), G_UpdateTimeOfDay(); /* creeps are awake */
    w.old = G_SetSLKRows("AbilityData", w.rows);
    return w;
}

static void ntc_end(ntcWorld_t w) {
    reset_entities();
    G_SetTimeOfDay(w.hour), G_UpdateTimeOfDay();
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A unit without a weapon that looks for nobody. With `spells` it is a caster. */
static edict_t *ntc_unit(uint32_t owner, float x, float y, cstring_t spells) {
    static UnitAbilities_t lists[4];
    static uint32_t next;
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, y);
    unit->s.player = owner;
    unit->spawn_time = level.time;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand, unit->die = unit_die, unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->targtype = TARG_GROUND;
    unit->collision = 32;
    unit->unitinfo.MoveSpeed = 270;
    unit->health.value = unit->health.max_value = NTC_LIFE;
    unit->mana.value = unit->mana.max_value = spells ? NTC_MANA : 0;
    unit->data.UnitWeapons = NULL;
    if (spells) lists[next %= 4] = MAKE(UnitAbilities_t, .abilList = spells), unit->data.UnitAbilities = lists + next++;
    gi.LinkEntity(unit);
    unit_stand(unit);
    if (owner == NTC_CREEP) G_CreepGuardInit(unit);
    return unit;
}

static edict_t *ntc_armed(edict_t *unit, float range, float harm) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    unit->data.UnitWeapons = &weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = range > 200 ? WPN_MISSILE : WPN_NORMAL, .damageBase = harm,
        .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = range,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_AIR);
    return unit;
}

/* A fighter of the person's with `life`. */
static edict_t *ntc_foe(float x, float life) {
    edict_t *foe = ntc_armed(ntc_unit(NTC_FOE, x, 0, NULL), 90, 10);
    foe->health.value = life;
    return foe;
}

/* It has cast the spell or is on its way to do so. */
static bool ntc_answers(edict_t *caster, cstring_t spell) {
    return S_SpellOnItsWay(caster) || S_SpellIsChanneling(caster) || !S_SpellCooldownReady(caster, FS_SLKKey(spell));
}

static edict_t *ntc_enemy(ntcCase_t const *row, float x, float y) {
    static UnitBalance_t const hero = { .strength = 20 };
    uint32_t const flags = row->flags;
    edict_t *foe = ntc_unit(flags & NTC_WILD ? NTC_CREEP : NTC_FOE, x, y, NULL);
    ntc_armed(foe, flags & NTC_SHOOTS ? 500 : 90, row->blow ? row->blow : 10);
    foe->health.value = row->life;
    foe->mana.value = foe->mana.max_value = row->mana;
    if (flags & NTC_HERO) foe->data.UnitBalance = &hero;
    if (flags & NTC_FLIES) foe->targtype = TARG_AIR;
    if (flags & NTC_SUMMON) foe->summon_ability = MAKEFOURCC('A', 'H', 'w', 'e');
    if (flags & NTC_TOWER) foe->s.flags |= EF_BUILDING, foe->targtype = TARG_STRUCTURE;
    return foe;
}

/* Plays one scene. */
static bool ntc_casts(ntcCase_t const *row, uint32_t owner) {
    static float const ring[][2] = { { 60, 70 }, { 60, -70 }, { 0, 95 }, { -60, 70 }, { -60, -70 }, { 0, -95 }, { -95, 0 } };
    float range = 0;
    FOR_LOOP(i, sizeof(ntc_spells) / sizeof(*ntc_spells))
        if (!strcmp(ntc_spells[i].id, row->spell)) range = ntc_spells[i].num[NTC_RANGE];
    bool const beside = !range || row->crowd || (row->flags & NTC_NEAR);
    ntcWorld_t const w = ntc_begin();
    edict_t *caster = ntc_unit(owner, 0, 0, row->spell), *mate = row->flags & NTC_MATE ? ntc_unit(owner, -300, 0, NULL) : caster;
    edict_t *foe = ntc_enemy(row, beside ? NTC_BESIDE : range + NTC_BEYOND, 0);
    FOR_LOOP(i, row->crowd) ntc_enemy(row, ring[i][0], ring[i][1]);
    if (row->own) caster->health.value = row->own;
    if (row->flags & NTC_TIRED) caster->mana.value -= 100;
    if (row->flags & NTC_SEEN) unit_addtimedstatus(caster, "BEer", 1, 10.0f);
    if (row->flags & NTC_FIGHTS) order_attack(ntc_armed(caster, 100, 10), foe);
    T_Damage(mate, foe, 1);
    bool const casts = ntc_answers(caster, row->spell);
    ntc_end(w);
    return casts;
}

static void ntc_check(ntcCase_t const *rows, uint32_t count, uint32_t owner) {
    FOR_LOOP(i, count) {
        bool const casts = ntc_casts(rows + i, owner);
        if (casts != rows[i].casts)
            fprintf(stderr, "%s of player %u at %g life, flags %x, crowd %u, own life %g:\n", rows[i].spell, owner,
                    rows[i].life, rows[i].flags, rows[i].crowd, rows[i].own);
        T_EQ(casts, rows[i].casts);
    }
}

TEST(wc3_ai_notice, each_spell_goes_at_the_enemy_it_is_for) {
    NTC_CHECK(ntc_single, NTC_BOT);
    NTC_CHECK(ntc_single, NTC_CREEP);
}

TEST(wc3_ai_notice, a_friend_that_calls_brings_the_spells_too) {
    NTC_CHECK(ntc_friends, NTC_BOT);
}

TEST(wc3_ai_notice, half_of_the_spells_spare_the_creeps) {
    NTC_CHECK(ntc_wild, NTC_BOT);
}

TEST(wc3_ai_notice, a_crowd_is_worth_an_area) {
    NTC_CHECK(ntc_crowds, NTC_BOT);
    NTC_CHECK(ntc_crowds, NTC_CREEP);
}

/* Three are worth a War Stomp. One of them that a script has just removed is not there any more. */
TEST(wc3_ai_notice, a_removed_enemy_is_no_part_of_a_crowd) {
    static ntcCase_t const footman = { "AOws", 420, true };
    FOR_LOOP(removed, 2) {
        ntcWorld_t const w = ntc_begin();
        edict_t *chief = ntc_unit(NTC_CREEP, 0, 0, "AOws"), *foe = ntc_enemy(&footman, NTC_BESIDE, 0);
        edict_t *last = ntc_enemy(&footman, 60, -70);
        ntc_enemy(&footman, 60, 70);
        if (removed) G_DeferScriptUnitRemoval(last);
        T_Damage(chief, foe, 1);
        T_EQ(ntc_answers(chief, "AOws"), !removed);
        ntc_end(w);
    }
}

TEST(wc3_ai_notice, a_blow_brings_the_spells_for_the_caster_itself) {
    NTC_CHECK(ntc_selfish, NTC_BOT);
    NTC_CHECK(ntc_selfish, NTC_CREEP);
}

/* Divine Shield is up before the first blow lands, so also before the last one. A spell's damage does not raise it. */
TEST(wc3_ai_notice, a_shield_takes_the_blow_that_would_kill) {
    ntcWorld_t const w = ntc_begin();
    edict_t *paladin = ntc_unit(NTC_BOT, 0, 0, "AHds"), *foe = ntc_foe(NTC_BESIDE, 420);
    T_Damage(paladin, foe, 1);
    T_ASSERT(!ntc_answers(paladin, "AHds"));
    paladin->health.value = 5;
    S_ResolveAttackHit(foe, paladin, 10);
    T_ASSERT(ntc_answers(paladin, "AHds"));
    T_ASSERT(S_UnitInvulnerable(paladin));
    T_FEQ(paladin->health.value, 5, 0.001f);
    ntc_end(w);
}

/* How often it roars in 200 notices with `friends` beside it. */
static uint32_t ntc_roars(uint32_t friends) {
    ntcWorld_t const w = ntc_begin();
    edict_t *bear = ntc_unit(NTC_BOT, 0, 0, "Aroa"), *foe = ntc_foe(NTC_BESIDE, 420);
    uint32_t roars = 0;
    FOR_LOOP(i, friends) ntc_unit(NTC_BOT, -90, i * 90.0f, NULL);
    FOR_LOOP(i, 200) {
        T_Damage(bear, foe, 1);
        roars += ntc_answers(bear, "Aroa");
        S_SpellEndCooldown(bear, FS_SLKKey("Aroa"));
        bear->mana.value = NTC_MANA;
    }
    ntc_end(w);
    return roars;
}

TEST(wc3_ai_notice, a_roar_for_a_group_comes_one_time_in_ten) {
    uint32_t const roars = ntc_roars(2);
    T_ASSERT(roars >= 8 && roars <= 36);
    T_EQ(ntc_roars(1), 0);
}

/* Only who plays by itself casts by itself, and only while it is free. */
TEST(wc3_ai_notice, a_unit_that_is_not_free_casts_nothing) {
    enum { SCENE_FREE, SCENE_PERSON, SCENE_ILLUSION, SCENE_PAUSED, SCENE_WALKS, SCENE_AI_WALK, SCENES };
    FOR_LOOP(scene, SCENES) {
        ntcWorld_t const w = ntc_begin();
        edict_t *shaman = ntc_unit(scene == SCENE_PERSON ? 3 : NTC_BOT, 0, 0, "AOhx"), *foe = ntc_foe(NTC_BESIDE, 451);
        vec2_t const at = { -600, 0 };
        if (scene == SCENE_ILLUSION) shaman->aiflags |= AI_ILLUSION;
        if (scene == SCENE_PAUSED) G_SetUnitFlag(shaman, UNIT_FLAG_PAUSED, true);
        if (scene == SCENE_WALKS) T_ASSERT(unit_issueorder(shaman, "move", &at));
        if (scene == SCENE_AI_WALK) G_PublishIssuedPointOrder(shaman, ORDER_ID_AI_MOVE, &at, NTC_BOT, "AImove"); /* its captain's */
        T_Damage(shaman, foe, 1);
        T_EQ(ntc_answers(shaman, "AOhx"), scene == SCENE_FREE || scene == SCENE_AI_WALK);
        ntc_end(w);
    }
}

static void ntc_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_BotRunFrame();
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

static void ntc_put(edict_t *unit, float x) {
    unit->s.origin2.x = unit->s.origin.x = x;
    gi.LinkEntity(unit);
}

/* Hex goes at who comes within 50 of its range, to his edge (850 and his 32), without a blow. It looks every half a second. */
TEST(wc3_ai_notice, a_spell_notices_who_comes_near) {
    ntcWorld_t const w = ntc_begin();
    edict_t *shaman = ntc_unit(NTC_BOT, 0, 0, "AOhx"), *foe = ntc_foe(950, 451);
    ntc_run(12);
    ntc_put(foe, 883);
    ntc_run(6);
    T_ASSERT(!ntc_answers(shaman, "AOhx"));
    ntc_put(foe, 882);
    ntc_run(1); /* 1.9 seconds after the caster was made */
    T_ASSERT(!ntc_answers(shaman, "AOhx"));
    ntc_run(1);
    T_ASSERT(ntc_answers(shaman, "AOhx"));
    ntc_end(w);
}

/* Who stands there as the caster is made is noticed at its first look. Banish and Storm Bolt do not look round. */
TEST(wc3_ai_notice, a_spell_notices_who_is_there_from_the_start) {
    static struct { cstring_t spell; bool looks; } const rows[] = { { "AOhx", true }, { "Aply", true }, { "Acyc", true }, { "AHbn", false }, { "AHtb", false } };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        ntcWorld_t const w = ntc_begin();
        edict_t *caster = ntc_unit(NTC_BOT, 0, 0, rows[i].spell);
        ntc_foe(500, rows[i].looks ? 451 : 900);
        ntc_run(4);
        T_ASSERT(!ntc_answers(caster, rows[i].spell));
        ntc_run(1);
        T_EQ(ntc_answers(caster, rows[i].spell), rows[i].looks);
        ntc_run(10);
        T_EQ(ntc_answers(caster, rows[i].spell), rows[i].looks);
        ntc_end(w);
    }
}

/* An enemy who came while the caster was busy has to come once more. */
TEST(wc3_ai_notice, who_comes_while_the_caster_is_busy_is_missed) {
    ntcWorld_t const w = ntc_begin();
    edict_t *shaman = ntc_unit(NTC_BOT, 0, 0, "AOhx"), *foe = ntc_foe(950, 451);
    ntc_run(12);
    G_SetUnitFlag(shaman, UNIT_FLAG_PAUSED, true);
    ntc_put(foe, 600);
    ntc_run(6);
    G_SetUnitFlag(shaman, UNIT_FLAG_PAUSED, false);
    ntc_run(12);
    T_ASSERT(!ntc_answers(shaman, "AOhx"));
    ntc_put(foe, 950);
    ntc_run(6);
    ntc_put(foe, 600);
    ntc_run(6);
    T_ASSERT(ntc_answers(shaman, "AOhx"));
    ntc_end(w);
}

/* Blizzard falls on two who stand near its caster, Death and Decay on a building that shoots. */
TEST(wc3_ai_notice, storms_fall_on_who_stands_near) {
    static struct { ntcCase_t foe; uint32_t count; } const rows[] = {
        { { "AUdd", 900, true, NTC_TOWER | NTC_SHOOTS }, 1 },
        { { "AUdd", 900, false, NTC_SHOOTS }, 3 },
        { { "ANmo", 900, false }, 5 },
        { { "AUin", 900, true }, 2 },
        { { "AUin", 900, false }, 1 },
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        ntcWorld_t const w = ntc_begin();
        edict_t *caster = ntc_unit(NTC_BOT, 0, 0, rows[i].foe.spell);
        FOR_LOOP(k, rows[i].count) ntc_enemy(&rows[i].foe, 400, 70.0f * k - 140.0f);
        ntc_run(5);
        T_EQ(ntc_answers(caster, rows[i].foe.spell), rows[i].foe.casts);
        ntc_end(w);
    }
}

/* The cloud blinds a tower that shoots, for two of the caster's side at least. */
TEST(wc3_ai_notice, a_cloud_blinds_a_tower_for_a_group) {
    static ntcCase_t const tower = { "Aclf", 900, true, NTC_TOWER | NTC_SHOOTS }, hut = { "Aclf", 900, false, NTC_TOWER };
    FOR_LOOP(scene, 3) {
        ntcWorld_t const w = ntc_begin();
        edict_t *rider = ntc_unit(NTC_BOT, 0, 0, "Aclf"), *foe = ntc_enemy(scene == 1 ? &hut : &tower, 400, 0);
        if (scene != 2) ntc_unit(NTC_BOT, -200, 0, NULL);
        T_Damage(rider, foe, 1);
        T_EQ(ntc_answers(rider, "Aclf"), scene == 0);
        ntc_end(w);
    }
}

/* Every two seconds: a Hero before the others, then who has the most mana, and only in range. */
TEST(wc3_ai_notice, mana_burn_looks_round_by_itself) {
    static ntcCase_t const poor = { "AEmb", 420, true, .mana = 60 }, rich = { "AEmb", 420, true, .mana = 200 };
    static ntcCase_t const lord = { "AEmb", 420, true, NTC_HERO, .mana = 50 };
    ntcCase_t const *const scenes[][2] = { { &poor, &rich }, { &rich, &poor }, { &rich, &lord }, { &lord, &rich } };
    FOR_LOOP(i, sizeof(scenes) / sizeof(*scenes)) {
        ntcWorld_t const w = ntc_begin();
        edict_t *hunter = ntc_unit(NTC_BOT, 0, 0, "AEmb"), *foes[2];
        FOR_LOOP(k, 2) foes[k] = ntc_enemy(scenes[i][k], 200, k ? 100 : -100);
        ntc_enemy(&lord, 380, 0)->mana.value = 500; /* beyond its reach of 300 and both sizes */
        ntc_run(19);
        T_ASSERT(!ntc_answers(hunter, "AEmb"));
        ntc_run(1);
        T_ASSERT(ntc_answers(hunter, "AEmb"));
        T_ASSERT(G_GetIssuedOrderTarget(hunter) == foes[i == 0 || i == 2]);
        ntc_end(w);
    }
}

/* A creep that fights nets anybody who comes within 200 of the net's range, and walks up for it (#3255). A computer's unit
 * and a creep that only stands there with its weapon do not. */
TEST(wc3_ai_notice, a_creep_that_fights_nets_who_comes_near) {
    FOR_LOOP(scene, 3) {
        ntcWorld_t const w = ntc_begin();
        edict_t *raider = ntc_armed(ntc_unit(scene == 1 ? NTC_BOT : NTC_CREEP, 0, 0, "Aens"), 100, 10);
        edict_t *foe = ntc_foe(NTC_BESIDE, 420), *comer = ntc_foe(950, 420);
        T_ASSERT(G_TestPushAbilityConfig("[Aens]\nOrder=ensnare\n"));
        ntc_run(10); /* in its first second it finds all who are there */
        if (scene != 2) order_attack(raider, foe);
        ntc_run(5);
        T_ASSERT(!ntc_answers(raider, "Aens"));
        ntc_put(comer, 732);
        ntc_run(5);
        T_EQ(ntc_answers(raider, "Aens"), !scene);
        if (!scene) T_EQ(G_GetIssuedOrderTarget(raider), comer);
        G_TestPopAbilityConfig();
        ntc_end(w);
    }
}

/* Two casters of one computer, struck one after the other. */
static bool ntc_second(uint32_t difficulty, uint32_t gap) {
    ntcWorld_t const w = ntc_begin();
    edict_t *first = ntc_unit(NTC_BOT, 0, 0, "AOhx"), *second = ntc_unit(NTC_BOT, 0, 300, "AOhx");
    edict_t *one = ntc_foe(500, 451), *other = ntc_foe(-500, 451);
    game.clients[NTC_BOT].jass.ai_difficulty = difficulty;
    T_Damage(first, one, 1); /* the second hears of it too */
    T_ASSERT(ntc_answers(first, "AOhx"));
    T_ASSERT(!ntc_answers(second, "AOhx"));
    level.time += gap;
    T_Damage(second, other, 1);
    bool const casts = ntc_answers(second, "AOhx");
    ntc_end(w);
    return casts;
}

TEST(wc3_ai_notice, a_computer_orders_one_spell_a_second) {
    T_ASSERT(!ntc_second(WC3_AI_DIFFICULTY_NORMAL, 999));
    T_ASSERT(ntc_second(WC3_AI_DIFFICULTY_NORMAL, 1000));
    T_ASSERT(!ntc_second(WC3_AI_DIFFICULTY_NEWBIE, 2999));
    T_ASSERT(ntc_second(WC3_AI_DIFFICULTY_NEWBIE, 3000));
    T_ASSERT(ntc_second(WC3_AI_DIFFICULTY_INSANE, 0));
}

/* A creep calls twice a second at most: a golem without mana as its mate is struck throws nothing at a blow 0.499 seconds
 * later, and does at one after 0.5. */
TEST(wc3_ai_notice, a_creep_calls_for_help_every_half_a_second) {
    ntcWorld_t const w = ntc_begin();
    edict_t *golem = ntc_unit(NTC_CREEP, 0, 0, "ACtb"), *mate = ntc_unit(NTC_CREEP, -200, 0, NULL), *foe = ntc_foe(500, 200);
    golem->mana.value = 0;
    T_Damage(mate, foe, 1);
    golem->mana.value = NTC_MANA;
    level.time += 499;
    T_Damage(mate, foe, 1);
    T_ASSERT(!ntc_answers(golem, "ACtb"));
    level.time += 1;
    T_Damage(mate, foe, 1);
    T_ASSERT(ntc_answers(golem, "ACtb"));
    ntc_end(w);
}

/* Fix (#3255): a unit that fought by itself went on under the order of the spell it had cast round itself, under which it
 * casts nothing more. The Chieftain hexes the next one who strikes him. */
TEST(wc3_ai_notice, the_fight_goes_on_without_the_spells_order) {
    static ntcCase_t const footman = { "AOws", 420, true };
    ntcWorld_t const w = ntc_begin();
    edict_t *chief = ntc_armed(ntc_unit(NTC_BOT, 0, 0, "AOws,AOhx"), 100, 10), *foe = ntc_enemy(&footman, NTC_BESIDE, 0);
    ntc_enemy(&footman, 60, 70), ntc_enemy(&footman, 60, -70);
    order_attack(chief, foe);
    T_Damage(chief, foe, 1);
    T_ASSERT(!S_SpellCooldownReady(chief, FS_SLKKey("AOws")));
    T_EQ(G_GetCurrentOrderId(chief), 0);
    T_ASSERT(S_UnitAttackTarget(chief) == foe);
    foe->health.value = 451;
    T_Damage(chief, foe, 1);
    T_ASSERT(ntc_answers(chief, "AOhx"));
    ntc_end(w);
}

#endif
