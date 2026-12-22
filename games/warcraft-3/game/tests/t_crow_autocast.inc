static int rfc_faerie_orders(edict_t *druid, uint32_t first) {
    int count = 0;
    for (uint32_t i = first; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        if (evt->edict == druid && evt->type == EVENT_UNIT_ISSUED_ORDER &&
            evt->value == (int32_t)G_OrderId("faeriefireon")) count++;
    }
    return count;
}

/* Without Reec, which the crow's own Faerie Fire waits for (t_form_autocast.c has it researched). */
TEST(wc3_raven_form_cast, faerie_fire_order_only_on_landing) {
    rfcFix_t fix;
    edict_t *druid = rfc_begin(&fix, 1);
    slkTestData_t *forms = parse_slk_string(
        "ID;PWXL;N;E\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"auto\"\nC;X3;K\"abilList\"\n"
        "C;X1;Y2;K\"edot\"\nC;X2;K\"Afae\"\nC;X3;K\"Arav,Afae\"\n"
        "C;X1;Y3;K\"edtm\"\nC;X2;K\"Afa2\"\nC;X3;K\"Arav,Afa2\"\nE\n");
    slkTestData_t *old = G_SetSLKRows("UnitAbilities", forms);
    T_ASSERT(G_TestPushAbilityConfig("[Afa2]\nOrderon=faeriefireon\n[Afae]\nOrderon=faeriefireon\n"));
    /* The druid was made before these rows, without the Faerie Fire it takes off with. */
    UnitAbilities_t const carried = { .abilList = "Arav,Afae", .defaultActiveAbility = MAKEFOURCC('A','f','a','e') };
    druid->data.UnitAbilities = &carried;
    T_ASSERT(G_SetUnitAutocast(druid, carried.defaultActiveAbility, true));
    uint32_t start = level.events.write;
    T_EQ(rfc_change_frame(druid, "ravenform", MAKEFOURCC('e','d','t','m')), 0u);
    T_EQ(rfc_faerie_orders(druid, start), 0);
    T_EQ(druid->unit_state->autocast, MAKEFOURCC('A','f','a','2'));
    start = level.events.write;
    T_EQ(rfc_change_frame(druid, "unravenform", MAKEFOURCC('e','d','o','t')), 16u);
    T_EQ(rfc_faerie_orders(druid, start), 1);
    G_TestPopAbilityConfig();
    G_SetSLKRows("UnitAbilities", old);
    free_slk_rows(forms);
    rfc_end(&fix);
}
