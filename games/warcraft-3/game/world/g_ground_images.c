/*
 * g_ground_images.c - the images and ubersplats a map's script lays on the ground (world/ground_images.h).
 *
 * What 1.29.2 draws of them is measured in docs/games/warcraft-3/script-images.md. Until #3164 their values stayed in the
 * script's handles and nothing was drawn. The game works out who sees one, where it lies and when an ubersplat is over;
 * the machines keep what they are told (svc_ground_image).
 */
#include "g_local.h"
#include "skills/s_hit_clock.h"

#define SCRIPT_IMAGES_ROOM 64u // pictures; the list grows by this many, and its room is never less than its count rounded
                               // up to them
#define MAX_SAVE_SCRIPT_IMAGES 65536u // pictures; more than any map makes, so a larger count is a broken save
#define SCRIPT_IMAGE_TYPES 5 // the script's image types 0 to 4; 0 and those above draw nothing

/* What the types lie over, from bottom to top 4, 2, 3 and 1. */
static uint8_t const image_layers[SCRIPT_IMAGE_TYPES] = {
    [1] = GROUND_IMAGE_TOP,
    [2] = GROUND_IMAGE_LOW,
    [3] = GROUND_IMAGE_HIGH,
    [4] = GROUND_IMAGE_TERRAIN,
};

/* Room for one more behind the last. */
static bool script_images_grow(void) {
    uint32_t const count = ARRAY_COUNT(level.script_images);
    if (count % SCRIPT_IMAGES_ROOM) return true;
    scriptImage_t *grown = gi.MemAlloc((count + SCRIPT_IMAGES_ROOM) * sizeof(*grown));
    if (!grown) {
        fprintf(stderr, "script_images_grow: no memory for %u pictures\n", (unsigned)(count + SCRIPT_IMAGES_ROOM));
        return false;
    }
    if (count) memcpy(grown, level.script_images, count * sizeof(*grown));
    SAFE_DELETE(level.script_images, gi.MemFree);
    level.script_images = grown;
    return true;
}

static uint32_t row_msec(float seconds) { return (uint32_t)(MAX(0.0f, seconds) * 1000.0f); }

/* The game time that is `msec` from now, never 0, which stands for never. */
static uint32_t time_in(uint32_t msec) {
    uint32_t const time = S_CastTime() + msec;
    return MAX(1u, time);
}

scriptImage_t *G_AddScriptImage(uint32_t players, cstring_t file) {
    if (!script_images_grow()) return NULL;
    scriptImage_t *image = level.script_images + ARRAY_COUNT(level.script_images)++;
    *image = MAKE(scriptImage_t, .id = ++level.next_script_image, .players = players, .shown = players, .color = COLOR32_WHITE);
    strlcpy(image->file, file ? file : "", sizeof(image->file));
    image->image = image->file[0] ? (uint32_t)GI_ImageIndex(&gi, image->file) : 0;
    return image;
}

/* 1.29.2 draws it in the colour of CreateUbersplat for its whole life: the row's colours do nothing, so it goes without a
 * fade. It is over after its birth, pause and decay (input-images.j, stages s9 and s10). */
scriptImage_t *G_AddScriptUbersplat(uint32_t players, scriptUbersplat_t const *splat) {
    UberSplatData_t const *row = G_UberSplat(splat->row);
    PATHSTR file = "";
    if (row->id) snprintf(file, sizeof(file), "%s\\%s.blp", row->Dir, row->file);
    scriptImage_t *image = G_AddScriptImage(players, file);
    if (!image) return NULL;
    image->pos = splat->at;
    image->origin = MAKE(vec2_t, row->Scale, row->Scale);
    image->size = MAKE(vec2_t, row->Scale * 2, row->Scale * 2);
    image->type = 4;
    image->flags = row->BlendMode && !strcmp(row->BlendMode, "1") ? GROUND_IMAGE_ADDITIVE : 0;
    image->color = splat->color;
    image->paused = splat->paused;
    image->pause = row_msec(row->PauseTime), image->decay = row_msec(row->Decay);
    if (!splat->paused)
        image->ends = time_in((splat->grown ? 0 : row_msec(row->BirthTime)) + image->pause + image->decay);
    return image;
}

/* Where the parts of picture `id` begin, or where they would. */
static uint32_t script_image_first(uint32_t id) {
    uint32_t low = 0, high = ARRAY_COUNT(level.script_images);
    while (low < high) {
        uint32_t const mid = (low + high) / 2;
        if (level.script_images[mid].id < id) low = mid + 1;
        else high = mid;
    }
    return low;
}

scriptImage_t *G_NextScriptImage(uint32_t id, uint32_t players, scriptImage_t const *last) {
    uint32_t i = last ? (uint32_t)(last - level.script_images) + 1 : script_image_first(id);
    for (; i < ARRAY_COUNT(level.script_images) && level.script_images[i].id == id; i++) {
        uint32_t const theirs = players ? level.script_images[i].players & players : ~0u;
        if (level.script_images[i].gone || !theirs) continue;
        if (!players || theirs == level.script_images[i].players) return level.script_images + i;
        if (!script_images_grow()) return NULL;
        scriptImage_t *part = level.script_images + i + 1;
        memmove(part, part - 1, (ARRAY_COUNT(level.script_images) - i) * sizeof(*part));
        ARRAY_COUNT(level.script_images)++;
        part[-1].players &= ~theirs, part[-1].sent &= ~theirs;
        part->players = theirs, part->sent &= theirs;
        return part;
    }
    return NULL;
}

/* The decay starts at once, also of one that was made to stay. */
void G_FinishScriptUbersplat(scriptImage_t *image) { image->ends = time_in(image->decay); }

/* The pause starts again; one that was made to stay stays. */
void G_ResetScriptUbersplat(scriptImage_t *image) {
    image->ends = image->paused ? 0 : time_in(image->pause + image->decay);
}

/* The players who see it. In 1.29.2 a picture needs RenderAlways to appear at all, and SetImageRender does nothing. */
static uint32_t script_image_seen(scriptImage_t const *image) {
    bool const draws = !image->gone && image->image && image->type > 0 && image->type < SCRIPT_IMAGE_TYPES &&
                       image->size.x > 0 && image->size.y > 0;
    return draws ? image->players & image->shown & image->always : 0;
}

static groundImage_t script_image_message(scriptImage_t const *image) {
    return MAKE(groundImage_t, .id = image->id, .flags = (uint16_t)(image_layers[image->type] | image->flags),
                .image = (uint16_t)image->image, .size = image->size, .color = image->color,
                .origin = { image->pos.x - image->origin.x, image->pos.y - image->origin.y,
                            image->flags & GROUND_IMAGE_FLAT ? image->height : 0.0f });
}

static void send_ground_image(edict_t *ent, groundImage_t const *image) {
    gi.Write(PF_BYTE, &(int32_t){ svc_ground_image });
    gi.Write(PF_DATA, &(pfWriteData_t){ .data = image, .size = ground_image_bytes(image) });
    gi.unicast(ent);
}

/* The players whose machines are told of a change: those in the game, and the computers a replay records. */
static uint32_t players_told(void) {
    uint32_t told = 0;
    FOR_LOOP(i, game.max_clients) {
        uint32_t const number = game.clients[i].ps.number;
        if (number < MAX_PLAYERS && (game.clients[i].connected || level.fow.players[number].recorded)) told |= 1u << number;
    }
    return told;
}

/* A machine is told of a picture only while its player sees it, as of a text tag: a map hides what it shows to one player
 * alone from the others (docs/architecture/fog-leaks.md). */
static void tell_script_image(scriptImage_t *image, uint32_t told) {
    uint32_t const seen = script_image_seen(image) & told, had = image->sent & told;
    groundImage_t const gone = { .id = image->id, .flags = GROUND_IMAGE_GONE };
    groundImage_t const now = seen ? script_image_message(image) : gone;
    bool const changed = memcmp(&now, &image->told, sizeof(now)) != 0;
    image->sent = seen, image->told = now;
    if (seen == had && !(seen && changed)) return;
    FOR_LOOP(number, MAX_PLAYERS) {
        uint32_t const bit = 1u << number;
        if (seen & bit && (changed || !(had & bit))) send_ground_image(G_GetPlayerEntityByNumber(number), &now);
        else if (had & ~seen & bit) send_ground_image(G_GetPlayerEntityByNumber(number), &gone);
    }
}

void G_RunScriptImages(void) {
    uint32_t kept = 0;
    if (IS_ARRAY_EMPTY(level.script_images)) return;
    uint32_t const told = players_told();
    FOR_EACH_ARRAY(scriptImage_t, it, level.script_images) {
        if (it->ends && it->ends <= G_Time()) it->gone = true;
        tell_script_image(it, told);
        if (!it->gone) level.script_images[kept++] = *it;
    }
    ARRAY_COUNT(level.script_images) = kept;
}

void G_ResendScriptImages(uint32_t player) {
    if (player >= MAX_PLAYERS) return;
    FOR_EACH_ARRAY(scriptImage_t, it, level.script_images) it->sent &= ~(1u << player);
}

void G_SendScriptImages(edict_t *ent) {
    uint32_t const number = ent->client->ps.number;
    if (number >= MAX_PLAYERS) return;
    FOR_EACH_ARRAY(scriptImage_t, it, level.script_images) {
        if (!(script_image_seen(it) & (1u << number))) continue;
        groundImage_t const now = script_image_message(it);
        send_ground_image(ent, &now);
    }
}

void G_ClearScriptImages(void) {
    SAFE_DELETE(level.script_images, gi.MemFree);
    ARRAY_COUNT(level.script_images) = 0;
}

bool G_WriteScriptImages(FILE *f) {
    uint32_t const count = ARRAY_COUNT(level.script_images);
    return fwrite(&count, sizeof(count), 1, f) == 1 &&
        (!count || fwrite(level.script_images, sizeof(*level.script_images), count, f) == count);
}

/* The numbers of the pictures are those of the new game, whose machines have none of them yet. */
bool G_ReadScriptImages(FILE *f) {
    uint32_t count;
    G_ClearScriptImages();
    if (fread(&count, sizeof(count), 1, f) != 1 || count > MAX_SAVE_SCRIPT_IMAGES) return false;
    if (!count) return true;
    uint32_t const room = (count + SCRIPT_IMAGES_ROOM - 1) / SCRIPT_IMAGES_ROOM * SCRIPT_IMAGES_ROOM;
    if (!(level.script_images = gi.MemAlloc(room * sizeof(*level.script_images)))) return false;
    if (fread(level.script_images, sizeof(*level.script_images), count, f) != count) return false;
    ARRAY_COUNT(level.script_images) = count;
    FOR_EACH_ARRAY(scriptImage_t, it, level.script_images) {
        it->file[sizeof(it->file) - 1] = '\0';
        it->image = it->file[0] ? (uint32_t)GI_ImageIndex(&gi, it->file) : 0;
        it->sent = 0;
    }
    return true;
}
