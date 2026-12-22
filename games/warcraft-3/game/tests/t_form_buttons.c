#ifdef BZ_TESTS
/* #3313: a unit in its other form has the button that takes it back, with that way's icon and tooltip. In 1.29.2 the
 * bear shows Night Elf Form and the statue Gargoyle Form; ours showed a bear no button, so a player's Druid of the
 * Claw stayed one, and the statue the Stone Form it already had. Only Destroyer Form, which has no way back, leaves the
 * card. Measured with tools/parity/probes/input-form-buttons.j; see "The button of a form" in
 * docs/games/warcraft-3/command-card-layout.md. */
#include "t_utils.h"
#include "../skills/s_skills.h"

#define FBTN_ICONS "ReplaceableTextures\\CommandButtons\\"

/* Bear Form, Stone Form and Destroyer Form as 1.29.2's rows have them, as far as their buttons need it. */
static char const fbtn_rows[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Dur1\"\nC;X6;K\"HeroDur1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"UnitID1\"\n"
    "C;X1;Y2;K\"Abrf\"\nC;X2;K\"Abrf\"\nC;X3;K1\nC;X4;K25\nC;X5;K1.45\nC;X6;K1.45\nC;X7;K\"edoc\"\nC;X8;K\"edcm\"\n"
    "C;X1;Y3;K\"Astn\"\nC;X2;K\"Astn\"\nC;X3;K1\nC;X4;K0\nC;X5;K0.5\nC;X6;K0.5\nC;X7;K\"ugar\"\nC;X8;K\"ugrm\"\n"
    "C;X1;Y4;K\"Aave\"\nC;X2;K\"Aave\"\nC;X3;K1\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K\"uobs\"\nC;X8;K\"ubsp\"\nE\n";
static char const fbtn_units[] =
    "ID;PWXL;N;E\nC;X1;Y1;K\"unitBalanceID\"\nC;X1;Y2;K\"edoc\"\nC;X1;Y3;K\"edcm\"\nC;X1;Y4;K\"ugar\"\n"
    "C;X1;Y5;K\"ugrm\"\nC;X1;Y6;K\"uobs\"\nC;X1;Y7;K\"ubsp\"\nE\n";
static char const fbtn_profile[] =
    /* Bear Form's icons come from the fixture's NightElfAbilityFunc.txt. */
    "[Abrf]\nTip=Bear Form\nUntip=Night Elf Form\nOrder=bearform\nUnorder=unbearform\n"
    "[Astn]\nArt=BTNStoneForm.blp\nUnart=BTNGargoyle.blp\nTip=Stone Form\nUntip=Gargoyle Form\n"
    "Order=stoneform\nUnorder=unstoneform\n"
    "[Aave]\nArt=BTNDestroyer.blp\nUnart=BTNObsidianStatue.blp\nTip=Destroyer Form\nOrder=sphinxform\n";

static char fbtn_error[128]; /* the last error line the player was sent */

typedef struct {
    slkTestData_t *rows, *old_rows, *units, *old_units;
    UnitAbilities_t abilities;
    edict_t *unit;
} fbtnFix_t;

/* One more selected unit of the first player, with the fixture's abilities and 500 of 500 mana. */
static edict_t *fbtn_add(fbtnFix_t *fix, uint32_t type, float x) {
    edict_t *unit = alloc_test_unit(type, x, 0);
    unit->svflags |= SVF_MONSTER;
    unit->s.player = 0;
    unit->health.value = unit->health.max_value = 500;
    unit->mana.value = unit->mana.max_value = 500;
    unit->data.UnitAbilities = &fix->abilities;
    unit->stand = unit_stand;
    unit_stand(unit);
    G_SelectEntity(game.clients, unit);
    return unit;
}

/* A selected unit of the first player of `type` that has the one ability `list`. */
static void fbtn_begin(fbtnFix_t *fix, uint32_t type, char *list) {
    reset_entities();
    setup_test_world();
    fix->rows = parse_slk_string(fbtn_rows);
    fix->old_rows = G_SetSLKRows("AbilityData", fix->rows);
    fix->units = parse_slk_string(fbtn_units);
    fix->old_units = G_SetSLKRows("UnitBalance", fix->units);
    T_ASSERT(G_TestPushAbilityConfig(fbtn_profile));
    fix->abilities = MAKE(UnitAbilities_t, .abilList = list);
    g_edicts[0].inuse = true;
    g_edicts[0].client = game.clients;
    game.clients->connected = true;
    game.clients->ps.number = 0;
    fix->unit = fbtn_add(fix, type, 0);
}

/* The player's click on the button of `code`. */
static bool fbtn_click(edict_t *lead, uint32_t code) {
    abilityitem_t const item = S_AbilityItem(code);
    game.clients->menu.ability_code = code;
    return S_AbilityMessage(lead, A_COMMAND, &MAKE(abilityCall_t, .item = &item, .entity = &g_edicts[0]));
}

static void fbtn_end(fbtnFix_t *fix) {
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("UnitBalance", fix->old_units);
    free_slk_rows(fix->units);
    G_SetSLKRows("AbilityData", fix->old_rows);
    free_slk_rows(fix->rows);
}

TEST(wc3_form_buttons, a_form_shows_the_way_out_of_it) {
    static struct { uint32_t type; char *code; cstring_t art, tip; } const rows[] = {
        { MAKEFOURCC('e','d','o','c'), "Abrf", FBTN_ICONS "BTNBearForm.blp", "Bear Form" },
        { MAKEFOURCC('e','d','c','m'), "Abrf", FBTN_ICONS "BTNDruidOfTheClaw.blp", "Night Elf Form" },
        { MAKEFOURCC('u','g','a','r'), "Astn", "BTNStoneForm.blp", "Stone Form" },
        { MAKEFOURCC('u','g','r','m'), "Astn", "BTNGargoyle.blp", "Gargoyle Form" },
        { MAKEFOURCC('u','o','b','s'), "Aave", "BTNDestroyer.blp", "Destroyer Form" },
        { MAKEFOURCC('u','b','s','p'), "Aave", NULL, NULL }, /* a Destroyer never turns back */
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        gameCommandButton_t buttons[16], *form = NULL;
        fbtnFix_t fix;
        fbtn_begin(&fix, rows[i].type, rows[i].code);
        uint8_t const count = G_GetCommandButtons(fix.unit, buttons, 16);
        FOR_LOOP(j, count) if (!strcmp(buttons[j].command, rows[i].code)) form = buttons + j;
        T_EQ(form != NULL, rows[i].art != NULL);
        if (form && rows[i].art) {
            T_STREQ(form->art, rows[i].art);
            T_STREQ(form->tooltip, rows[i].tip);
        }
        fbtn_end(&fix);
    }
}

/* One click turns every selected Druid of the lead's form; the shared cast's click turned the lead alone. */
TEST(wc3_form_buttons, the_bears_button_orders_every_selected_bear_back) {
    fbtnFix_t fix;
    fbtn_begin(&fix, MAKEFOURCC('e','d','c','m'), "Abrf");
    edict_t *const second = fbtn_add(&fix, MAKEFOURCC('e','d','c','m'), 200);
    edict_t *const druid = fbtn_add(&fix, MAKEFOURCC('e','d','o','c'), 400);
    T_ASSERT(fbtn_click(fix.unit, MAKEFOURCC('A','b','r','f')));
    T_EQ(G_GetCurrentOrderId(fix.unit), G_OrderId("unbearform"));
    T_EQ(G_GetCurrentOrderId(second), G_OrderId("unbearform"));
    T_EQ(G_GetCurrentOrderId(druid), 0);
    T_FEQ(fix.unit->mana.value, 475.0f, 0.01f);
    T_FEQ(second->mana.value, 475.0f, 0.01f);
    fbtn_end(&fix);
}

static void fbtn_error_write(pfWriteType_t type, void const *value) {
    static bool error_layer;
    if (type == PF_BYTE) error_layer = *(int32_t const *)value == WC3_LAYER_COMMAND_ERROR;
    if (type != PF_UIFRAME || !error_layer) return;
    uiFrame_t const *frame = value;
    if (frame->text && *frame->text) strlcpy(fbtn_error, frame->text, sizeof(fbtn_error));
    error_layer = false;
}

static void fbtn_error_unicast(edict_t *recipient) { (void)recipient; }

/* The way back is paid for like the way in, so its icon turns blue without the mana. Ours took a taken form for a switch
 * that is on (Immolation), which goes off for nothing. */
TEST(wc3_form_buttons, a_form_without_its_mana_is_blue) {
    fbtnFix_t fix;
    gameCommandButton_t button = { 0 };
    fbtn_begin(&fix, MAKEFOURCC('e','d','c','m'), "Abrf");
    T_ASSERT(G_BuildCommandButton(fix.unit, "Abrf", false, 0, &button));
    T_ASSERT(!button.mana_dimmed);
    fix.unit->mana.value = 10;
    T_ASSERT(G_BuildCommandButton(fix.unit, "Abrf", false, 0, &button));
    T_ASSERT(button.mana_dimmed);
    T_ASSERT(!button.toggled); /* the card watches the mana of buttons without it */
    fbtn_end(&fix);
}

/* A form without its mana says so; the order alone refuses in silence, as Stone Form's click did on cooldown. */
TEST(wc3_form_buttons, a_refused_form_names_its_reason) {
    static struct { uint32_t type; char *list; uint32_t code; float mana; bool cools; cstring_t want; } const rows[] = {
        { MAKEFOURCC('e','d','c','m'), "Abrf", MAKEFOURCC('A','b','r','f'), 10, false, "Not enough mana." },
        { MAKEFOURCC('u','g','a','r'), "Astn", MAKEFOURCC('A','s','t','n'), 0, true, "Spell is not ready yet." },
    };
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.unicast) const unicast = gi.unicast;
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        fbtnFix_t fix;
        fbtn_begin(&fix, rows[i].type, rows[i].list);
        fix.unit->mana.value = rows[i].mana;
        if (rows[i].cools) S_SpellStartCooldownDuration(fix.unit, rows[i].code, 30.0f);
        fbtn_error[0] = 0;
        gi.Write = fbtn_error_write;
        gi.unicast = fbtn_error_unicast;
        fbtn_click(fix.unit, rows[i].code);
        gi.Write = write;
        gi.unicast = unicast;
        T_STREQ(fbtn_error, rows[i].want);
        T_EQ(G_GetCurrentOrderId(fix.unit), 0);
        fbtn_end(&fix);
    }
}
#endif
