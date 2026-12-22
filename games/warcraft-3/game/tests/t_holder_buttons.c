#ifdef BZ_TESTS
/* #3307: a holder's card leaves out what the holder cannot do now: Load and Battle Stations while every seat is taken,
 * and what lets units out while nobody is aboard. That goes by the ability's code; ours knew the ship's two rawcodes
 * alone, so a full Zeppelin kept Load and an empty mine Unload. Measured in 1.29.2 with
 * tools/parity/probes/input-hold-panel.j; see docs/games/warcraft-3/hold-panel.md. */
#include "t_utils.h"

/* Four holds of two seats with their stock abilities, and a map's own copies of a Zeppelin's (A000 to A002). */
static char const hbt_rows[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\n"
    "C;Y2;X1;K\"Sch3\"\nC;X2;K\"Acar\"\nC;X3;K1\nC;X4;K2\n"
    "C;Y3;X1;K\"Aloa\"\nC;X2;K\"Aloa\"\nC;X3;K1\n"
    "C;Y4;X1;K\"Adro\"\nC;X2;K\"Adro\"\nC;X3;K1\n"
    "C;Y5;X1;K\"Abun\"\nC;X2;K\"Abun\"\nC;X3;K1\nC;X4;K2\n"
    "C;Y6;X1;K\"Abtl\"\nC;X2;K\"Abtl\"\nC;X3;K1\n"
    "C;Y7;X1;K\"Astd\"\nC;X2;K\"Astd\"\nC;X3;K1\n"
    "C;Y8;X1;K\"Aenc\"\nC;X2;K\"Aenc\"\nC;X3;K1\nC;X4;K2\n"
    "C;Y9;X1;K\"Slo2\"\nC;X2;K\"Aloa\"\nC;X3;K1\n"
    "C;Y10;X1;K\"Adri\"\nC;X2;K\"Adri\"\nC;X3;K1\n"
    "C;Y11;X1;K\"Sch2\"\nC;X2;K\"Amtc\"\nC;X3;K1\nC;X4;K2\n"
    "C;Y12;X1;K\"Amel\"\nC;X2;K\"Amel\"\nC;X3;K1\n"
    "C;Y13;X1;K\"Amed\"\nC;X2;K\"Amed\"\nC;X3;K1\n"
    "C;Y14;X1;K\"A000\"\nC;X2;K\"Acar\"\nC;X3;K1\nC;X4;K2\n"
    "C;Y15;X1;K\"A001\"\nC;X2;K\"Aloa\"\nC;X3;K1\n"
    "C;Y16;X1;K\"A002\"\nC;X2;K\"Adro\"\nC;X3;K1\nE\n";

static char const hbt_art[] =
    "[Aloa]\nArt=BTNLoad.blp\n[Adro]\nArt=BTNUnload.blp\n[Abtl]\nArt=BTNBattleStations.blp\n[Astd]\nArt=BTNStandDown.blp\n"
    "[Slo2]\nArt=BTNLoad.blp\n[Adri]\nArt=BTNUnload.blp\n[Amel]\nArt=BTNGetCorpse.blp\n[Amed]\nArt=BTNDropCorpse.blp\n"
    "[A001]\nArt=BTNLoad.blp\n[A002]\nArt=BTNUnload.blp\n";

typedef struct {
    cstring_t name, abilities;
    cstring_t in, out; /* the buttons that take units in and let them out */
    bool in_when_full;
} hbtHolder_t;

static bool hbt_button(edict_t *holder, cstring_t code) {
    gameCommandButton_t buttons[12];
    FOR_LOOP(i, G_GetCommandButtons(holder, buttons, 12)) if (!strcmp(buttons[i].command, code)) return true;
    return false;
}

TEST(wc3_holder_buttons, a_card_shows_what_the_holder_can_do_now) {
    static hbtHolder_t const holders[] = {
        { "Zeppelin", "Sch3,Aloa,Adro", "Aloa", "Adro", false },
        { "Burrow", "Abun,Abtl,Astd", "Abtl", "Astd", false },
        { "mine", "Aenc,Slo2,Adri", "Slo2", "Adri", false },
        { "a map's own", "A000,A001,A002", "A001", "A002", false },
        { "Meat Wagon", "Sch2,Amel,Amed", "Amel", "Amed", true }, /* it keeps Get Corpse, as its autocast is set there */
    };
    static UnitAbilities_t skills[sizeof(holders) / sizeof(*holders)];
    UnitData_t const small = { .cargoSize = 1 };
    slkTestData_t *rows, *old;

    setup_test_world();
    rows = parse_slk_string(hbt_rows);
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(hbt_art));
    FOR_LOOP(i, sizeof(holders) / sizeof(*holders)) {
        hbtHolder_t const *want = holders + i;
        edict_t *holder = alloc_test_unit(FS_SLKKey("nzep"), 256, 256);
        cargo_t *hold = G_AddCargo(holder);
        skills[i] = (UnitAbilities_t){ .abilList = want->abilities };
        holder->data.UnitAbilities = skills + i;
        FOR_LOOP(aboard, 3) {
            bool const in = hbt_button(holder, want->in), out = hbt_button(holder, want->out);
            if (in != (aboard < 2 || want->in_when_full) || out != (aboard > 0))
                fprintf(stderr, "%s with %u of 2 aboard: in %d, out %d\n", want->name, (unsigned)aboard, in, out);
            T_EQ(in, aboard < 2 || want->in_when_full);
            T_EQ(out, aboard > 0);
            if (aboard == 2) break;
            hold->units[aboard] = alloc_test_unit(FS_SLKKey("hfoo"), 256, 256);
            hold->units[aboard]->data.UnitData = &small;
            hold->count++;
        }
    }
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* 1.29.2 frames Stop in green on a unit that stands and could walk. A Burrow and every tower show it plain, as
 * input-cards.j's do; ours knew the Arcane Tower alone. */
TEST(wc3_holder_buttons, stop_is_lit_only_on_who_can_move) {
    static UnitBalance_t const walks = { .speed = 270 }, stays = { .speed = 0 };
    gameCommandButton_t stop;
    setup_test_world();
    edict_t *unit = alloc_test_unit(FS_SLKKey("hfoo"), 256, 256);
    unit->data.UnitBalance = &walks;
    unit->stand(unit);
    T_ASSERT(G_BuildCommandButton(unit, STR_CmdStop, false, 0, &stop));
    T_ASSERT(stop.engaged);
    unit->aiflags |= AI_IMMOBILE; /* an Ancient that has rooted keeps its speed */
    T_ASSERT(G_BuildCommandButton(unit, STR_CmdStop, false, 0, &stop));
    T_ASSERT(!stop.engaged);
    unit->aiflags &= ~AI_IMMOBILE;
    unit->data.UnitBalance = &stays;
    T_ASSERT(G_BuildCommandButton(unit, STR_CmdStop, false, 0, &stop));
    T_ASSERT(!stop.engaged);
    reset_entities();
}
#endif
