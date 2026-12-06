/*
 * maptool_imports.inc - maptool -imports (included by maptool.c): a map's war3map.imp and the files it lists, and -set,
 * which imports a file and makes its sound as the editor's Import Manager and Sound Editor do
 * (games/warcraft-3/common/w3_imports.c, w3_sounds.c). docs/editor/import-manager.md, docs/editor/sound-editor.md.
 */

/* The value of -set KEY=VALUE; NULL when no -set names the key. */
static cstring_t MapTool_SetValue(mapToolProps_t const *p, cstring_t key) {
    FOR_LOOP(i, p->num_sets)
        if (!strncmp(p->sets[i], key, strlen(key)) && p->sets[i][strlen(key)] == '=') return p->sets[i] + strlen(key) + 1;
    return NULL;
}

/* -set sound=1: the imported file's sound joins war3map.w3s, which a map without one gets, as Use As Sound does;
 * -set region=N also gives region N of war3map.w3r that sound as its ambient sound. False, said, when it cannot. */
static bool MapTool_ImportSound(w3MapDoc_t *doc, cstring_t name, cstring_t region) {
    w3sFile_t *made = W3Map_Find(doc, "war3map.w3s") ? NULL : calloc(1, sizeof(*made));
    if (made) made->version = 1;
    if (made && !W3Map_AddData(doc, "war3map.w3s", made)) free(made);
    w3MapFile_t const *fs = W3Map_Find(doc, "war3map.w3s"), *fr = W3Map_Find(doc, "war3map.w3r");
    w3sFile_t *w3s = fs ? fs->data : NULL;
    w3rFile_t *w3r = fr ? fr->data : NULL;
    w3sSound_t s = { 0 };
    uint32_t const at = region ? (uint32_t)atoi(region) : 0;
    if (!w3s || (region && (!w3r || at >= ARRAY_COUNT(w3r->regions))))
        return printf("imports: %s\n", w3s ? "-set region names no region of the map" : "no war3map.w3s the codecs read"), false;
    /* an imported file is in no UI\SoundInfo table: the sound holds World Editor's values for a custom one */
    if (!W3_NewSound(w3s, name, false, NULL, &s) || !MapTool_Append((void **)&w3s->sounds, &ARRAY_COUNT(w3s->sounds), &s, sizeof(s)))
        return W3_ReleaseSound(&s), printf("imports: cannot make the sound of %s\n", name), false;
    char *put = region ? W3_StrDup(s.name) : NULL;
    if (put) free(w3r->regions[at].sound), w3r->regions[at].sound = put;
    printf("imports: sound %s of %s%s%s\n", s.name, name, put ? ", the ambient sound of " : "", put ? w3r->regions[at].name : "");
    return !region || put;
}

/* -imports: every entry of war3map.imp with its archive path, whether the archive holds the file and how many of the
 * map's files name it. -set file=DISKFILE imports that file under war3mapImported\ by its name (-set path=PATH: under
 * that path, written whole, the "use custom path" flag), -set sound=1 and -set region=N make its sound, and -save writes
 * the map. Exit status 0 only when every listed file is in the archive, every -set worked and the save did. */
static int MapTool_Imports(mapToolProps_t const *p) {
    uint32_t size, got = 0, lost = 0;
    char err[160] = "", name[W3_IMPORT_PATH] = "";
    w3MapDoc_t doc;
    cstring_t const file = MapTool_SetValue(p, "file"), path = MapTool_SetValue(p, "path");
    cstring_t const slash = file ? strrchr(file, '/') : NULL, back = file ? strrchr(file, '\\') : NULL;
    cstring_t const base = MAX(slash, back) ? MAX(slash, back) + 1 : file;
    uint8_t *data = MapTool_ReadMap(p->mpq, p->map, &size), *bytes = file ? MapTool_ReadMap(NULL, file, &got) : NULL;
    if (!data || !W3Map_Open(&doc, data, size, err, sizeof(err))) {
        printf("imports %s: %s\n", p->map, data ? err : "cannot read the map");
        if (data) W3Map_Free(&doc);
        return free(data), free(bytes), 1;
    }
    W3Map_Decode(&doc);
    bool ok = !file || bytes;
    if (!ok) printf("imports: cannot read %s\n", file);
    w3ImpResult_t const r = ok && file ? W3_ImportAdd(&doc, path ? path : base, path != NULL, bytes, got) : W3_IMP_OK;
    if (r != W3_IMP_OK) printf("imports: %s is not imported (result %d)\n", file, r), ok = false;
    impFile_t const *imp = W3_Imports(&doc);
    FOR_LOOP(i, imp ? ARRAY_COUNT(imp->files) : 0) {
        W3_ImportName(&imp->files[i], name, sizeof(name));
        bool const held = W3Map_Find(&doc, name) != NULL;
        printf("  %-48s flags %2u  %s, %u uses\n", name, imp->files[i].flags, held ? "in the archive" : "MISSING", W3_ImportUses(&doc, name));
        lost += !held;
    }
    printf("imports %s: %u files listed, %u missing\n", p->map, imp ? ARRAY_COUNT(imp->files) : 0, lost);
    /* name is the last entry's: the file just imported */
    if (ok && file && MapTool_SetValue(p, "sound")) ok = MapTool_ImportSound(&doc, name, MapTool_SetValue(p, "region"));
    if (ok && p->save && !W3Map_Save(&doc, p->save, err, sizeof(err))) printf("imports: save failed: %s\n", err), ok = false;
    W3Map_Free(&doc), free(data), free(bytes);
    return !ok || lost;
}
