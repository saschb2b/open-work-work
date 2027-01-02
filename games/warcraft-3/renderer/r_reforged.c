/*
 * r_reforged.c - Reforged's models for units and buildings in place of the classic ones (fs_reforged).
 *
 * The game names a classic model and counts an animation in that file's milliseconds. Reforged's file has the same
 * animations at other times and under other names ("Walk" at 20000 is "Walk 1" at 3567). The game goes on reading the
 * classic file, so its rules, a save and another player's machine do not depend on this setting. The renderer turns each
 * time into Reforged's with a table made when the model loads. See docs/games/warcraft-3/reforged-art.md.
 */
#include "r_reforged.h"
#include "common/reforged_files.h"
#include "common/stb_slk.h"
#include <ctype.h>
#include <stdlib.h>
#include <strings.h>

#define MDX_ID_SEQS MAKEFOURCC('S','E','Q','S')
#define RETIME_LACKS 8 // points; a word of the classic name that the other lacks
#define RETIME_EXTRA 4 // points; a word more in the other name
#define RETIME_FIRST 2 // points; another first word: "Alternate Stand" is "Stand Alternate"
#define RETIME_VARIANT 1 // points; another number
#define RETIME_LIVES 4096 // entities whose loops are counted at a time, by number

typedef struct { cstring_t id, file; } heroName_t; /* a row of UnitUI.slk; a hero's id starts with a capital letter */
static slkField_t const hero_schema[] = {
    { "", offsetof(heroName_t, id), STB_SLK_STR }, /* the first column, the row's key */
    { "file", offsetof(heroName_t, file), STB_SLK_STR },
    { NULL }
};
static heroName_t *hero_rows;
static uint32_t hero_count;

void R_FreeHeroNames(void) {
    FS_SLKFreeRows(hero_schema, hero_rows, hero_count, sizeof(heroName_t));
    hero_rows = NULL, hero_count = 0;
}

void R_LoadHeroNames(void) {
    R_FreeHeroNames();
    hero_count = ri.LoadSlk("Units\\UnitUI.slk", hero_schema, (void **)&hero_rows, sizeof(heroName_t));
}

static bool Hero_SameChar(char a, char b) {
    return (a == '/' ? '\\' : tolower((unsigned char)a)) == (b == '/' ? '\\' : tolower((unsigned char)b));
}

/* Half of the heroes do not say so in their path: Thrall, Jaina, Maiev. A name goes on with "_Portrait", "_V1" or its
 * ending. */
static bool Hero_Is(cstring_t name) {
    FOR_LOOP(i, hero_count) {
        cstring_t const file = hero_rows[i].file;
        size_t k = 0;
        if (!file || !*file || !hero_rows[i].id || !isupper((unsigned char)*hero_rows[i].id)) continue;
        while (file[k] && Hero_SameChar(file[k], name[k])) k++;
        if (!file[k] && (!name[k] || name[k] == '_' || name[k] == '.')) return true;
    }
    return false;
}

static bool Model_IsIn(cstring_t name, cstring_t folder) {
    size_t const len = strlen(folder);
    return !strncasecmp(name, folder, len) && (name[len] == '\\' || name[len] == '/');
}

reforgedGroup_t R_ReforgedGroupOf(cstring_t name) {
    if (Model_IsIn(name, "Units")) return Hero_Is(name) ? REFORGED_HEROES : REFORGED_UNITS;
    if (Model_IsIn(name, "Buildings")) return REFORGED_BUILDINGS;
    if (Model_IsIn(name, "Abilities") || Model_IsIn(name, "Objects")) return REFORGED_EFFECTS;
    return REFORGED_ENVIRONMENT;
}

bool R_ReforgedModelName(cstring_t name, string_t out, uint32_t out_size) {
    if (!strncasecmp(name, BZ_REFORGED_PREFIX, sizeof(BZ_REFORGED_PREFIX) - 1)) return false;
    if (!strncasecmp(name, BZ_CLASSIC_PREFIX, sizeof(BZ_CLASSIC_PREFIX) - 1))
        return snprintf(out, out_size, "%s", name + sizeof(BZ_CLASSIC_PREFIX) - 1) < (int)out_size;
    if (!Reforged_HasStandIn(name) || !R_ReforgedGroup(R_ReforgedGroupOf(name))) return false;
    return snprintf(out, out_size, BZ_REFORGED_PREFIX "%s", name) < (int)out_size;
}

/* The next word of a sequence's name in lower case; its number ("Stand - 2", "Stand 2") is no word. */
static cstring_t Retime_Word(cstring_t at, char word[32]) {
    uint32_t len = 0;
    while (*at && !isalpha((unsigned char)*at)) at++;
    for (; isalpha((unsigned char)*at); at++) if (len < 31) word[len++] = (char)tolower((unsigned char)*at);
    word[len] = '\0';
    return at;
}

static uint32_t Retime_Missing(cstring_t name, cstring_t other) {
    char word[32], has[32];
    uint32_t missing = 0;
    for (name = Retime_Word(name, word); *word; name = Retime_Word(name, word)) {
        cstring_t at = Retime_Word(other, has);
        while (*has && strcmp(has, word)) at = Retime_Word(at, has);
        missing += !*has;
    }
    return missing;
}

/* Places between the numbers of two names; a name without one is the first. */
static uint32_t Retime_Variant(cstring_t name) {
    name += strcspn(name, "0123456789");
    return *name ? (uint32_t)atoi(name) : 1;
}

/* How far two sequences are from being the same animation, or UINT32_MAX when their names share no word. */
static uint32_t Retime_Distance(mdxSequence_t const *classic, mdxSequence_t const *own) {
    char a[32], b[32];
    uint32_t words = 0;
    for (cstring_t at = Retime_Word(classic->name, a); *a; at = Retime_Word(at, a)) words++;
    uint32_t const lacks = Retime_Missing(classic->name, own->name), extra = Retime_Missing(own->name, classic->name);
    if (lacks == words) return UINT32_MAX;
    Retime_Word(classic->name, a), Retime_Word(own->name, b);
    return RETIME_LACKS * lacks + RETIME_EXTRA * extra + (strcmp(a, b) ? RETIME_FIRST : 0) +
        (Retime_Variant(classic->name) != Retime_Variant(own->name) ? RETIME_VARIANT : 0);
}

static uint32_t Retime_Length(mdxSequence_t const *seq) {
    return seq->interval[1] > seq->interval[0] ? seq->interval[1] - seq->interval[0] : 1;
}

/* A loop may take another variant of the same words when that one is nearer in length, so it plays at its own pace. */
static mdxSequence_t const *Retime_Find(mdxModel_t const *model, mdxSequence_t const *classic) {
    mdxSequence_t const *best = NULL;
    uint32_t best_far = UINT32_MAX, best_gap = UINT32_MAX;
    bool const loops = !(classic->flags & 1);
    FOR_LOOP(i, model->num_sequences) {
        mdxSequence_t const *own = model->sequences + i;
        uint32_t far = Retime_Distance(classic, own);
        if (far == UINT32_MAX) continue;
        if (loops) far &= ~(uint32_t)RETIME_VARIANT;
        uint32_t const gap = (uint32_t)abs((int)Retime_Length(own) - (int)Retime_Length(classic));
        if (far < best_far || (far == best_far && gap < best_gap)) best = own, best_far = far, best_gap = gap;
    }
    return best;
}

void R_RetimeModel(mdxModel_t *model, void const *classic, uint32_t size) {
    uint8_t const *file = classic;
    mdxSequence_t seq;
    uint32_t tag, bytes = 0;
    uint64_t at = 4;
    if (!model->num_sequences || size < 4) return;
    for (tag = 0; at + 8 <= size; at += 8ull + bytes) {
        memcpy(&tag, file + at, 4), memcpy(&bytes, file + at + 4, 4);
        if (tag == MDX_ID_SEQS) break;
    }
    if (tag != MDX_ID_SEQS || at + 8 > size || bytes > size - at - 8 || bytes < sizeof(seq)) return;
    model->retimes = ri.MemAlloc(bytes / sizeof(seq) * sizeof(*model->retimes));
    FOR_LOOP(i, bytes / sizeof(seq)) {
        memcpy(&seq, file + at + 8 + i * sizeof(seq), sizeof(seq));
        seq.name[sizeof(seq.name) - 1] = '\0';
        mdxSequence_t const *own = Retime_Find(model, &seq);
        if (!own) own = model->sequences; /* a portrait's, mostly, which a unit's model never plays */
        uint32_t const classic_ms = Retime_Length(&seq), own_ms = Retime_Length(own);
        bool const once = seq.flags & 1;
        model->retimes[model->num_retimes++] = (mdxRetime_t){ .classic = { seq.interval[0], seq.interval[0] + classic_ms },
            .start = own->interval[0], .length = own_ms, .once = once,
            .loops = once ? 1 : MAX(1, (classic_ms + own_ms / 2) / own_ms),
            .spans = once ? 1 : MAX(1, (own_ms + classic_ms / 2) / classic_ms) };
    }
}

static mdxRetime_t const *Retime_At(mdxModel_t const *model, uint32_t frame) {
    FOR_LOOP(i, model->num_retimes) {
        mdxRetime_t const *r = model->retimes + i;
        if (frame >= r->classic[0] && frame < r->classic[1]) return r;
    }
    return NULL;
}

/* `lap` counts the classic loops since the animation began: an altar's 10 s in Reforged span six of the classic's. */
uint32_t R_RetimeFrame(mdxModel_t const *model, uint32_t frame, uint32_t lap) {
    mdxRetime_t const *r = Retime_At(model, frame);
    if (!r) return model->num_retimes ? model->sequences[0].interval[0] : frame;
    uint32_t const classic_ms = r->classic[1] - r->classic[0];
    uint64_t const at = frame - r->classic[0];
    /* The last millisecond stays the last: a body lies on it. */
    if (r->once) return r->start + (uint32_t)(at * (r->length - 1) / MAX(1, classic_ms - 1));
    return r->start + (uint32_t)((at + (uint64_t)(lap % r->spans) * classic_ms) * r->loops * r->length /
                                 ((uint64_t)r->spans * classic_ms) % r->length);
}

/* The laps of one entity's animation, counted from its snapshots: a frame before the one it came from is a new lap. */
typedef struct {
    uint32_t number, oldframe, frame, oldlap, lap;
    mdxRetime_t const *retime;
} retimeLife_t;
static retimeLife_t retime_lives[RETIME_LIVES];

static retimeLife_t const *Retime_Count(renderEntity_t const *ent) {
    static retimeLife_t const none;
    mdxRetime_t const *now = Retime_At(ent->model->mdx, ent->frame);
    retimeLife_t *life = &retime_lives[ent->number % RETIME_LIVES];
    if (!ent->number || !now || now->spans < 2) return &none;
    if (life->number != ent->number || life->retime != now || Retime_At(ent->model->mdx, ent->oldframe) != now)
        *life = (retimeLife_t){ .number = ent->number, .retime = now, .oldframe = ent->oldframe, .frame = ent->frame };
    else if (life->frame != ent->frame || life->oldframe != ent->oldframe) {
        life->oldlap = life->lap;
        if (ent->frame < ent->oldframe) life->lap++;
        life->oldframe = ent->oldframe, life->frame = ent->frame;
    }
    return life;
}

/* `seq` with a word more, for a worker that carries something: "Walk 1" and "Lumber" give "Walk Lumber 1". */
uint32_t R_ReforgedCarryFrame(mdxModel_t const *model, mdxSequence_t const *seq, uint32_t frame, cstring_t word) {
    mdxSequence_t wanted = *seq;
    snprintf(wanted.name, sizeof(wanted.name), "%.60s %s", seq->name, word);
    mdxSequence_t const *own = Retime_Find(model, &wanted);
    if (!own || Retime_Missing(wanted.name, own->name) || Retime_Missing(own->name, wanted.name)) return frame;
    return own->interval[0] + (frame - seq->interval[0]) % Retime_Length(own);
}

void R_RetimeEntities(viewDef_t *viewdef) {
    FOR_LOOP(i, viewdef->num_entities) {
        renderEntity_t *ent = &viewdef->entities[i];
        mdxModel_t const *mdx = ent->model && ent->model->modeltype == ID_MDLX ? ent->model->mdx : NULL;
        if (!mdx || !mdx->num_retimes || ent->own_frames) continue;
        retimeLife_t const *life = Retime_Count(ent);
        ent->frame = R_RetimeFrame(mdx, ent->frame, life->lap);
        ent->oldframe = R_RetimeFrame(mdx, ent->oldframe, life->oldlap);
        ent->own_frames = true; /* a paused scene draws the same entities again */
    }
}
