/*
 * g_ally_plans.c — Ally Plans: allies see what each other is about to do while it is still a plan
 * (docs/games/warcraft-3/ally-plans.md). 1.29.2 shows nothing of it, so it is an option and off by default.
 *
 * Each machine has one plan: its pointer on the ground, the command it has armed (the button's icon and a spell's
 * area), the structure in its hand, the sites its builders have not reached yet and its selection. Only the pointer
 * comes from the client, and only while somebody watches it (CURSOR_INPUT_REPORT, BZ_INPUT_POINTER). The game knows the
 * rest and takes it where it writes the player's own pointer (G_PlanCursor), so an ally sees what that player sees.
 *
 * Who is shown to whom is worked out anew every tick (G_RunAllyPlans), since a game may change alliances, sight and
 * players at any time: both have the option on, each treats the other as an ally, and the one shown shares its sight.
 * Every frame carries all that a machine is shown (G_WriteAllyPlans, common/peers.h), so a lost one costs nothing.
 *
 * The choice is a preference and a plan lives no longer than the pointer that makes it, so nothing here is saved: a
 * client sends its choice again before each begin.
 */
#include "g_local.h"
#include "g_minimap_markers.h"
#include "common/build_grid.h"
#include "common/cursor.h"
#include "common/peers.h"
#include "hud/hud_local.h"
#include "player/ally_plans.h"
#include "skills/s_skills.h"
#include "units/build_preview.h"

#define PLAN_REST_MSEC 4000 // ms; a pointer that rests this long points at nothing any more and starts to fade
#define PLAN_FADE_STEP 26 // of 255 a tick; gone within a second, slowly enough to be seen going
#define PLAN_LEAVE_STEP 85 // of 255 a tick; 0.3 s for one that left the world, so a slip over the HUD does not blink
#define PLAN_SITE_ALPHA 128 // of 255; a structure in hand is as see-through as an ordered one (units/build_preview.c)
#define PLAN_COMMAND_LEN 32 // bytes; a command word ("CmdAttackGround") or a rawcode

/* What one machine shows the others. */
typedef struct {
    bool told;       /* its client has sent a choice; a computer player has none */
    bool armed;      /* its next click gives an order */
    uint8_t choice;  /* allyPlans_t */
    uint8_t player;  /* player number */
    UINAME as;       /* the person's name at a co-op guest's machine; empty at the player's own */
    uint32_t sees;   /* the slots whose plans it is shown now */
    struct {
        bool on;       /* over the world */
        uint8_t alpha; /* 0 not shown */
        int16_t x, y;  /* world units; where it was last on */
        uint32_t rest; /* ms it has not moved */
    } pointer;
    char command[PLAN_COMMAND_LEN]; /* ran since the pointer was last written; its icon is looked up if it armed one */
    uint8_t interaction;            /* wc3PointerInteraction_t */
    uint16_t model, icon;           /* CS_MODELS, CS_IMAGES */
    uint16_t area, radius;          /* CS_IMAGES, world units */
    struct {
        uint32_t id;            /* the structure in its hand; 0 none */
        uint16_t width, height; /* texels of its path texture */
        peerGhost_t ghost;      /* its look */
    } site;
} plan_t;

/* All that one machine is shown, on its way into a frame. */
typedef struct {
    peersHeader_t count;
    peerPointer_t pointers[MAX_PEERS];
    peerGhost_t ghosts[MAX_PEER_GHOSTS];
    peerMark_t marks[MAX_PEER_MARKS];
    uint32_t left_out;
} planView_t;

/* A machine's slot is its view's selection bit (G_ClientViewBit), which a co-op guest has of its own. */
static plan_t plans[MAX_PEERS];
static uint32_t plans_watched; /* the slots somebody is shown now, whose clients are asked for their pointers */

_Static_assert(MAX_PEERS == 8 * sizeof(((edict_t *)0)->selected), "a plan for each selection bit");

static plan_t *G_ClientPlan(gameClient_t const *client) { return plans + __builtin_ctz(G_ClientViewBit(client)); }

/* The client that plays the plan's player in the game now; NULL when it only watches, was taken out or has left. */
static gameClient_t *G_PlanClient(plan_t const *plan) {
    gameClient_t *client = plan->told ? G_GetPlayerClientByNumber(plan->player) : NULL;
    if (!client || client->ps.number != plan->player || !client->connected) return NULL;
    return client->ps.stats[PLAYERSTATE_OBSERVER] || client->jass.removed ? NULL : client;
}

/* Whether the viewer may see the other's plans: allies both ways, and the other shares its sight, which its pointer
 * would give away. Two machines of one player always may. */
static bool G_PlanShared(plan_t const *viewer, plan_t const *shown) {
    return G_PlayerTreatsPlayerAsAlly(viewer->player, shown->player) &&
           G_PlayerTreatsPlayerAsAlly(shown->player, viewer->player) && G_FowPlayersShareVision(viewer->player, shown->player);
}

/* Turned on in a game, where nothing appears while the others have it off: say who shares and who does not. */
static void G_TellPlanPartners(edict_t *clent, plan_t const *plan) {
    static cstring_t const says[] = { "Ally Plans: shared with %s.", "Ally Plans: off for %s. Each of you needs it on." };
    char names[2][512] = { "", "" }, line[600];
    FOR_LOOP(i, MAX_PEERS) {
        plan_t const *other = plans + i;
        gameClient_t const *client = G_PlanClient(other);
        char name[G_COLOR_NAME_LEN], *list = names[!other->choice];
        if (!client || other == plan || !G_PlanShared(plan, other)) continue;
        G_PlayerColorNameAs(client, clent->client, other->as, name);
        if (*list) strlcat(list, ", ", sizeof(*names));
        strlcat(list, name, sizeof(*names));
    }
    FOR_LOOP(off, 2) {
        if (!*names[off]) continue;
        snprintf(line, sizeof(line), says[off], names[off]);
        UI_ShowText(clent, &MAKE(vec2_t, 0, 0), line, UI_MessageDuration(line));
    }
}

/* "userinfo cl_ally_plans <choice>" (G_UserinfoCommand): before begin and whenever the player changes it. */
void G_SetAllyPlans(edict_t *clent, int32_t choice) {
    plan_t *plan = G_ClientPlan(clent->client);
    cstring_t const as = G_ClientViewName(clent);
    bool const was = plan->choice;
    plan->told = true, plan->player = (uint8_t)clent->client->ps.number;
    plan->choice = (uint8_t)MAX(ALLY_PLANS_OFF, MIN(ALLY_PLANS_ALL, choice));
    snprintf(plan->as, sizeof(plan->as), "%s", as ? as : "");
    if (!was && plan->choice && clent->client->connected) G_TellPlanPartners(clent, plan);
}

/* The client reports the same place again now and then, in case a report was lost: that is no move. */
void G_PlanPointer(edict_t const *clent, inputCmd_t const *cmd) {
    plan_t *plan = G_ClientPlan(clent->client);
    if (cmd->pointer.on) {
        if (!plan->pointer.on || plan->pointer.x != cmd->pointer.x || plan->pointer.y != cmd->pointer.y) plan->pointer.rest = 0;
        plan->pointer.x = cmd->pointer.x, plan->pointer.y = cmd->pointer.y;
    }
    plan->pointer.on = cmd->pointer.on;
}

/* A spell's registry row serves every rawcode made from it, each with an icon of its own; a command word has one. */
void G_PlanCommand(edict_t const *clent, ability_t const *ability) {
    plan_t *plan = G_ClientPlan(clent->client);
    bool const spell = strlen(ability->classname) == 4;
    if (plan->choice)
        snprintf(plan->command, sizeof(plan->command), "%s", spell ? GetClassName(clent->client->menu.ability_code) : ability->classname);
}

void G_PlanArea(edict_t const *clent, int32_t image, float radius) {
    plan_t *plan = G_ClientPlan(clent->client);
    plan->area = (uint16_t)image, plan->radius = (uint16_t)MIN(radius, UINT16_MAX);
}

/* The icon the player clicked: the item's, else the command button's as the player's own card shows it. */
static uint16_t G_PlanIcon(gameClient_t *client, cstring_t command) {
    gameClient_t *const old = ui_current_client;
    edict_t *item = client->menu.ability_item, *unit = G_GetMainSelectedUnit(client);
    item_t const *rec = item ? G_GetItem(item) : NULL;
    gameInventoryItem_t slot;
    gameCommandButton_t button;
    cstring_t art = "";

    UI_SetCurrentClient(client);
    if (rec && G_BuildInventoryItem(rec->carrier, item, rec->inventory_slot, &slot)) art = slot.art;
    else if (unit && G_BuildCommandButton(unit, command, false, 0, &button)) art = button.art;
    UI_SetCurrentClient(old);
    return *art ? (uint16_t)GI_ImageIndex(&gi, art) : 0;
}

/* The structure the open target mode places: a builder's, the Ancient itself or a Tiny item's; 0 for any other mode. */
static uint32_t G_PlacedStructure(gameClient_t *client) {
    uint32_t const code = client->menu.ability_code;
    edict_t *unit = G_GetMainSelectedUnit(client);
    if (!unit || !S_TargetModePlacesBuilding(client)) return 0;
    if (client->menu.on_location_selected == build_menu_send_builder) return client->menu.build_project;
    return S_AncientRootPlacing(client) ? unit->class_id : S_TinyStructureUnitId(unit, code, MAX(1u, S_SpellLevel(unit, code)));
}

/* Its look and footprint as the player's own cursor has them; once for each structure, as this loads its path texture. */
static void G_PlanSiteLook(plan_t *plan, uint32_t id) {
    entityState_t look = { 0 };
    if (id) FillUnitData(&look, id, "stand");
    plan->site.id = id, plan->site.width = look.pathing_width, plan->site.height = look.pathing_height;
    plan->site.ghost = (peerGhost_t){ .model = (uint16_t)look.model, .scale = look.scale, .angle = look.angle, .frame = look.frame };
}

/* The player's own pointer was written (UI_UpdateCursorPresentation), after each of its commands and once a tick. */
void G_PlanCursor(gameClient_t *client) {
    plan_t *plan = G_ClientPlan(client);
    uint32_t *stats = client->ps.stats;
    uint32_t site;

    if (plans_watched & G_ClientViewBit(client)) stats[UI_PLAYERSTAT_CURSOR_FLAGS] |= CURSOR_INPUT_REPORT;
    if (!plan->choice) return;
    plan->armed = client->menu.on_entity_selected || client->menu.on_location_selected;
    site = plan->armed ? G_PlacedStructure(client) : 0;
    if (site != plan->site.id) G_PlanSiteLook(plan, site);
    /* The structure stands for the pointer, as on the player's own screen. */
    plan->model = site ? 0 : (uint16_t)stats[UI_PLAYERSTAT_CURSOR_INTERACTIONL];
    /* A ping about to be given is no plan of its own: the others get the ping. */
    plan->interaction = stats[UI_PLAYERSTAT_CURSOR_INTERACTION] == WC3_POINTER_SIGNALING ? WC3_POINTER_IDLE
                                                                                        : (uint8_t)stats[UI_PLAYERSTAT_CURSOR_INTERACTION];
    if (plan->interaction == WC3_POINTER_HOLDING) plan->icon = (uint16_t)stats[UI_PLAYERSTAT_CURSOR_IMAGE];
    else if (!plan->armed || site) plan->icon = 0;
    else if (*plan->command) plan->icon = G_PlanIcon(client, plan->command);
    *plan->command = '\0';
    if (!plan->armed) plan->area = plan->radius = 0;
}

/* How strongly the pointer is shown: at full strength while it moves or aims, then fading. A pause does not count as
 * rest: players stop the game to show each other something. */
static void G_FadePlan(plan_t *plan, bool paused) {
    bool const shown = plan->pointer.on && (plan->armed || plan->pointer.rest < PLAN_REST_MSEC);
    uint8_t const step = plan->pointer.on ? PLAN_FADE_STEP : PLAN_LEAVE_STEP;
    plan->pointer.alpha = shown ? 255 : (uint8_t)(plan->pointer.alpha - MIN(plan->pointer.alpha, step));
    if (!paused) plan->pointer.rest += FRAMETIME;
}

/* Before the cursors of a tick are written, so a client is asked for its pointer in the tick somebody starts to watch.
 * A paused game writes none, so there a change writes them. */
void G_RunAllyPlans(bool paused) {
    uint32_t const watched = plans_watched;
    uint32_t playing = 0;

    plans_watched = 0;
    FOR_LOOP(i, MAX_PEERS) if (plans[i].choice && G_PlanClient(plans + i)) playing |= 1u << i;
    FOR_LOOP(i, MAX_PEERS) {
        plan_t *plan = plans + i;
        plan->sees = 0;
        /* A cinematic hides the player's own interface, so it hides the others' too. */
        if (!(playing & 1u << i) || G_PlanClient(plan)->ps.client_ui_state != CLIENT_UI_GAME) continue;
        FOR_LOOP(j, MAX_PEERS) if (j != i && (playing & 1u << j) && G_PlanShared(plan, plans + j)) plan->sees |= 1u << j;
        plans_watched |= plan->sees;
    }
    FOR_LOOP(i, MAX_PEERS) {
        if (plans_watched & 1u << i) G_FadePlan(plans + i, paused);
        else memset(&plans[i].pointer, 0, sizeof(plans[i].pointer)); /* its client stops telling, so the place grows old */
    }
    if (!paused || plans_watched == watched) return;
    FOR_LOOP(i, game.max_clients) if (game.clients[i].connected)
        FOR_CLIENT_VIEWS(game.clients + i) UI_UpdateCursorPresentation(game.clients + i);
}

/* Where the click would put the structure: on the building grid, or on the one it is built on (a Haunted Gold Mine). */
static vec2_t G_PlanSitePoint(plan_t const *plan) {
    vec2_t at = { plan->pointer.x, plan->pointer.y };
    edict_t *under = NULL;
    WC3_SnapBuildPoint(&at, plan->site.width, plan->site.height);
    return G_FindBuildOnTarget(plan->site.id, &at, &under) && under ? under->s.origin2 : at;
}

static void G_ShowGhost(planView_t *view, peerGhost_t const *ghost) {
    if (view->count.ghosts < MAX_PEER_GHOSTS) view->ghosts[view->count.ghosts++] = *ghost;
    else view->left_out++;
}

/* A machine's pointer, and under it the structure in its hand. */
static void G_ShowPointer(planView_t *view, uint32_t slot, uint8_t color) {
    plan_t const *plan = plans + slot;
    if (!plan->pointer.alpha) return;
    view->pointers[view->count.pointers++] = (peerPointer_t){
        .id = (uint8_t)slot, .color = color, .alpha = plan->pointer.alpha, .interaction = plan->interaction,
        .x = plan->pointer.x, .y = plan->pointer.y, .model = plan->model, .icon = plan->icon,
        .area = plan->area, .area_radius = plan->radius,
        .name = G_NameConfigstring(*plan->as ? plan->as : G_GetPlayerClientByNumber(plan->player)->ps.name),
    };
    if (!plan->site.id) return;
    vec2_t const at = G_PlanSitePoint(plan);
    peerGhost_t ghost = plan->site.ghost;
    ghost.x = (int16_t)at.x, ghost.y = (int16_t)at.y, ghost.color = color;
    ghost.alpha = (uint8_t)(PLAN_SITE_ALPHA * plan->pointer.alpha / 255);
    G_ShowGhost(view, &ghost);
}

/* An ordered site stays its owner's private edict; the others get its look (server/sv_ents.c, SVF_OWNER_ONLY). */
static void G_ShowSite(planView_t *view, edict_t const *ent, uint8_t color) {
    G_ShowGhost(view, &(peerGhost_t){
        .x = (int16_t)ent->s.origin.x, .y = (int16_t)ent->s.origin.y, .model = (uint16_t)ent->s.model, .color = color,
        .alpha = ent->vertex_color.a, .scale = ent->s.scale, .angle = ent->s.angle, .frame = ent->s.frame });
}

/* One mark for each machine in `by` that has the entity selected. */
static void G_ShowMarks(planView_t *view, edict_t const *ent, uint32_t by, uint8_t const colors[MAX_PEERS]) {
    for (; by; by &= by - 1) {
        if (view->count.marks < MAX_PEER_MARKS)
            view->marks[view->count.marks++] = (peerMark_t){ .entity = (uint16_t)ent->s.number, .color = colors[__builtin_ctz(by)] };
        else view->left_out++;
    }
}

/* What finds no room is left out from the end: whose pointer it is and what it holds matter more than selections. */
static uint32_t G_FitPlans(planView_t *view, uint32_t size) {
    static bool reported;
    peersHeader_t *count = &view->count;
    for (; count->marks && sizeof(*count) + peers_size(count) > size; count->marks--) view->left_out++;
    for (; count->ghosts && sizeof(*count) + peers_size(count) > size; count->ghosts--) view->left_out++;
    if (sizeof(*count) + peers_size(count) > size) view->left_out += count->pointers, count->pointers = 0;
    if (view->left_out && !reported)
        fprintf(stderr, "G_WriteAllyPlans: a frame has %u bytes left; leaving out %u pointers, structures and selections\n",
                (unsigned)size, (unsigned)view->left_out);
    reported |= view->left_out != 0;
    return peers_size(count);
}

/* The BZ_GAME_DATAGRAM_PEERS section for one machine; 0 when nobody shows it anything. */
uint32_t G_WriteAllyPlans(edict_t const *clent, uint8_t *data, uint32_t size) {
    gameClient_t *viewer = clent ? clent->client : NULL;
    plan_t const *plan = viewer ? G_ClientPlan(viewer) : NULL;
    planView_t view = { 0 };
    uint8_t colors[MAX_PEERS] = { 0 };
    uint32_t players = 0;

    if (!plan || !plan->sees) return 0;
    FOR_LOOP(i, MAX_PEERS) if (plan->sees & 1u << i) {
        uint32_t const player = plans[i].player;
        colors[i] = (uint8_t)G_ViewedTeamColor(viewer, player, G_GetPlayerClientByNumber(player)->ps.color);
        players |= 1u << player;
        G_ShowPointer(&view, i, colors[i]);
    }
    players &= ~(1u << plan->player); /* its own player's sites come with its snapshot */
    FILTER_EDICTS(ent, ent->inuse) {
        uint32_t const by = plan->choice == ALLY_PLANS_ALL ? ent->selected & plan->sees : 0;
        if (G_IsBuildPreview(ent) && (players & 1u << ent->s.player))
            G_ShowSite(&view, ent, (uint8_t)G_ViewedTeamColor(viewer, ent->s.player, G_GetPlayerClientByNumber(ent->s.player)->ps.color));
        /* A mark names its entity, so one in the fog would tell that it is there. */
        if (by && G_SnapshotCanSeeEntity(viewer->ps.number, ent)) G_ShowMarks(&view, ent, by, colors);
    }
    if (size < sizeof(view.count) || !G_FitPlans(&view, size)) return 0;
    if (view.count.pointers)
        view.count.font = (uint16_t)GI_FontIndex(&gi, Theme_PlayerString(viewer, "MasterFont", "Fonts\\FRIZQT__.TTF"), HUD_FONT_SIZE);

    struct { void const *from; size_t size; } const parts[] = {
        { &view.count, sizeof(view.count) },
        { view.pointers, view.count.pointers * sizeof(*view.pointers) },
        { view.ghosts, view.count.ghosts * sizeof(*view.ghosts) },
        { view.marks, view.count.marks * sizeof(*view.marks) },
    };
    FOR_LOOP(i, sizeof(parts) / sizeof(*parts)) memcpy(data, parts[i].from, parts[i].size), data += parts[i].size;
    return sizeof(view.count) + peers_size(&view.count);
}

/* A co-op machine that left its player: its slot may go to another one. */
void G_ForgetPlan(uint32_t view_bit) { memset(plans + __builtin_ctz(view_bit), 0, sizeof(*plans)); }

void G_ResetAllyPlans(void) { memset(plans, 0, sizeof(plans)), plans_watched = 0; }
