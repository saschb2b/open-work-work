/*
 * maptool_minimap.inc - maptool -minimap (included by maptool.c): rebuild a map's war3mapMap.blp and war3map.mmp as
 * World Editor 1.29.2 builds them (games/warcraft-3/common/w3_minimap.c) and measure them against the map's own.
 * docs/editor/minimap.md.
 */
#define MAPTOOL_NEAR 16 // 8-bit levels; a band within this of the map's counts as close in the report


/* The rebuilt picture as saved (encoded and decoded again) against the map's: the mean difference per band over the
 * pixels both show, the share within MAPTOOL_NEAR, and the pixels one shows and the other does not. */
static void MapTool_ComparePicture(w3Image_t const *a, w3Image_t const *b, cstring_t map) {
    uint64_t sum = 0, within = 0, both = 0, edge = 0;
    FOR_LOOP(i, a->width * a->height) {
        bool const sa = a->rgba[i * 4 + 3] >= 0x80, sb = b->rgba[i * 4 + 3] >= 0x80;
        edge += sa != sb;
        if (!sa || !sb) continue;
        both++;
        FOR_LOOP(c, 3) {
            int const d = abs((int)a->rgba[i * 4 + c] - (int)b->rgba[i * 4 + c]);
            sum += (uint64_t)d, within += d <= MAPTOOL_NEAR;
        }
    }
    printf("minimap %s: picture differs by %.2f per band on average over %llu pixels, %.1f%% of bands within %d; "
           "%llu pixels shown by one only\n", map, both ? (double)sum / (both * 3) : 0.0, (unsigned long long)both,
           both ? 100.0 * within / (both * 3) : 0.0, MAPTOOL_NEAR, (unsigned long long)edge);
}

/* The rebuilt icons against the map's, record by record; -v lists the ones that differ. */
static bool MapTool_CompareIcons(mmpFile_t const *a, mmpFile_t const *b, cstring_t map, bool verbose) {
    uint32_t same = 0;
    uint32_t const n = MAX(ARRAY_COUNT(a->icons), ARRAY_COUNT(b->icons));
    FOR_LOOP(i, n) {
        mmpIcon_t const *x = i < ARRAY_COUNT(a->icons) ? &a->icons[i] : NULL;
        mmpIcon_t const *y = i < ARRAY_COUNT(b->icons) ? &b->icons[i] : NULL;
        bool const eq = x && y && !memcmp(x, y, sizeof(*x));
        same += eq;
        if (!eq && verbose)
            printf("  icon %3u rebuilt %d (%3d, %3d) %02x%02x%02x%02x  map %d (%3d, %3d) %02x%02x%02x%02x\n", i,
                   x ? (int)x->type : -1, x ? (int)x->x : -1, x ? (int)x->y : -1, x ? x->color[0] : 0,
                   x ? x->color[1] : 0, x ? x->color[2] : 0, x ? x->color[3] : 0, y ? (int)y->type : -1,
                   y ? (int)y->x : -1, y ? (int)y->y : -1, y ? y->color[0] : 0, y ? y->color[1] : 0,
                   y ? y->color[2] : 0, y ? y->color[3] : 0);
    }
    printf("minimap %s: icons %s, %u of %u records the same (rebuilt %u, map %u)\n", map, same == n &&
           ARRAY_COUNT(a->icons) == ARRAY_COUNT(b->icons) ? "identical" : "DIFFER", same, n, ARRAY_COUNT(a->icons),
           ARRAY_COUNT(b->icons));
    return same == n;
}

/* -minimap: rebuild the minimap and its icons from the map and the -data archives' tables, compare both with the
 * map's own, and with -save write the rebuilt war3mapMap.blp, or the map with both rebuilt when the name ends in .w3m
 * or .w3x. Exit status 0 only when the icons match record for record; the picture, whose noise is random, is
 * measured, not judged. */
static int MapTool_Minimap(cstring_t mpq, cstring_t map, cstring_t save, bool verbose) {
    uint32_t size, blp_size = 0;
    char err[160] = "";
    w3MapDoc_t doc;
    w3MinimapTables_t tables = { .read = MapTool_DataRead, .release = MapTool_DataRelease };
    uint8_t *data = MapTool_ReadMap(mpq, map, &size), *blp = NULL;
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("minimap %s: %s\n", map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        free(data);
        return 1;
    }
    W3Map_Decode(&doc);
    w3MapFile_t const *w3e = W3Map_Find(&doc, "war3map.w3e"), *w3i = W3Map_Find(&doc, "war3map.w3i");
    w3MapFile_t const *doo = W3Map_Find(&doc, "war3map.doo"), *units = W3Map_Find(&doc, "war3mapUnits.doo");
    w3MapFile_t *pic = W3Map_Find(&doc, "war3mapMap.blp"), *mmp = W3Map_Find(&doc, "war3map.mmp");
    w3Image_t *own = pic ? W3_ReadBLP(pic->bytes, ARRAY_COUNT(pic->bytes), err, sizeof(err)) : NULL;
    cstring_t why = !w3e || !w3e->data ? "no war3map.w3e the codecs read" : !w3i || !w3i->data ?
                    "no war3map.w3i the codecs read" : !own ? "no war3mapMap.blp that reads" : !mmp || !mmp->data ?
                    "no war3map.mmp the codecs read" : (doo && !doo->data) || (units && !units->data) ?
                    "placements the codecs do not read" : NULL;
    bool const tables_ok = !why && W3_LoadMinimapTables(&tables);
    if (!why && !tables_ok) why = "a table missing from the -data archives";
    w3Minimap_t in = { .w3e = why ? NULL : w3e->data, .w3i = why ? NULL : w3i->data,
                       .doo = doo && !why ? doo->data : NULL, .units = units && !why ? units->data : NULL };
    if (!why) W3_MinimapFor(&tables, &in, map);
    w3Image_t *built = why ? NULL : W3_BuildMinimap(&in), *saved = NULL;
    if (!why && (!built || !W3_WriteBLPJpeg(built, W3_MINIMAP_QUALITY, &blp, &blp_size)))
        why = "the minimap does not build";
    if (!why && !(saved = W3_ReadBLP(blp, blp_size, err, sizeof(err)))) why = "the rebuilt minimap does not read back";
    mmpFile_t icons = { 0 };
    bool same = false;
    if (why) printf("minimap %s: %s\n", map, why);
    else {
        MapTool_ComparePicture(saved, own, map);
        same = W3_BuildMinimapIcons(&in, &icons) && MapTool_CompareIcons(&icons, mmp->data, map, verbose);
        size_t const len = save ? strlen(save) : 0;
        if (len > 4 && (!strcasecmp(save + len - 4, ".w3m") || !strcasecmp(save + len - 4, ".w3x"))) {
            /* The whole map with the rebuilt picture and icons in place of its own, as the editor saves it. */
            mmpFile_t *held = mmp->data;
            free(pic->bytes), free(held->icons);
            pic->bytes = blp, ARRAY_COUNT(pic->bytes) = blp_size, blp = NULL;
            held->icons = icons.icons, ARRAY_COUNT(held->icons) = ARRAY_COUNT(icons.icons), icons.icons = NULL;
            if (!W3Map_Save(&doc, save, err, sizeof(err))) printf("  cannot write %s: %s\n", save, err), same = false;
        } else if (save) {
            FILE *f = fopen(save, "wb");
            if (!f || fwrite(blp, 1, blp_size, f) != blp_size) printf("  cannot write %s\n", save), same = false;
            if (f) fclose(f);
        }
    }
    free(icons.icons), free(blp), free(built), free(saved), free(own);
    W3_FreeMinimapTables(&tables), W3Map_Free(&doc), free(data);
    return !same;
}
