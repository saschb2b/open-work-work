#ifdef BZ_TESTS

/* #647. Retail's cursor shows a circle for each targeted shape only with Targeting Image.
 * The same Footman casts the no-target version to check the art clock independently. */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static bool cha_splat;
static float cha_radius;

static void cha_write(pfWriteType_t type, void const *data) {
    if (type == PF_BYTE) cha_splat = *(int32_t const *)data == svc_cursor_splat;
    if (type == PF_FLOAT && cha_splat) cha_radius = *(float const *)data;
}

/* DataB controls the legal clicks independently of DataC's image. */
static void cha_press(int shape, int flags) {
    static UnitAbilities_t const abilities = { .abilList = "A0CH" };
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    char data[768];
    reset_entities();
    setup_test_world();
    snprintf(data, sizeof(data),
        "ID;PWXL;N;E\nB;X9;Y2;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Area1\"\nC;X5;K\"DataA1\"\n"
        "C;X6;K\"DataB1\"\nC;X7;K\"DataC1\"\nC;X8;K\"DataD1\"\nC;X9;K\"Rng1\"\n"
        "C;X1;Y2;K\"A0CH\"\nC;X2;K\"ANcl\"\nC;X3;K1\nC;X4;K250\nC;X5;K2.5\n"
        "C;X6;K%d\nC;X7;K%d\nC;X8;K1\nC;X9;K900\nE\n", shape, flags);
    slkTestData_t *rows = parse_slk_string(data), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *u = alloc_test_unit(FS_SLKKey("hfoo"), 512, 512), *clent = &g_edicts[0];
    clent->client = &game.clients[0];
    clent->inuse = clent->client->connected = true;
    clent->client->ps.number = u->s.player = 0;
    u->svflags |= SVF_MONSTER;
    u->stand = unit_stand;
    u->data.UnitAbilities = &abilities;
    G_SelectEntity(clent->client, u);
    memset(&clent->client->menu, 0, sizeof(clent->client->menu));
    clent->client->menu.ability_code = FS_SLKKey("A0CH");
    cha_radius = 0;
    cha_splat = false;
    gi.Write = cha_write;
    spell_cmd(clent);
    gi.Write = write;
    T_EQ(!!clent->client->menu.on_entity_selected, shape != 2);
    /* A unit-only mode also answers a ground click, by refusing it and staying open (#1211). */
    T_ASSERT(clent->client->menu.on_location_selected != NULL);
    if (shape == 1) {
        G_ClientCommand(clent, 3, (cstring_t[]){ "point", "512", "700" });
        T_EQ(G_GetIssuedOrderId(u), 0);
        T_ASSERT(clent->client->menu.on_entity_selected != NULL);
    }
    T_FEQ(cha_radius, flags == 3 ? 250.0f : 0.0f, 0.01f);
    G_CancelTargetMode(clent);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_channel_art, targeting_image_is_independent_of_target_type) {
    for (int shape = 1; shape <= 3; shape++) {
        cha_press(shape, 1);
        cha_press(shape, 3);
    }
}

/* Count each visual once, even when the fixture model outlasts the interval. */
static int cha_bursts(edict_t *unit) {
    int count = 0;
    FILTER_EDICTS(fx, fx->goalentity == unit && fx->think == G_EffectThink) {
        count++;
        G_FreeEdict(fx);
    }
    return count;
}

/* Paired 1.29.2 casts at DataD 0 and 1, same follow-through. A second burst must not recast the spell. */
static void cha_cast(bool repeat) {
    static char const data[] =
        "ID;PWXL;N;E\nB;X8;Y3;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\nC;X5;K\"DataB1\"\n"
        "C;X6;K\"DataD1\"\nC;X7;K\"Rng1\"\nC;X8;K\"targs1\"\n"
        "C;X1;Y2;K\"A0C0\"\nC;X2;K\"ANcl\"\nC;X3;K1\nC;X4;K2\nC;X5;K0\nC;X6;K0\n"
        "C;X1;Y3;K\"A0C1\"\nC;X2;K\"ANcl\"\nC;X3;K1\nC;X4;K2\nC;X5;K1\nC;X6;K1\n"
        "C;X7;K900\nC;X8;K\"ground,friend\"\nE\n";
    static UnitAbilities_t const abilities = { .abilList = "A0C0,A0C1" };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    slkTestData_t *rows = parse_slk_string(data), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[A0C0]\nCasterArt=TestUI\\Models\\anim_oneshot.mdx\n"
                                    "[A0C1]\nCasterArt=TestUI\\Models\\anim_oneshot.mdx\n"
                                    "TargetArt=TestUI\\Models\\anim_pulse.mdx\n"));
    edict_t *u = alloc_test_unit(FS_SLKKey("hfoo"), 512, 512), *t = alloc_test_unit(FS_SLKKey("hpea"), 700, 512);
    UnitData_t stats = { 0 };
    u->data.UnitData = &stats;
    u->data.UnitAbilities = &abilities;
    u->s.player = t->s.player = 0;
    u->health.value = t->health.value = 500;
    u->svflags |= SVF_MONSTER;
    t->svflags |= SVF_MONSTER;
    u->targtype = t->targtype = TARG_GROUND;
    u->stand = unit_stand;
    if (repeat) T_ASSERT(S_CastUnitTargetSpell(u, FS_SLKKey("A0C1"), t));
    else T_ASSERT(S_CastNoTargetSpell(u, FS_SLKKey("A0C0")));
    T_ASSERT(S_SpellIsChanneling(u));
    FOR_LOOP(i, 21) {
        bool const pulse = !i || (i % 10 == 0 && repeat);
        T_EQ(cha_bursts(u), pulse);
        T_EQ(cha_bursts(t), pulse && repeat);
        T_EQ(S_SpellIsChanneling(u), i < 20);
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    reset_entities();
}

TEST(wc3_channel_art, art_duration_repeats_until_follow_through) {
    cha_cast(false);
    cha_cast(true);
}

#endif
