/*
 * reforged_tables.c - puts Reforged's tables back into the shape the classic readers know.
 *
 * Reforged took the looks out of its tables: UnitUI.slk no longer has a unit's model, scale or shadow, and
 * Units\UnitSkin.txt has them, a section for each unit and a key for each of the former columns. A key can have
 * variants, "modelScale:hd" for the Reforged art. Here those keys become columns again, so every reader of a table
 * finds one table, as in the classic data.
 */
#include "reforged_tables.h"
#include <ctype.h>
#include <strings.h>
#include <stdlib.h>

#define TABLE_COLUMNS_MAX 250 // columns; the sheet reader takes 255, the widest table with looks has 42 and 50 keys
#define TABLE_NAME_MAX 64     // bytes of a column's name with its end; the longest key has 20
#define TABLE_LIST_MAX 10     // colours of a doodad's variations, vertR01 to vertR10

typedef struct { char *text; size_t len, cap; } tableText_t;
typedef struct { cstring_t at; uint32_t len; } tableSpan_t;
typedef struct { uint32_t id, row; } tableRow_t;

typedef struct {
    tableText_t out;
    char names[TABLE_COLUMNS_MAX + 1][TABLE_NAME_MAX];
    uint32_t columns;
    tableRow_t *rows;
    uint32_t num_rows, max_rows;
} tableJoin_t;

static void Text_Add(tableText_t *t, cstring_t s, size_t len) {
    if (t->len + len + 1 > t->cap) {
        t->cap = (t->len + len + 1) * 2;
        t->text = realloc(t->text, t->cap);
        if (!t->text) abort();
    }
    memcpy(t->text + t->len, s, len);
    t->len += len;
    t->text[t->len] = '\0';
}

static tableSpan_t Text_Line(cstring_t *p) {
    cstring_t const start = *p;
    size_t const len = strcspn(start, "\r\n");
    *p = start + len + strspn(start + len, "\r\n");
    return (tableSpan_t){ start, (uint32_t)len };
}

/* "key=value" or "key:hd=value". False for any other line and for the other variants. */
static bool Text_Key(tableSpan_t line, bool hd, tableSpan_t *key, tableSpan_t *value) {
    cstring_t const eq = line.len ? memchr(line.at, '=', line.len) : NULL;
    if (!eq || line.at[0] == '/' || line.at[0] == '[') return false;
    cstring_t const colon = memchr(line.at, ':', (size_t)(eq - line.at));
    if (hd != (colon != NULL) || (colon && (eq - colon != 3 || strncasecmp(colon, ":hd", 3)))) return false;
    *key = (tableSpan_t){ line.at, (uint32_t)((colon ? colon : eq) - line.at) };
    *value = (tableSpan_t){ eq + 1, (uint32_t)(line.at + line.len - eq - 1) };
    while (key->len && isspace((unsigned char)key->at[key->len - 1])) key->len--;
    return key->len > 0;
}

static cstring_t Text_SkipMark(cstring_t text) { return strncmp(text, "\xEF\xBB\xBF", 3) ? text : text + 3; }

string_t Reforged_PlainText(cstring_t text) {
    tableText_t out = { 0 };
    Text_Add(&out, "", 0);
    for (cstring_t p = Text_SkipMark(text); *p;) {
        cstring_t const section = p;
        /* The reader takes a section's last word on a key, so the variant goes behind the plain keys. */
        FOR_LOOP(hd, 2) {
            bool head = !hd;
            for (p = section; *p && (*p != '[' || p == section);) {
                tableSpan_t key, value, line = Text_Line(&p);
                if (head) Text_Add(&out, line.at, line.len), Text_Add(&out, "\n", 1);
                else if (Text_Key(line, hd, &key, &value)) {
                    Text_Add(&out, key.at, key.len), Text_Add(&out, "=", 1);
                    Text_Add(&out, value.at, value.len), Text_Add(&out, "\n", 1);
                }
                head = false;
            }
        }
    }
    return out.text;
}

static uint32_t Table_Id(cstring_t s, size_t len) {
    uint32_t id = 0;
    if (len == 4) memcpy(&id, s, sizeof(id));
    return id;
}

/* The rows' ids and places and the columns' names of a SYLK table: "C;X1;Y2;K"hfoo"", either coordinate left out when
 * it is the last cell's. */
static void Table_Scan(tableJoin_t *t, cstring_t slk) {
    uint32_t x = 1, y = 1;
    for (cstring_t p = slk; *p;) {
        tableSpan_t const line = Text_Line(&p);
        cstring_t const end = line.at + line.len;
        if (line.len < 2 || (line.at[0] != 'C' && line.at[0] != 'F')) continue;
        for (cstring_t f = line.at + 2; f < end;) {
            if (*f == 'X') x = (uint32_t)atoi(f + 1);
            if (*f == 'Y') y = (uint32_t)atoi(f + 1);
            if (*f == 'K' && line.at[0] == 'C') {
                cstring_t const s = f + 1 + (f + 1 < end && f[1] == '"');
                size_t len = 0;
                while (s + len < end && s[len] != '"' && s[len] != ';') len++;
                if (y == 1 && x && x <= TABLE_COLUMNS_MAX) {
                    snprintf(t->names[x], TABLE_NAME_MAX, "%.*s", (int)len, s);
                    t->columns = MAX(t->columns, x);
                } else if (x == 1 && y > 1 && Table_Id(s, len)) {
                    if (t->num_rows == t->max_rows) {
                        t->max_rows = MAX(1024, t->max_rows * 2);
                        t->rows = realloc(t->rows, t->max_rows * sizeof(*t->rows));
                        if (!t->rows) abort();
                    }
                    t->rows[t->num_rows++] = (tableRow_t){ Table_Id(s, len), y };
                }
                break;
            }
            while (f < end && *f != ';') f++;
            f++;
        }
    }
}

static void Table_Cell(tableJoin_t *t, uint32_t x, uint32_t y, tableSpan_t value) {
    char at[48];
    Text_Add(&t->out, at, (size_t)snprintf(at, sizeof(at), "C;X%u;Y%u;K\"", x, y));
    FOR_LOOP(i, value.len) {
        if (value.at[i] == '"') Text_Add(&t->out, "\"", 1);
        Text_Add(&t->out, value.at + i, 1);
    }
    Text_Add(&t->out, "\"\n", 2);
}

static uint32_t Table_Column(tableJoin_t *t, cstring_t name) {
    for (uint32_t x = 1; x <= t->columns; x++) if (!strcasecmp(t->names[x], name)) return x;
    if (t->columns == TABLE_COLUMNS_MAX) {
        fprintf(stderr, "Reforged files: no column left for '%s'\n", name);
        return 0;
    }
    snprintf(t->names[++t->columns], TABLE_NAME_MAX, "%s", name);
    Table_Cell(t, t->columns, 1, (tableSpan_t){ name, (uint32_t)strlen(name) });
    return t->columns;
}

/* "vertR=255,255,..." was ten columns, vertR01 to vertR10. */
static void Table_Put(tableJoin_t *t, uint32_t row, tableSpan_t key, tableSpan_t value) {
    char name[TABLE_NAME_MAX];
    uint32_t x;
    if (key.len == 5 && !strncasecmp(key.at, "vert", 4)) {
        FOR_LOOP(i, TABLE_LIST_MAX) {
            cstring_t const comma = value.len ? memchr(value.at, ',', value.len) : NULL;
            uint32_t const len = comma ? (uint32_t)(comma - value.at) : value.len;
            snprintf(name, sizeof(name), "%.5s%02u", key.at, i + 1);
            if (len && (x = Table_Column(t, name))) Table_Cell(t, x, row, (tableSpan_t){ value.at, len });
            if (!comma) return;
            value = (tableSpan_t){ comma + 1, value.len - len - 1 };
        }
        return;
    }
    snprintf(name, sizeof(name), "%.*s", (int)key.len, key.at);
    if ((x = Table_Column(t, name))) Table_Cell(t, x, row, value);
}

string_t Reforged_JoinTable(cstring_t slk, cstring_t looks) {
    tableJoin_t *t = calloc(1, sizeof(*t));
    if (!t) abort();
    cstring_t const end = strstr(slk, "\nE");
    Text_Add(&t->out, slk, end ? (size_t)(end - slk) : strlen(slk));
    Text_Add(&t->out, "\n", 1);
    Table_Scan(t, slk);
    for (cstring_t p = Text_SkipMark(looks); *p;) {
        cstring_t const section = p;
        uint32_t row = 0;
        if (*p == '[' && strnlen(p, 6) == 6 && p[5] == ']') FOR_LOOP(i, t->num_rows)
            if (t->rows[i].id == Table_Id(p + 1, 4)) row = t->rows[i].row;
        FOR_LOOP(hd, 2) for (p = section; *p && (*p != '[' || p == section);) {
            tableSpan_t key, value, line = Text_Line(&p);
            if (row && Text_Key(line, hd, &key, &value)) Table_Put(t, row, key, value);
        }
    }
    string_t const out = t->out.text;
    free(t->rows);
    free(t);
    return out;
}

/* A spoken line's name and its file, both in the text of the list they were read from. */
typedef struct { tableSpan_t name, path; } tablePath_t;
typedef struct { tablePath_t *at; uint32_t count, max; } tablePaths_t;
typedef struct { uint32_t x, y; bool cell; tableSpan_t value; } tableCell_t;

static int Path_Compare(void const *a, void const *b) {
    tableSpan_t const *l = &((tablePath_t const *)a)->name, *r = &((tablePath_t const *)b)->name;
    int const order = strncasecmp(l->at, r->at, MIN(l->len, r->len));
    return order ? order : (int)l->len - (int)r->len;
}

/* One record of a SYLK table. `at` keeps its place from the record before, as either coordinate may be left out. */
static void Table_Read(tableSpan_t line, tableCell_t *at) {
    cstring_t const end = line.at + line.len;
    at->cell = false;
    if (line.len < 2 || (line.at[0] != 'C' && line.at[0] != 'F')) return;
    for (cstring_t f = line.at + 2; f < end; f++) {
        if (*f == 'X') at->x = (uint32_t)atoi(f + 1);
        if (*f == 'Y') at->y = (uint32_t)atoi(f + 1);
        if (*f == 'K' && line.at[0] == 'C' && f + 1 < end && f[1] == '"') {
            cstring_t const close = memchr(f + 2, '"', (size_t)(end - f - 2));
            at->cell = close != NULL;
            if (close) at->value = (tableSpan_t){ f + 2, (uint32_t)(close - f - 2) };
            return;
        }
        while (f < end && *f != ';') f++;
    }
}

static bool Span_Is(tableSpan_t span, cstring_t text) {
    return span.len == strlen(text) && !strncasecmp(span.at, text, span.len);
}

static void Paths_Read(tablePaths_t *paths, cstring_t list) {
    uint32_t name = 0, path = 0, row = 0;
    tableCell_t cell = { .x = 1, .y = 1 };
    tableSpan_t last = { 0 };
    for (cstring_t p = list; *p;) {
        Table_Read(Text_Line(&p), &cell);
        if (!cell.cell) continue;
        if (cell.y == 1) {
            if (Span_Is(cell.value, "DialogueLabel")) name = cell.x;
            if (Span_Is(cell.value, "Filepath")) path = cell.x;
        } else if (cell.x == name) last = cell.value, row = cell.y;
        else if (cell.x == path && row == cell.y) {
            if (paths->count == paths->max) {
                paths->max = MAX(1024, paths->max * 2);
                paths->at = realloc(paths->at, paths->max * sizeof(*paths->at));
                if (!paths->at) abort();
            }
            paths->at[paths->count++] = (tablePath_t){ last, cell.value };
        }
    }
}

/* "MaievYes1,MaievYes2" with the path of each. */
static void Paths_Put(tablePaths_t const *paths, tableText_t *out, tableSpan_t names) {
    cstring_t const end = names.at + names.len;
    for (cstring_t s = names.at; s < end;) {
        cstring_t const comma = memchr(s, ',', (size_t)(end - s));
        tablePath_t const key = { .name = { s, (uint32_t)((comma ? comma : end) - s) } };
        tablePath_t const *found = paths->count ?
            bsearch(&key, paths->at, paths->count, sizeof(key), Path_Compare) : NULL;
        tableSpan_t const put = found ? found->path : key.name;
        FOR_LOOP(i, put.len) Text_Add(out, put.at[i] == '/' ? "\\" : put.at + i, 1);
        if (comma) Text_Add(out, ",", 1);
        s += key.name.len + 1;
    }
}

/* Fix: 2976 of the 3894 files of Reforged's UnitAckSounds.slk are bare names, "MaievYes1", whose paths stand in its
 * tables of spoken lines beside the text and the face's movement. Nothing read those, so most units gave no reply. */
string_t Reforged_JoinPaths(cstring_t slk, cstring_t const *lists, uint32_t count) {
    tablePaths_t paths = { 0 };
    tableText_t out = { 0 };
    tableCell_t cell = { .x = 1, .y = 1 };
    uint32_t files = 0;
    FOR_LOOP(i, count) Paths_Read(&paths, lists[i]);
    if (paths.count) qsort(paths.at, paths.count, sizeof(*paths.at), Path_Compare);
    Text_Add(&out, "", 0);
    for (cstring_t p = slk; *p;) {
        tableSpan_t const line = Text_Line(&p);
        Table_Read(line, &cell);
        if (cell.cell && cell.y == 1 && Span_Is(cell.value, "FileNames")) files = cell.x;
        if (cell.cell && cell.y > 1 && cell.x == files) {
            cstring_t const rest = cell.value.at + cell.value.len;
            Text_Add(&out, line.at, (size_t)(cell.value.at - line.at));
            Paths_Put(&paths, &out, cell.value);
            Text_Add(&out, rest, (size_t)(line.at + line.len - rest));
        } else Text_Add(&out, line.at, line.len);
        Text_Add(&out, "\n", 1);
    }
    free(paths.at);
    return out.text;
}
