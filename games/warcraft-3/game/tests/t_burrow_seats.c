#ifdef BZ_TESTS
/* #3311: an Orc Burrow whose first Peon takes several seats has no attack and never gets one again, and the rate of its
 * shots goes by the seats that are taken. Ours counted Peons for both. No stock unit is affected, as a Peon takes one.
 * Measured in 1.29.2 with tools/parity/probes/burrow-seats.j; see docs/games/warcraft-3/orc-burrows.md. */
#include "t_utils.h"

static char const bsq_abilities[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\n"
    "C;Y2;X1;K\"Abun\"\nC;X2;K\"Abun\"\nC;X3;K1\nC;X4;K4\n"
    "C;Y3;X1;K\"Astd\"\nC;X2;K\"Astd\"\nC;X3;K1\nE\n";
static char const bsq_weapons[] =
    "C;Y1;X1;K\"unitWeapID\"\nC;X2;K\"weapsOn\"\nC;X3;K\"cool1\"\nC;X4;K\"dmgplus1\"\n"
    "C;X5;K\"dice1\"\nC;X6;K\"sides1\"\nC;X7;K\"atkType1\"\nC;X8;K\"weapTp1\"\n"
    "C;Y2;X1;K\"otrb\"\nC;X2;K1\nC;X3;K4\nC;X4;K22\n"
    "C;X5;K1\nC;X6;K5\nC;X7;K\"pierce\"\nC;X8;K\"missile\"\nE\n";

typedef struct {
    slkTestData_t *rows[2], *old[2];
    UnitData_t size[3]; /* by the seats a unit takes */
} bsqFixture_t;

static void bsq_begin(bsqFixture_t *f) {
    memset(f, 0, sizeof(*f));
    reset_entities();
    setup_test_world();
    f->rows[0] = parse_slk_string(bsq_abilities);
    f->rows[1] = parse_slk_string(bsq_weapons);
    f->old[0] = G_SetSLKRows("AbilityData", f->rows[0]);
    f->old[1] = G_SetSLKRows("UnitWeapons", f->rows[1]);
    FOR_LOOP(i, 3) f->size[i].cargoSize = i;
    T_ASSERT(G_TestPushAbilityConfig("[Astd]\nArt=BTNStandDown.blp\n[CmdStop]\nArt=BTNStop.blp\n"
                                     "[CmdAttack]\nArt=BTNAttack.blp\n"));
}

static void bsq_end(bsqFixture_t *f) {
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", f->old[0]);
    G_SetSLKRows("UnitWeapons", f->old[1]);
    FOR_LOOP(i, 2) free_slk_rows(f->rows[i]);
}

static edict_t *bsq_burrow(void) {
    static UnitAbilities_t const skills = { .abilList = "Abun,Astd" };
    edict_t *burrow = alloc_test_unit(FS_SLKKey("otrb"), 256, 256);
    burrow->data.UnitAbilities = &skills;
    burrow->data.UnitWeapons = G_UnitWeapons(FS_SLKKey("otrb"));
    burrow->svflags |= SVF_MONSTER;
    burrow->stand = unit_stand;
    burrow->unit_state->attack1 = (unitAttack_t){ .type = ATK_PIERCE, .weapon = WPN_MISSILE, .cooldown = 4, .damageBase = 22 };
    return burrow;
}

static bool bsq_button(edict_t *burrow, cstring_t command) {
    gameCommandButton_t buttons[12];
    FOR_LOOP(i, G_GetCommandButtons(burrow, buttons, 12)) if (!strcmp(buttons[i].command, command)) return true;
    return false;
}

/* The loads of the probe, a digit for a Peon of that many seats that boards and a minus for the first aboard leaving. */
TEST(wc3_burrow_seats, the_first_aboard_arms_a_burrow_only_if_it_takes_one_seat) {
    static struct {
        cstring_t load;
        bool armed;
        uint32_t seats;
    } const cases[] = {
        { "", false, 0 },   { "1", true, 1 },     { "11", true, 2 },    { "1111", true, 4 }, { "2", false, 2 },
        { "22", false, 4 }, { "12", true, 3 },    { "21", false, 3 },   { "112", true, 4 },  { "12-", true, 2 },
        { "21-", false, 1 }, { "1-", false, 0 },  { "1-1", true, 1 },   { "2-1", false, 1 }, { "1-2", false, 2 },
        { "21-1", false, 2 }, { "2-1-1", false, 1 },
    };
    bsqFixture_t f;
    bsq_begin(&f);
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        edict_t *burrow = bsq_burrow();
        for (char const *step = cases[i].load; *step; step++) {
            if (*step == '-') {
                T_ASSERT(S_CargoUnloadAt(burrow, 0));
                continue;
            }
            edict_t *peon = alloc_test_unit(FS_SLKKey("opeo"), 256, 256);
            peon->data.UnitData = f.size + (*step - '0');
            peon->s.player = burrow->s.player;
            T_ASSERT(S_CargoTryLoad(burrow, peon));
        }
        bool const armed = S_UnitAttackSlotEnabled(burrow, 0), stop = bsq_button(burrow, STR_CmdStop);
        if (armed != cases[i].armed || stop != armed || bsq_button(burrow, STR_CmdAttack) != armed)
            fprintf(stderr, "load '%s': armed %d, Stop %d\n", cases[i].load, armed, stop);
        T_EQ(armed, cases[i].armed);
        T_EQ(stop, cases[i].armed);
        T_EQ(bsq_button(burrow, STR_CmdAttack), cases[i].armed);
        T_EQ(bsq_button(burrow, "Astd"), cases[i].seats > 0);
        T_FEQ(burrow->unit_state->attack1.cooldown, 4.0f / (1 + cases[i].seats), 0.01f);
    }
    bsq_end(&f);
}

/* It stays without an attack through a saved game, also while nobody is aboard. */
TEST(wc3_burrow_seats, a_save_keeps_a_burrow_disarmed) {
    cstring_t const path = Test_TempPath("burrow-seats.bin");
    bsqFixture_t f;
    bsq_begin(&f);
    edict_t *burrow = bsq_burrow(), *peon = alloc_test_unit(FS_SLKKey("opeo"), 256, 256);
    peon->s.player = burrow->s.player;
    peon->data.UnitData = f.size + 2;
    T_ASSERT(S_CargoTryLoad(burrow, peon));
    T_ASSERT(S_CargoUnloadAt(burrow, 0));
    T_ASSERT(G_GetCargo(burrow)->muted);
    T_ASSERT(WriteGame(path));
    G_GetCargo(burrow)->muted = false;
    T_ASSERT(ReadGame(path));
    remove(path);
    T_ASSERT(G_GetCargo(burrow) && G_GetCargo(burrow)->muted);
    bsq_end(&f);
}
#endif
