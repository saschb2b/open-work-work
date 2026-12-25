#include "hud_local.h"
#include "upkeep_notice.h"

#define WC3_UPKEEP_NOTICE_HOLD_MS 10000u // game milliseconds; a notice is opaque this long, as in 1.29.2
#define WC3_UPKEEP_NOTICE_FADE_MS 3000u // game milliseconds; and fades for this long after it
#define WC3_UPKEEP_NOTICE_TOP 0.047f // FDF units down from the top; 1.29.2's letters begin at 0.053, as ours do from here
#define WC3_UPKEEP_NOTICE_HEIGHT 0.028f // FDF units; one line of its 22-point font with what hangs below, such as a "p"

typedef struct {
    uint32_t tier, started_at;
    uint8_t alpha;
    bool pending;
} upkeepNotice_t;

static upkeepNotice_t upkeep_notices[MAX_CLIENTS];

void UI_ResetUpkeepNotices(void) {
    memset(upkeep_notices, 0, sizeof(upkeep_notices));
}

void UI_QueueUpkeepNotice(uint32_t player) {
    if (player < MAX_CLIENTS) upkeep_notices[player].pending = true;
}

void UI_UpdateUpkeepNotice(edict_t *ent) {
    if (!ent || !ent->client || ent->client->ps.number >= MAX_CLIENTS) return;
    gameClient_t *client = ent->client;
    upkeepNotice_t *notice = upkeep_notices + client->ps.number;
    uint8_t alpha = 0;

    if (notice->pending) {
        notice->pending = false;
        if (client->connected) {
            /* Several crossings can happen before the next presentation pass. Play once and show the final tier. */
            notice->tier = G_GetPlayerUpkeepTier(client);
            notice->started_at = G_Time();
            client->resourcebar.gold = -1;
            G_PlayUISoundForPlayer(ent, "UpkeepLevel");
            alpha = 255;
        }
    } else if (client->connected && notice->alpha) {
        uint32_t const age = G_Time() - notice->started_at;
        uint32_t const end = WC3_UPKEEP_NOTICE_HOLD_MS + WC3_UPKEEP_NOTICE_FADE_MS;
        if (age <= WC3_UPKEEP_NOTICE_HOLD_MS) alpha = 255;
        else if (age < end) alpha = (end - age) * 255 / WC3_UPKEEP_NOTICE_FADE_MS;
    }

    if (alpha != notice->alpha) {
        notice->alpha = alpha;
        client->resourcebar.gold = -1;
    }
}

float UI_UpkeepNoticeBottom(gameClient_t const *client) {
    uint32_t const player = client->ps.number;
    return player < MAX_CLIENTS && upkeep_notices[player].alpha ? WC3_UPKEEP_NOTICE_TOP + WC3_UPKEEP_NOTICE_HEIGHT : 0.0f;
}

int32_t UI_UpkeepNoticeFont(void) { return GI_FontIndex(&gi, Theme_String("MasterFont", "Fonts\\FRIZQT__.TTF"), 22); }

void UI_WriteUpkeepNotice(gameClient_t const *client) {
    uint32_t const player = client->ps.number;
    if (player >= MAX_CLIENTS || !upkeep_notices[player].alpha) return;
    upkeepNotice_t const *notice = upkeep_notices + player;

    uiFrame_t frame = {
        .flags.type = FT_STRING,
        .color = COLOR32_WHITE,
        .text = UI_UpkeepLabel(notice->tier),
    };
    frame.color.a = notice->alpha;
    uiLabel_t label = {
        .font = UI_UpkeepNoticeFont(),
        .textalignx = FONT_JUSTIFYCENTER,
        .textaligny = FONT_JUSTIFYTOP,
        .shadowx = (int16_t)(0.001f * UI_FRAMEPOINT_SCALE),
        .shadowy = -(int16_t)(0.001f * UI_FRAMEPOINT_SCALE),
        .shadow = MAKE(color32_t, 0, 0, 0, notice->alpha),
    };
    frame.textLength = strlen(frame.text);
    UI_SetFrameRect(&frame, 0.0f, WC3_UPKEEP_NOTICE_TOP, UI_BASE_WIDTH, WC3_UPKEEP_NOTICE_HEIGHT);
    UI_WriteProxyFrame(&frame, &label, sizeof(label));
}
