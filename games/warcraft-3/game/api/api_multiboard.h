/* Warcraft III multiboards and texttags are server-owned JASS registries.
 * Multiboard display/minimize is per-client local, matching leaderboards.
 * Texttag presentation (TE_FLOATING_TEXT sync) is deferred; natives mutate state. */

static color32_t multiboard_color(int32_t r, int32_t g, int32_t b, int32_t a) {
    return MAKE(color32_t, (uint8_t)MAX(0, MIN(255, r)), (uint8_t)MAX(0, MIN(255, g)),
                (uint8_t)MAX(0, MIN(255, b)), (uint8_t)MAX(0, MIN(255, a)));
}

static struct gmultiboardcell_s *multiboard_item_cell(multiboardItem_t *item) {
    multiboard_t *board = G_MultiboardItemBoard(item);
    return board ? G_MultiboardCell(board, item->row, item->col) : NULL;
}

static void multiboard_each_cell(multiboard_t *board, void (*fn)(struct gmultiboardcell_s *, void *), void *ud) {
    if (!board || !board->inuse) return;
    FOR_LOOP(i, ARRAY_COUNT(board->cells)) fn(&board->cells[i], ud);
}

static void multiboard_set_style_cell(struct gmultiboardcell_s *cell, void *ud) {
    bool *flags = ud;
    cell->show_value = flags[0];
    cell->show_icon = flags[1];
}

static void multiboard_set_width_cell(struct gmultiboardcell_s *cell, void *ud) {
    cell->width = *(float *)ud;
}

/* A value past MAX_MULTIBOARD_VALUE keeps its first bytes, and says so: 1.29.2 drew every value a script literal holds. */
static void multiboard_set_value_cell(struct gmultiboardcell_s *cell, void *ud) {
    if (strlcpy(cell->value, ud, sizeof(cell->value)) >= sizeof(cell->value))
        fprintf(stderr, "WC3 multiboard: a %zu-byte cell value keeps its first %zu bytes\n", strlen(ud),
                sizeof(cell->value) - 1);
}

static void multiboard_set_value_color_cell(struct gmultiboardcell_s *cell, void *ud) {
    cell->value_color = *(color32_t *)ud;
    cell->value_color_set = true;
}

static void multiboard_set_icon_cell(struct gmultiboardcell_s *cell, void *ud) {
    strlcpy(cell->icon, ud, sizeof(cell->icon));
}

uint32_t CreateMultiboard(jass_t *j) {
    multiboard_t *board = G_AllocMultiboard();
    if (!board) {
        jass_rterror(j, "CreateMultiboard: multiboard registry is full");
        return jass_pushnullhandle(j, "multiboard");
    }
    return jass_pushlighthandle(j, board, "multiboard");
}

uint32_t DestroyMultiboard(jass_t *j) {
    G_FreeMultiboard(jass_checkhandle(j, 1, "multiboard"));
    return 0;
}

uint32_t MultiboardDisplay(jass_t *j) {
    multiboard_t *board = jass_checkhandle(j, 1, "multiboard");
    bool show = jass_checkboolean(j, 2);
    if (G_RunningMapMain()) return 0; /* 1.29.2 shows no board displayed in main(); G_RunningMapMain */
    G_SetMultiboardDisplayed(board, currentplayer, show);
    return 0;
}

uint32_t IsMultiboardDisplayed(jass_t *j) {
    API_EACH_PLAYER(IsMultiboardDisplayed);
    multiboard_t *board = jass_checkhandle(j, 1, "multiboard");
    return jass_pushboolean(j, G_IsMultiboardDisplayed(board, currentplayer));
}

uint32_t MultiboardSuppressDisplay(jass_t *j) {
    G_SuppressMultiboardDisplay(currentplayer, jass_checkboolean(j, 1));
    return 0;
}

uint32_t MultiboardMinimize(jass_t *j) {
    multiboard_t *board = jass_checkhandle(j, 1, "multiboard");
    bool minimize = jass_checkboolean(j, 2);
    G_SetMultiboardMinimized(board, currentplayer, minimize);
    return 0;
}

uint32_t IsMultiboardMinimized(jass_t *j) {
    API_EACH_PLAYER(IsMultiboardMinimized);
    multiboard_t *board = jass_checkhandle(j, 1, "multiboard");
    return jass_pushboolean(j, G_IsMultiboardMinimized(board, currentplayer));
}

uint32_t MultiboardSetTitleText(jass_t *j) {
    multiboard_t *board = jass_checkhandle(j, 1, "multiboard");
    cstring_t label = jass_checkstring(j, 2);
    if (board && board->inuse) {
        strlcpy(board->title, G_LevelString(label ? label : ""), sizeof(board->title));
        G_MarkMultiboardDirty(board);
    }
    return 0;
}

uint32_t MultiboardGetTitleText(jass_t *j) {
    multiboard_t *board = jass_checkhandle(j, 1, "multiboard");
    return jass_pushstring(j, board && board->inuse ? board->title : "");
}

/* MultiboardClear empties a board to no rows and no columns; scripts then size it again. */
uint32_t MultiboardClear(jass_t *j) {
    multiboard_t *board = jass_checkhandle(j, 1, "multiboard");
    G_MultiboardSetRowCount(board, 0);
    G_MultiboardSetColumnCount(board, 0);
    return 0;
}

/* TODO: transport and render the title color. Keep scripts running until the HUD supports it. */
/* 1.29.2 drew kern-pairs.j's title white after MultiboardSetTitleTextColor(b, 255, 255, 255, 255) (#1408). */
uint32_t MultiboardSetTitleTextColor(jass_t *j) {
    multiboard_t *board = jass_checkhandle(j, 1, "multiboard");
    if (board && board->inuse) {
        board->title_color = multiboard_color(jass_checkinteger(j, 2), jass_checkinteger(j, 3), jass_checkinteger(j, 4),
                                              jass_checkinteger(j, 5));
        G_MarkMultiboardDirty(board);
    }
    return 0;
}
/* Every Blizzard.j MultiboardSetItem*BJ reads these; a missing native aborted the calling thread. */
uint32_t MultiboardGetRowCount(jass_t *j) {
    multiboard_t *board = jass_checkhandle(j, 1, "multiboard");
    return jass_pushinteger(j, board && board->inuse ? (int32_t)board->rows : 0);
}
uint32_t MultiboardGetColumnCount(jass_t *j) {
    multiboard_t *board = jass_checkhandle(j, 1, "multiboard");
    return jass_pushinteger(j, board && board->inuse ? (int32_t)board->cols : 0);
}
uint32_t MultiboardSetRowCount(jass_t *j) {
    G_MultiboardSetRowCount(jass_checkhandle(j, 1, "multiboard"), jass_checkinteger(j, 2));
    return 0;
}

uint32_t MultiboardSetColumnCount(jass_t *j) {
    G_MultiboardSetColumnCount(jass_checkhandle(j, 1, "multiboard"), jass_checkinteger(j, 2));
    return 0;
}

uint32_t MultiboardGetItem(jass_t *j) {
    multiboard_t *board = jass_checkhandle(j, 1, "multiboard");
    int32_t row = jass_checkinteger(j, 2), col = jass_checkinteger(j, 3);
    multiboardItem_t *item = G_MultiboardGetItem(board, row, col);
    if (!item) {
        if (board && board->inuse)
            jass_rterror(j, "MultiboardGetItem: cell out of range or item registry full");
        return jass_pushnullhandle(j, "multiboarditem");
    }
    return jass_pushlighthandle(j, item, "multiboarditem");
}

uint32_t MultiboardReleaseItem(jass_t *j) {
    G_MultiboardReleaseItem(jass_checkhandle(j, 1, "multiboarditem"));
    return 0;
}

uint32_t MultiboardSetItemStyle(jass_t *j) {
    multiboardItem_t *item = jass_checkhandle(j, 1, "multiboarditem");
    bool show_value = jass_checkboolean(j, 2), show_icon = jass_checkboolean(j, 3);
    struct gmultiboardcell_s *cell = multiboard_item_cell(item);
    multiboard_t *board = G_MultiboardItemBoard(item);
    if (cell) {
        cell->show_value = show_value;
        cell->show_icon = show_icon;
        G_MarkMultiboardDirty(board);
    }
    return 0;
}

uint32_t MultiboardSetItemValue(jass_t *j) {
    multiboardItem_t *item = jass_checkhandle(j, 1, "multiboarditem");
    cstring_t value = jass_checkstring(j, 2);
    struct gmultiboardcell_s *cell = multiboard_item_cell(item);
    multiboard_t *board = G_MultiboardItemBoard(item);
    if (cell) {
        multiboard_set_value_cell(cell, (void *)G_LevelString(value ? value : ""));
        G_MarkMultiboardDirty(board);
    }
    return 0;
}

uint32_t MultiboardSetItemValueColor(jass_t *j) {
    multiboardItem_t *item = jass_checkhandle(j, 1, "multiboarditem");
    int32_t r = jass_checkinteger(j, 2), g = jass_checkinteger(j, 3);
    int32_t b = jass_checkinteger(j, 4), a = jass_checkinteger(j, 5);
    struct gmultiboardcell_s *cell = multiboard_item_cell(item);
    multiboard_t *board = G_MultiboardItemBoard(item);
    if (cell) {
        cell->value_color = multiboard_color(r, g, b, a);
        cell->value_color_set = true;
        G_MarkMultiboardDirty(board);
    }
    return 0;
}

uint32_t MultiboardSetItemWidth(jass_t *j) {
    multiboardItem_t *item = jass_checkhandle(j, 1, "multiboarditem");
    float width = jass_checknumber(j, 2);
    struct gmultiboardcell_s *cell = multiboard_item_cell(item);
    multiboard_t *board = G_MultiboardItemBoard(item);
    if (cell) {
        cell->width = width;
        G_MarkMultiboardDirty(board);
    }
    return 0;
}

uint32_t MultiboardSetItemIcon(jass_t *j) {
    multiboardItem_t *item = jass_checkhandle(j, 1, "multiboarditem");
    cstring_t icon = jass_checkstring(j, 2);
    struct gmultiboardcell_s *cell = multiboard_item_cell(item);
    multiboard_t *board = G_MultiboardItemBoard(item);
    if (cell) {
        strlcpy(cell->icon, G_LevelString(icon ? icon : ""), sizeof(cell->icon));
        G_MarkMultiboardDirty(board);
    }
    return 0;
}

uint32_t MultiboardSetItemsStyle(jass_t *j) {
    multiboard_t *board = jass_checkhandle(j, 1, "multiboard");
    bool flags[2] = { jass_checkboolean(j, 2), jass_checkboolean(j, 3) };
    multiboard_each_cell(board, multiboard_set_style_cell, flags);
    G_MarkMultiboardDirty(board);
    return 0;
}

uint32_t MultiboardSetItemsWidth(jass_t *j) {
    multiboard_t *board = jass_checkhandle(j, 1, "multiboard");
    float width = jass_checknumber(j, 2);
    multiboard_each_cell(board, multiboard_set_width_cell, &width);
    G_MarkMultiboardDirty(board);
    return 0;
}

/* The whole-board forms of MultiboardSetItemValue, ...ValueColor and ...Icon: every cell takes the same value
 * (UltiFootsSE .66b starts its kill board with MultiboardSetItemsValue(m, "0")). */
uint32_t MultiboardSetItemsValue(jass_t *j) {
    multiboard_t *board = jass_checkhandle(j, 1, "multiboard");
    cstring_t value = jass_checkstring(j, 2);
    multiboard_each_cell(board, multiboard_set_value_cell, (void *)G_LevelString(value ? value : ""));
    G_MarkMultiboardDirty(board);
    return 0;
}

uint32_t MultiboardSetItemsValueColor(jass_t *j) {
    multiboard_t *board = jass_checkhandle(j, 1, "multiboard");
    color32_t color = multiboard_color(jass_checkinteger(j, 2), jass_checkinteger(j, 3), jass_checkinteger(j, 4),
                                       jass_checkinteger(j, 5));
    multiboard_each_cell(board, multiboard_set_value_color_cell, &color);
    G_MarkMultiboardDirty(board);
    return 0;
}

uint32_t MultiboardSetItemsIcon(jass_t *j) {
    multiboard_t *board = jass_checkhandle(j, 1, "multiboard");
    cstring_t icon = jass_checkstring(j, 2);
    multiboard_each_cell(board, multiboard_set_icon_cell, (void *)G_LevelString(icon ? icon : ""));
    G_MarkMultiboardDirty(board);
    return 0;
}

/* 1.29.2 keeps 100 text tags. Once all are taken CreateTextTag returns null and the script runs on: a floating
 * text spam that outruns the fades loses texts, never the thread. This used to raise a runtime error that ended
 * the calling thread; now the full pool is logged once and null comes back. */
uint32_t CreateTextTag(jass_t *j) {
    static bool warned;
    texttag_t *tag = G_AllocTextTag();
    if (!tag && !warned)
        warned = true, fprintf(stderr, "CreateTextTag: all %d text tags are in use; returning null\n", MAX_TEXTTAGS);
    return tag ? jass_pushlighthandle(j, tag, "texttag") : jass_pushnullhandle(j, "texttag");
}

uint32_t DestroyTextTag(jass_t *j) {
    G_FreeTextTag(jass_checkhandle(j, 1, "texttag"));
    return 0;
}

uint32_t SetTextTagText(jass_t *j) {
    texttag_t *tag = jass_checkhandle(j, 1, "texttag");
    cstring_t text = jass_checkstring(j, 2);
    float height = jass_checknumber(j, 3);
    if (tag && tag->inuse) {
        /* A text past MAX_TEXTTAG_TEXT keeps its first bytes, and says so: 1.29.2 drew all of it. */
        size_t const len = strlcpy(tag->text, G_LevelString(text ? text : ""), sizeof(tag->text));
        if (len >= sizeof(tag->text))
            fprintf(stderr, "WC3 texttag: a %zu-byte text keeps its first %zu bytes\n", len, sizeof(tag->text) - 1);
        tag->height = height;
        tag->has_text = true;
        G_TextTagPresentation(tag, false);
    }
    return 0;
}

uint32_t SetTextTagColor(jass_t *j) {
    texttag_t *tag = jass_checkhandle(j, 1, "texttag");
    int32_t r = jass_checkinteger(j, 2), g = jass_checkinteger(j, 3);
    int32_t b = jass_checkinteger(j, 4), a = jass_checkinteger(j, 5);
    if (tag && tag->inuse) {
        tag->color = multiboard_color(r, g, b, a);
        G_TextTagPresentation(tag, false);
    }
    return 0;
}

uint32_t SetTextTagPos(jass_t *j) {
    texttag_t *tag = jass_checkhandle(j, 1, "texttag");
    float x = jass_checknumber(j, 2);
    float y = jass_checknumber(j, 3);
    float height_offset = jass_checknumber(j, 4);
    if (tag && tag->inuse) {
        tag->unit = NULL;
        tag->x = x;
        tag->y = y;
        tag->height_offset = height_offset;
        tag->has_position = true;
        G_TextTagPresentation(tag, false);
    }
    return 0;
}

uint32_t SetTextTagPosUnit(jass_t *j) {
    texttag_t *tag = jass_checkhandle(j, 1, "texttag");
    edict_t *unit = jass_checkhandle(j, 2, "unit");
    float height_offset = jass_checknumber(j, 3);
    if (tag && tag->inuse) {
        tag->unit = unit;
        tag->height_offset = height_offset;
        if (unit) {
            tag->x = unit->s.origin.x;
            tag->y = unit->s.origin.y;
        }
        tag->has_position = unit != NULL;
        G_TextTagPresentation(tag, false);
    }
    return 0;
}

uint32_t SetTextTagVelocity(jass_t *j) {
    texttag_t *tag = jass_checkhandle(j, 1, "texttag");
    float xvel = jass_checknumber(j, 2), yvel = jass_checknumber(j, 3);
    if (tag && tag->inuse) {
        tag->xvel = xvel;
        tag->yvel = yvel;
        G_TextTagPresentation(tag, false);
    }
    return 0;
}

uint32_t SetTextTagVisibility(jass_t *j) {
    texttag_t *tag = jass_checkhandle(j, 1, "texttag");
    bool visible = jass_checkboolean(j, 2);
    G_SetTextTagVisible(tag, currentplayer, visible);
    return 0;
}

uint32_t SetTextTagPermanent(jass_t *j) {
    texttag_t *tag = jass_checkhandle(j, 1, "texttag");
    bool permanent = jass_checkboolean(j, 2);
    if (tag && tag->inuse) {
        tag->permanent = permanent;
        G_TextTagPresentation(tag, false);
    }
    return 0;
}

uint32_t SetTextTagAge(jass_t *j) {
    texttag_t *tag = jass_checkhandle(j, 1, "texttag");
    float age = jass_checknumber(j, 2);
    if (tag && tag->inuse) {
        tag->age = age;
        G_TextTagPresentation(tag, false);
    }
    return 0;
}

uint32_t SetTextTagLifespan(jass_t *j) {
    texttag_t *tag = jass_checkhandle(j, 1, "texttag");
    float lifespan = jass_checknumber(j, 2);
    if (tag && tag->inuse) {
        tag->lifespan = lifespan;
        G_TextTagPresentation(tag, false);
    }
    return 0;
}

uint32_t SetTextTagFadepoint(jass_t *j) {
    texttag_t *tag = jass_checkhandle(j, 1, "texttag");
    float fadepoint = jass_checknumber(j, 2);
    if (tag && tag->inuse) {
        tag->fadepoint = fadepoint;
        G_TextTagPresentation(tag, false);
    }
    return 0;
}
